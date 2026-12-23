// Drives: the changes made to a drive itself, as opposed to opening and closing it (drives.cpp).
// Rename (SetLabel), Format (Block.Format) and Check and repair (Filesystem.Repair), each through
// UDisks2, which asks polkit where the drive needs it. A drive that must be unmounted for the
// change is unmounted first and, after a rename or a repair, mounted again.
#include "drives.h"
#include "mounts.h"
#include "udisks.h"

#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>

namespace uqportal {

using namespace udisks;

void Drives::readTools()
{
    // Which formats and repairs this computer has the tools for (UDisks2 answers
    // CanFormat/CanRepair, 2.7 on, with "yes" or the missing program).
    QVariantList list = drivelist::formats();
    const auto ask = [this](const QString &method, const QString &type, const std::function<void(bool, const QString &)> &then) {
        auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(kManagerPath, kManager, method, {type}), 5000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [w, then] {
            w->deleteLater();
            const QDBusMessage r = w->reply();
            if (r.type() != QDBusMessage::ReplyMessage || r.arguments().isEmpty()) {
                then(false, QString());
                return;
            }
            // (bool available, string required_utility)
            const QDBusArgument a = r.arguments().first().value<QDBusArgument>();
            bool ok = false;
            QString needs;
            a.beginStructure();
            a >> ok >> needs;
            a.endStructure();
            then(ok, needs);
        });
    };
    m_formats = list;
    for (int i = 0; i < list.size(); ++i) {
        const QString type = list[i].toMap().value(QStringLiteral("type")).toString();
        ask(QStringLiteral("CanFormat"), type, [this, i](bool ok, const QString &needs) {
            if (i >= m_formats.size())
                return;
            QVariantMap f = m_formats[i].toMap();
            f[QStringLiteral("available")] = ok;
            f[QStringLiteral("needs")] = ok ? QString() : drivelist::packageFor(needs);
            m_formats[i] = f;
            emit toolsChanged();
        });
    }
    for (const char *t : {"ntfs", "exfat", "vfat", "ext4", "btrfs", "xfs", "f2fs"}) {
        const QString type = QString::fromLatin1(t);
        ask(QStringLiteral("CanRepair"), type, [this, type](bool ok, const QString &needs) {
            m_repairNeeds[type] = ok ? QString() : drivelist::packageFor(needs);
            emit toolsChanged();
        });
    }
}

void Drives::unmountThen(const QString &id, bool need, const QString &doing, const std::function<void(bool)> &next)
{
    const QVariantMap r = row(id);
    const bool wasMounted = r.value(QStringLiteral("mounted")).toBool();
    setWorking(id);
    if (!need || !wasMounted) {
        next(wasMounted);
        return;
    }
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(id, kFs, QStringLiteral("Unmount"), {QVariantMap()}), 120000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, doing, next] {
        w->deleteLater();
        if (w->isError() && !w->error().name().endsWith(QLatin1String("NotMounted"))) {
            fail(id, doing, *w);
            return;
        }
        next(true);
    });
}

void Drives::rename(const QString &id, const QString &label)
{
    const QString type = row(id).value(QStringLiteral("type")).toString();
    // ext4 and Btrfs are renamed while in use; the others' tools want the drive closed.
    const bool closeFirst = type != QLatin1String("ext4") && type != QLatin1String("btrfs");
    unmountThen(id, closeFirst, QStringLiteral("rename"), [this, id, label, closeFirst](bool wasMounted) {
        auto *w = new QDBusPendingCallWatcher(
            m_bus.asyncCall(call(id, kFs, QStringLiteral("SetLabel"), {label, QVariantMap()}), 120000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, label, closeFirst, wasMounted] {
            w->deleteLater();
            if (w->isError()) {
                fail(id, QStringLiteral("rename"), *w);
                return;
            }
            setWorking(QString());
            const QString note = QStringLiteral("The drive is now called “%1”.").arg(label);
            if (closeFirst && wasMounted) {
                mountNow(id, note);
            } else {
                emit said(id, note);
                refresh();
            }
        });
    });
}

void Drives::format(const QString &id, const QString &type, const QString &label)
{
    setWorking(id);
    QVariantMap opts{{QStringLiteral("label"), label},
                     // Close whatever is open on it first: mounts, an unlocked inside, and the
                     // entries for it in fstab/crypttab, which would point at a drive that's gone.
                     {QStringLiteral("tear-down"), true},
                     {QStringLiteral("update-partition-type"), true}};
    if (type == QLatin1String("ext4") || type == QLatin1String("btrfs"))
        opts[QStringLiteral("take-ownership")] = true; // the person owns the new drive, not root
    // Formatting a big drive takes a while (mkfs, partition table); allow it 20 minutes.
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(id, kBlock, QStringLiteral("Format"), {type, opts}), 1200000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, type, label] {
        w->deleteLater();
        if (w->isError()) {
            fail(id, QStringLiteral("format"), *w);
            return;
        }
        setWorking(QString());
        const QString note = QStringLiteral("“%1” is ready as %2.").arg(label.isEmpty() ? QStringLiteral("The drive") : label,
                                                                    type == QLatin1String("vfat") ? QStringLiteral("FAT32") : drivelist::kindName(type));
        // UDisks2 needs a moment to see the new filesystem; open it once it does.
        QTimer::singleShot(800, this, [this, id, note] { mountNow(id, note); });
    });
}

void Drives::repair(const QString &id)
{
    const QString type = row(id).value(QStringLiteral("type")).toString();
    unmountThen(id, true, QStringLiteral("check"), [this, id, type](bool wasMounted) {
        auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(id, kFs, QStringLiteral("Repair"), {QVariantMap()}), 3600000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, type, wasMounted] {
            w->deleteLater();
            if (w->isError()) {
                fail(id, QStringLiteral("check"), *w);
                return;
            }
            const QDBusPendingReply<bool> reply = *w;
            const QString name = row(id).value(QStringLiteral("name")).toString();
            // ntfsfix only repairs the basics: Windows' chkdsk is the real check for NTFS.
            const QString text = !reply.value() ? QStringLiteral("“%1” still has problems its check couldn't fix.").arg(name)
                : type == QLatin1String("ntfs") ? QStringLiteral("“%1” is checked. chkdsk in Windows checks deeper.").arg(name)
                                                : QStringLiteral("“%1” is checked and in good order.").arg(name);
            setWorking(QString());
            if (wasMounted) {
                mountNow(id, text);
            } else {
                emit said(id, text);
                refresh();
            }
        });
    });
}

void Drives::noteReadOnly(const QString &id, const QString &path)
{
    // A disc image is opened read-only on purpose (driveimages.cpp): nothing to explain.
    if (id.contains(QLatin1String("/block_devices/loop")))
        return;
    QFile info(QStringLiteral("/proc/self/mountinfo"));
    if (!info.open(QIODevice::ReadOnly))
        return;
    for (const mounts::Mount &m : mounts::parse(QString::fromUtf8(info.readAll()))) {
        if (m.point == path && m.readOnly) {
            const QVariantMap r = row(id);
            // The list may still be the one from before the mount: go by what UDisks2 named.
            emit said(id, drivelist::readOnlyNote(r.value(QStringLiteral("type")).toString(), r.value(QStringLiteral("name")).toString()));
            return;
        }
    }
}

} // namespace uqportal
