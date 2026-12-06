#include "drives.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFile>

#include "mounts.h"
#include "udisks.h"

using Ifaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Ifaces>;
Q_DECLARE_METATYPE(Ifaces)
Q_DECLARE_METATYPE(Objects)

namespace uqportal {

using drivelist::Block;
using drivelist::Disk;
using namespace udisks;

namespace {

QString objPath(const QVariant &v)
{
    return v.value<QDBusObjectPath>().path();
}

/// UDisks sends paths as NUL-terminated byte arrays.
QString bytes(QByteArray b)
{
    while (b.endsWith('\0'))
        b.chop(1);
    return QString::fromLocal8Bit(b);
}

QStringList mountPoints(const QVariant &v)
{
    QStringList out;
    const QList<QByteArray> list = v.canConvert<QDBusArgument>() ? qdbus_cast<QList<QByteArray>>(v.value<QDBusArgument>())
                                                                 : v.value<QList<QByteArray>>();
    for (const QByteArray &b : list)
        out << bytes(b);
    return out;
}

} // namespace

Drives::Drives(QObject *parent, const QDBusConnection &bus) : QObject(parent), m_bus(bus)
{
    qDBusRegisterMetaType<Ifaces>();
    qDBusRegisterMetaType<Objects>();
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, &Drives::refresh);
    // Anything that comes, goes or changes below UDisks2 means: read the list again, soon.
    m_bus.connect(kService, kRoot, kObjects, QStringLiteral("InterfacesAdded"), this, SLOT(soon()));
    m_bus.connect(kService, kRoot, kObjects, QStringLiteral("InterfacesRemoved"), this, SLOT(soon()));
    m_bus.connect(kService, QString(), QStringLiteral("org.freedesktop.DBus.Properties"),
                  QStringLiteral("PropertiesChanged"), this, SLOT(soon()));
    auto *watch = new QDBusServiceWatcher(kService, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watch, &QDBusServiceWatcher::serviceOwnerChanged, this, &Drives::soon);
    connect(watch, &QDBusServiceWatcher::serviceOwnerChanged, this, &Drives::readTools);
    refresh();
    readTools();
}

void Drives::refresh()
{
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(kRoot, kObjects, QStringLiteral("GetManagedObjects"), {}), 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<Objects> reply = *w;
        m_blocks.clear();
        m_disks.clear();
        m_available = !reply.isError();
        QFile info(QStringLiteral("/proc/self/mountinfo"));
        const QList<mounts::Mount> table = info.open(QIODevice::ReadOnly) ? mounts::parse(QString::fromUtf8(info.readAll()))
                                                                          : QList<mounts::Mount>();
        if (m_available) {
            const Objects objects = reply.value();
            for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
                const Ifaces &ifaces = it.value();
                if (ifaces.contains(kDrive)) {
                    const QVariantMap d = ifaces.value(kDrive);
                    Disk disk;
                    disk.removable = d.value(QStringLiteral("Removable")).toBool() || d.value(QStringLiteral("MediaRemovable")).toBool();
                    disk.ejectable = d.value(QStringLiteral("Ejectable")).toBool();
                    disk.canPowerOff = d.value(QStringLiteral("CanPowerOff")).toBool();
                    disk.bus = d.value(QStringLiteral("ConnectionBus")).toString();
                    disk.name = (d.value(QStringLiteral("Vendor")).toString() + QLatin1Char(' ')
                                 + d.value(QStringLiteral("Model")).toString()).simplified();
                    m_disks.insert(it.key().path(), disk);
                }
                if (!ifaces.contains(kBlock))
                    continue;
                const QVariantMap p = ifaces.value(kBlock);
                Block b;
                b.path = it.key().path();
                b.label = p.value(QStringLiteral("IdLabel")).toString();
                b.usage = p.value(QStringLiteral("IdUsage")).toString();
                b.type = p.value(QStringLiteral("IdType")).toString();
                b.size = p.value(QStringLiteral("Size")).toULongLong();
                b.ignore = p.value(QStringLiteral("HintIgnore")).toBool();
                b.system = p.value(QStringLiteral("HintSystem")).toBool();
                b.drive = objPath(p.value(QStringLiteral("Drive")));
                b.backing = objPath(p.value(QStringLiteral("CryptoBackingDevice")));
                b.filesystem = ifaces.contains(kFs);
                b.encrypted = ifaces.contains(kCrypt);
                if (b.filesystem)
                    b.mounts = mountPoints(ifaces.value(kFs).value(QStringLiteral("MountPoints")));
                for (const mounts::Mount &m : table)
                    b.readOnly = b.readOnly || (!b.mounts.isEmpty() && m.point == b.mounts.first() && m.readOnly);
                m_blocks.append(b);
            }
        }
        const QVariantList list = drivelist::rows(m_blocks, m_disks);
        if (list != m_list || !m_available) {
            m_list = list;
        }
        emit changed();
    });
}

QVariantMap Drives::row(const QString &id) const
{
    for (const QVariant &v : m_list) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == id)
            return m;
    }
    return {};
}

void Drives::setWorking(const QString &id)
{
    if (m_working == id)
        return;
    m_working = id;
    emit workingChanged();
}

void Drives::fail(const QString &id, const QString &doing, const QDBusPendingCall &callDone)
{
    const QDBusError e = callDone.error();
    setWorking(QString());
    emit failed(id, drivelist::errorText(e.name(), e.message(), row(id).value(QStringLiteral("name")).toString(), doing));
    refresh();
}

void Drives::mount(const QString &id)
{
    const QVariantMap r = row(id);
    if (r.value(QStringLiteral("mounted")).toBool()) {
        emit mounted(id, r.value(QStringLiteral("path")).toString());
        return;
    }
    mountNow(id);
}

void Drives::mountNow(const QString &id, const QString &note)
{
    setWorking(id);
    auto *w = new QDBusPendingCallWatcher(
        m_bus.asyncCall(call(id, kFs, QStringLiteral("Mount"), {QVariantMap()}), 60000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, note] {
        w->deleteLater();
        const QDBusPendingReply<QString> reply = *w;
        if (reply.isError()) {
            fail(id, QStringLiteral("mount"), *w);
            return;
        }
        setWorking(QString());
        refresh();
        emit mounted(id, reply.value());
        if (!note.isEmpty())
            emit said(id, note);
        noteReadOnly(id, reply.value());
    });
}

void Drives::unlock(const QString &id, const QString &passphrase)
{
    setWorking(id);
    auto *w = new QDBusPendingCallWatcher(
        m_bus.asyncCall(call(id, kCrypt, QStringLiteral("Unlock"), {passphrase, QVariantMap()}), 60000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id] {
        w->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> reply = *w;
        if (reply.isError()) {
            fail(id, QStringLiteral("unlock"), *w);
            return;
        }
        // What is inside is a drive of its own: mount it. The list may not have it yet, so the
        // call goes straight to its object.
        const QString inside = reply.value().path();
        auto *m = new QDBusPendingCallWatcher(
            m_bus.asyncCall(call(inside, kFs, QStringLiteral("Mount"), {QVariantMap()}), 60000), this);
        connect(m, &QDBusPendingCallWatcher::finished, this, [this, m, id, inside] {
            m->deleteLater();
            const QDBusPendingReply<QString> mountReply = *m;
            if (mountReply.isError()) {
                fail(id, QStringLiteral("mount"), *m);
                return;
            }
            setWorking(QString());
            refresh();
            emit mounted(inside, mountReply.value());
            noteReadOnly(id, mountReply.value());
        });
    });
}

void Drives::eject(const QString &id)
{
    const QVariantMap r = row(id);
    const QString name = r.value(QStringLiteral("name")).toString();
    setWorking(id);
    if (!r.value(QStringLiteral("mounted")).toBool()) {
        lockOrOff(id, name);
        return;
    }
    auto *w = new QDBusPendingCallWatcher(
        m_bus.asyncCall(call(id, kFs, QStringLiteral("Unmount"), {QVariantMap()}), 120000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, name] {
        w->deleteLater();
        if (w->isError() && !w->error().name().endsWith(QLatin1String("NotMounted"))) {
            fail(id, QStringLiteral("eject"), *w);
            return;
        }
        lockOrOff(id, name);
    });
}

/// After the unmount: lock an encrypted drive again, then power a removable one off (or eject
/// its disc). Each step is best effort: the files are already safe once it is unmounted.
void Drives::lockOrOff(const QString &id, const QString &name)
{
    QString outer = id;
    for (const Block &b : m_blocks) {
        if (b.path == id && b.backing.size() > 1)
            outer = b.backing;
    }
    QString drive;
    for (const Block &b : m_blocks) {
        if (b.path == outer)
            drive = b.drive;
    }
    const Disk disk = m_disks.value(drive);
    const bool removable = disk.removable || disk.ejectable || disk.bus == QLatin1String("usb");
    auto finish = [this, name](bool safe) {
        setWorking(QString());
        refresh();
        emit ejected(name, safe);
    };
    auto off = [this, drive, disk, removable, finish] {
        if (!removable || drive.size() <= 1 || !(disk.canPowerOff || disk.ejectable)) {
            finish(removable);
            return;
        }
        auto *w = new QDBusPendingCallWatcher(
            m_bus.asyncCall(call(drive, kDrive, disk.canPowerOff ? QStringLiteral("PowerOff") : QStringLiteral("Eject"),
                                 {QVariantMap()}), 60000), this);
        // Another partition still mounted keeps the disk on: the unmount itself still worked.
        connect(w, &QDBusPendingCallWatcher::finished, this, [w, finish] {
            w->deleteLater();
            finish(!w->isError());
        });
    };
    if (outer == id) {
        off();
        return;
    }
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(call(outer, kCrypt, QStringLiteral("Lock"), {QVariantMap()}), 60000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [w, off] {
        w->deleteLater();
        off();
    });
}

} // namespace uqportal
