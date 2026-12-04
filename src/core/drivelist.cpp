#include "drivelist.h"

#include <QVariantMap>
#include <algorithm>

namespace uqportal::drivelist {

namespace {

/// Where the system itself lives: never offered as a drive (Computer is "/").
bool isSystemMount(const QString &m)
{
    static const QStringList own = {QStringLiteral("/"), QStringLiteral("/boot"), QStringLiteral("/boot/efi"),
                                    QStringLiteral("/efi"), QStringLiteral("/home"), QStringLiteral("/var"),
                                    QStringLiteral("/usr"), QStringLiteral("/nix"), QStringLiteral("/.snapshots")};
    if (own.contains(m))
        return true;
    for (const QString &o : own) {
        if (o.size() > 1 && m.startsWith(o + QLatin1Char('/')))
            return true;
    }
    return false;
}

} // namespace

QString sizeText(quint64 bytes)
{
    static const char *const units[] = {"B", "kB", "MB", "GB", "TB", "PB"};
    double n = double(bytes);
    int u = 0;
    while (n >= 1000 && u < 5) {
        n /= 1000;
        ++u;
    }
    const bool whole = u == 0 || n >= 10 || qAbs(n - qRound(n)) < 0.05;
    return QStringLiteral("%1 %2").arg(whole ? QString::number(qRound(n)) : QString::number(n, 'f', 1), QLatin1String(units[u]));
}

QVariantList rows(const QList<Block> &blocks, const QHash<QString, Disk> &disks)
{
    QHash<QString, Block> byPath;
    QStringList unlocked; // locked devices that have their inside open
    for (const Block &b : blocks) {
        byPath.insert(b.path, b);
        if (b.backing.size() > 1)
            unlocked << b.backing;
    }
    struct Row {
        QVariantMap map;
        bool removable;
        QString name;
    };
    QList<Row> out;
    for (const Block &b : blocks) {
        const bool locked = b.encrypted && !unlocked.contains(b.path);
        if (b.ignore || (!b.filesystem && !locked))
            continue;
        if (std::any_of(b.mounts.cbegin(), b.mounts.cend(), isSystemMount))
            continue;
        // The inside of an unlocked drive is on the disk its outside is on.
        const Block &outer = b.backing.size() > 1 && byPath.contains(b.backing) ? byPath[b.backing] : b;
        const Disk disk = disks.value(outer.drive);
        const bool removable = disk.removable || disk.ejectable || disk.bus == QLatin1String("usb")
            || disk.bus == QLatin1String("sdio");
        // A system disk's other partitions (a second Linux, recovery) stay out unless mounted.
        if (outer.system && !removable && !locked && b.mounts.isEmpty() && b.label.isEmpty())
            continue;
        const QString size = sizeText(b.size);
        const QString name = !b.label.isEmpty() ? b.label
            : locked ? QStringLiteral("%1 encrypted drive").arg(size) : QStringLiteral("%1 drive").arg(size);
        QVariantMap m;
        m[QStringLiteral("id")] = b.path;
        m[QStringLiteral("name")] = name;
        m[QStringLiteral("path")] = b.mounts.value(0);
        m[QStringLiteral("mounted")] = !b.mounts.isEmpty();
        m[QStringLiteral("locked")] = locked;
        m[QStringLiteral("canEject")] = removable || !b.mounts.isEmpty();
        m[QStringLiteral("removable")] = removable;
        m[QStringLiteral("section")] = QStringLiteral("drives");
        m[QStringLiteral("icon")] = locked ? QStringLiteral("drive-harddisk-encrypted")
            : removable ? QStringLiteral("drive-removable-media") : QStringLiteral("drive-harddisk");
        QStringList detail{size};
        if (locked)
            detail << QStringLiteral("locked");
        else if (!b.type.isEmpty())
            detail << b.type;
        if (!disk.name.isEmpty())
            detail << disk.name;
        m[QStringLiteral("detail")] = detail.join(QStringLiteral(", "));
        out.append({m, removable, name});
    }
    std::stable_sort(out.begin(), out.end(), [](const Row &a, const Row &b) {
        if (a.removable != b.removable)
            return a.removable;
        return a.name.localeAwareCompare(b.name) < 0;
    });
    QVariantList list;
    for (const Row &r : out)
        list << r.map;
    return list;
}

QString errorText(const QString &dbusError, const QString &message, const QString &name, const QString &doing)
{
    const QString e = dbusError.section(QLatin1Char('.'), -1);
    if (e.startsWith(QLatin1String("NotAuthorized")))
        return e == QLatin1String("NotAuthorizedDismissed") ? QString()
                                                            : QStringLiteral("You aren't allowed to %1 “%2”.").arg(doing, name);
    if (e == QLatin1String("DeviceBusy"))
        return QStringLiteral("“%1” is in use. Close the files and apps using it, then try again.").arg(name);
    if (e == QLatin1String("AlreadyMounted") || e == QLatin1String("NotMounted"))
        return QString();
    if (e == QLatin1String("ServiceUnknown") || e == QLatin1String("NoReply"))
        return QStringLiteral("The disk service (udisks2) isn't answering, so “%1” can't be %2ed.").arg(name, doing);
    if (doing == QLatin1String("unlock") && message.contains(QLatin1String("passphrase"), Qt::CaseInsensitive))
        return QStringLiteral("That passphrase doesn't open “%1”.").arg(name);
    // UDisks' own words, without the "GDBus.Error:org…: " lead.
    QString m = message;
    const qsizetype colon = m.lastIndexOf(QLatin1String(": "));
    if (colon >= 0 && m.startsWith(QLatin1String("GDBus.Error")))
        m = m.mid(m.indexOf(QLatin1String(": ")) + 2);
    return QStringLiteral("Couldn't %1 “%2”: %3").arg(doing, name, m.isEmpty() ? e : m);
}

} // namespace uqportal::drivelist
