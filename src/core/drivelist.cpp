#include "drivelist.h"

#include <QHash>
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

/// "format" → "formatted", "rename" → "renamed".
QString past(const QString &verb)
{
    if (verb == QLatin1String("format"))
        return QStringLiteral("formatted");
    return verb.endsWith(QLatin1Char('e')) ? verb + QLatin1Char('d') : verb + QStringLiteral("ed");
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
        const bool bitlocker = b.type == QLatin1String("BitLocker");
        const QString name = !b.label.isEmpty() ? b.label
            : bitlocker ? QStringLiteral("%1 BitLocker drive").arg(size)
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
        m[QStringLiteral("type")] = b.type;
        m[QStringLiteral("kind")] = kindName(b.type);
        m[QStringLiteral("readOnly")] = !b.mounts.isEmpty() && b.readOnly;
        m[QStringLiteral("bitlocker")] = bitlocker;
        m[QStringLiteral("icon")] = locked ? QStringLiteral("drive-harddisk-encrypted")
            : removable ? QStringLiteral("drive-removable-media")
            // A disc image opened as a drive (driveimages.cpp).
            : b.path.contains(QLatin1String("/block_devices/loop")) ? QStringLiteral("media-optical") : QStringLiteral("drive-harddisk");
        QStringList detail{size};
        if (bitlocker)
            detail << QStringLiteral("BitLocker");
        if (locked)
            detail << QStringLiteral("locked");
        else if (!b.type.isEmpty() && !bitlocker)
            detail << kindName(b.type);
        if (!b.mounts.isEmpty() && b.readOnly)
            detail << QStringLiteral("read-only");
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

QString kindName(const QString &type)
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("ntfs"), QStringLiteral("NTFS")},
        {QStringLiteral("exfat"), QStringLiteral("exFAT")},
        {QStringLiteral("vfat"), QStringLiteral("FAT")},
        {QStringLiteral("btrfs"), QStringLiteral("Btrfs")},
        {QStringLiteral("xfs"), QStringLiteral("XFS")},
        {QStringLiteral("f2fs"), QStringLiteral("F2FS")},
        {QStringLiteral("hfsplus"), QStringLiteral("Mac (HFS+)")},
        {QStringLiteral("apfs"), QStringLiteral("Mac (APFS)")},
        {QStringLiteral("iso9660"), QStringLiteral("disc (ISO 9660)")},
        {QStringLiteral("udf"), QStringLiteral("disc (UDF)")},
        {QStringLiteral("crypto_LUKS"), QStringLiteral("encrypted (LUKS)")},
    };
    return names.value(type, type);
}

QVariantList formats()
{
    const auto f = [](const char *type, const char *name, const char *detail, int maxLabel) {
        return QVariantMap{{QStringLiteral("type"), QString::fromLatin1(type)},
                           {QStringLiteral("name"), QString::fromLatin1(name)},
                           {QStringLiteral("detail"), QString::fromUtf8(detail)},
                           {QStringLiteral("maxLabel"), maxLabel}};
    };
    return {
        f("exfat", "exFAT", "Works everywhere: Linux, Windows, Mac, cameras and TVs.", 11),
        f("ntfs", "NTFS", "For drives you also use with Windows. Macs can only read it.", 128),
        f("vfat", "FAT32", "For old devices, car stereos and game consoles. Files up to 4 GB.", 11),
        f("ext4", "ext4", "Linux only. Keeps Linux file permissions.", 16),
        f("btrfs", "Btrfs", "Linux only. Snapshots and checksums.", 255),
    };
}

QString packageFor(const QString &utility)
{
    const QString u = utility.section(QLatin1Char('/'), -1);
    if (u.contains(QLatin1String("exfat")))
        return QStringLiteral("exfatprogs");
    if (u.contains(QLatin1String("ntfs")) || u == QLatin1String("mkntfs"))
        return QStringLiteral("ntfsprogs");
    if (u.contains(QLatin1String("fat")) || u.contains(QLatin1String("dos")))
        return QStringLiteral("dosfstools");
    if (u.contains(QLatin1String("btrfs")))
        return QStringLiteral("btrfs-progs");
    if (u.contains(QLatin1String("xfs")))
        return QStringLiteral("xfsprogs");
    if (u.contains(QLatin1String("f2fs")))
        return QStringLiteral("f2fs-tools");
    if (u.contains(QLatin1String("e2fs")) || u.contains(QLatin1String("ext")) || u.startsWith(QLatin1String("e2")))
        return QStringLiteral("e2fsprogs");
    return u;
}

QString labelProblem(const QString &type, const QString &label)
{
    for (const QVariant &v : formats()) {
        const QVariantMap f = v.toMap();
        if (f.value(QStringLiteral("type")).toString() != type)
            continue;
        const int max = f.value(QStringLiteral("maxLabel")).toInt();
        if (label.size() > max)
            return QStringLiteral("%1 names can be at most %2 characters long.").arg(f.value(QStringLiteral("name")).toString()).arg(max);
    }
    if (type == QLatin1String("vfat")) {
        // FAT keeps names in the old DOS character set (shown in capitals), without * ? . , ; : / \ | + = < > [ ] "
        static const QString bad = QStringLiteral("*?.,;:/\\|+=<>[]\"");
        for (const QChar c : label) {
            if (c.unicode() > 127 || bad.contains(c))
                return QStringLiteral("FAT32 names can only use letters A to Z, numbers, spaces and - _ ! # $ % & ' ( ) @ ^ ` { } ~");
        }
    }
    return QString();
}

QString readOnlyNote(const QString &type, const QString &name)
{
    if (type == QLatin1String("ntfs"))
        return QStringLiteral("“%1” opened read-only: Windows didn't fully shut down (it is hibernated, or Fast Startup is on), "
                              "so writing to it now could lose files. To write to it, start Windows and choose Restart, "
                              "or turn off Fast Startup in Windows' power options.")
            .arg(name);
    return QStringLiteral("“%1” opened read-only. Its filesystem may need a check: Check and repair is in its menu.").arg(name);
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
        return QStringLiteral("The disk service (udisks2) isn't answering, so “%1” can't be %2.").arg(name, past(doing));
    if (message.contains(QLatin1String("not configured in kernel")) || message.contains(QLatin1String("unknown filesystem type")))
        return QStringLiteral("This computer can't open “%1”: its kind of drive isn't supported here.").arg(name);
    if (message.contains(QLatin1String("hibernated")) || message.contains(QLatin1String("unclean file system")))
        return readOnlyNote(QStringLiteral("ntfs"), name).replace(QStringLiteral("opened read-only: "), QStringLiteral("can't be opened: "));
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
