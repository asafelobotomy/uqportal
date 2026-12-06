// Which block devices the side list shows as drives, what they are called and what can be done
// with them; and UDisks2's errors as sentences.
#include "drivelist.h"

#include <QTest>

using namespace uqportal::drivelist;

namespace {
Block fs(const QString &path, const QString &label, quint64 size, const QString &drive, const QStringList &mounts = {})
{
    Block b;
    b.path = path;
    b.label = label;
    b.usage = "filesystem";
    b.type = "ext4";
    b.size = size;
    b.drive = drive;
    b.backing = "/";
    b.filesystem = true;
    b.mounts = mounts;
    return b;
}
QVariantMap named(const QVariantList &rows, const QString &name)
{
    for (const QVariant &v : rows)
        if (v.toMap().value("name").toString() == name)
            return v.toMap();
    return {};
}
} // namespace

class TstDrives : public QObject {
    Q_OBJECT
private slots:
    void sizes()
    {
        QCOMPARE(sizeText(512), QString("512 B"));
        QCOMPARE(sizeText(31914983424ULL), QString("32 GB"));
        QCOMPARE(sizeText(1500000000ULL), QString("1.5 GB"));
        QCOMPARE(sizeText(2000398934016ULL), QString("2 TB"));
    }

    void systemPartitionsStayOutAndSticksComeFirst()
    {
        QHash<QString, Disk> disks;
        disks["/d/nvme"] = Disk{false, false, false, "", "Samsung 990"};
        disks["/d/usb"] = Disk{true, false, true, "usb", "SanDisk Ultra"};
        Block root = fs("/b/nvme0n1p2", "", 500000000000ULL, "/d/nvme", {"/"});
        root.system = true;
        Block efi = fs("/b/nvme0n1p1", "", 500000000, "/d/nvme", {"/boot/efi"});
        efi.system = true;
        Block other = fs("/b/nvme0n1p3", "", 100000000000ULL, "/d/nvme"); // an unlabelled, unmounted system partition
        other.system = true;
        Block data = fs("/b/nvme0n1p4", "Games", 900000000000ULL, "/d/nvme", {"/mnt/games"});
        data.system = true;
        Block hidden = fs("/b/sdb9", "RECOVERY", 1000, "/d/usb");
        hidden.ignore = true;
        Block swap;
        swap.path = "/b/nvme0n1p5";
        swap.usage = "other";
        swap.drive = "/d/nvme";
        const Block stick = fs("/b/sdb1", "", 31914983424ULL, "/d/usb");
        const Block photos = fs("/b/sdc1", "PHOTOS", 64000000000ULL, "/d/usb", {"/run/media/me/PHOTOS"});

        const QVariantList r = rows({root, efi, other, data, hidden, swap, stick, photos}, disks);
        QStringList names;
        for (const QVariant &v : r)
            names << v.toMap().value("name").toString();
        QCOMPARE(names, QStringList({"32 GB drive", "PHOTOS", "Games"}));

        const QVariantMap s = named(r, "32 GB drive");
        QCOMPARE(s.value("mounted").toBool(), false);
        QCOMPARE(s.value("path").toString(), QString());
        QCOMPARE(s.value("canEject").toBool(), true);
        QCOMPARE(s.value("icon").toString(), QString("drive-removable-media"));
        QCOMPARE(s.value("detail").toString(), QString("32 GB, ext4, SanDisk Ultra"));
        QCOMPARE(named(r, "PHOTOS").value("path").toString(), QString("/run/media/me/PHOTOS"));
        const QVariantMap g = named(r, "Games");
        QCOMPARE(g.value("icon").toString(), QString("drive-harddisk"));
        QCOMPARE(g.value("canEject").toBool(), true); // mounted: it can be unmounted
        QCOMPARE(g.value("removable").toBool(), false);
    }

    void anEncryptedDriveIsLockedUntilItsInsideShows()
    {
        QHash<QString, Disk> disks;
        disks["/d/usb"] = Disk{true, false, true, "usb", ""};
        Block luks;
        luks.path = "/b/sdb1";
        luks.usage = "crypto";
        luks.type = "crypto_LUKS";
        luks.size = 16000000000ULL;
        luks.drive = "/d/usb";
        luks.backing = "/";
        luks.encrypted = true;
        QVariantList r = rows({luks}, disks);
        QCOMPARE(r.size(), 1);
        QCOMPARE(r.first().toMap().value("name").toString(), QString("16 GB encrypted drive"));
        QCOMPARE(r.first().toMap().value("locked").toBool(), true);
        QCOMPARE(r.first().toMap().value("detail").toString(), QString("16 GB, locked"));

        Block inside = fs("/b/dm_2d0", "Vault", 15990000000ULL, "/", {"/run/media/me/Vault"});
        inside.backing = "/b/sdb1";
        r = rows({luks, inside}, disks);
        QCOMPARE(r.size(), 1);
        const QVariantMap v = r.first().toMap();
        QCOMPARE(v.value("id").toString(), QString("/b/dm_2d0"));
        QCOMPARE(v.value("locked").toBool(), false);
        // It is on the USB stick its outside is on.
        QCOMPARE(v.value("removable").toBool(), true);
        QCOMPARE(v.value("icon").toString(), QString("drive-removable-media"));
    }

    void errorsAreSentences()
    {
        const QString busy = errorText("org.freedesktop.UDisks2.Error.DeviceBusy", "target is busy", "PHOTOS", "eject");
        QVERIFY(busy.startsWith("“PHOTOS” is in use."));
        QCOMPARE(errorText("org.freedesktop.UDisks2.Error.NotAuthorizedDismissed", "", "X", "mount"), QString());
        QCOMPARE(errorText("org.freedesktop.UDisks2.Error.NotAuthorized", "", "X", "mount"),
                 QString("You aren't allowed to mount “X”."));
        QCOMPARE(errorText("org.freedesktop.UDisks2.Error.Failed", "Error unlocking /dev/sdb1: Failed to activate device: Incorrect passphrase", "Vault", "unlock"),
                 QString("That passphrase doesn't open “Vault”."));
        QCOMPARE(errorText("org.freedesktop.UDisks2.Error.Failed",
                           "GDBus.Error:org.freedesktop.UDisks2.Error.Failed: wrong fs type", "X", "mount"),
                 QString("Couldn't mount “X”: wrong fs type"));
    }

    void kindsAndBitLocker()
    {
        QHash<QString, Disk> disks;
        disks["/d/usb"] = Disk{true, false, true, "usb", "SanDisk Ultra"};
        Block win = fs("/b/sdb1", "WIN", 64000000000ULL, "/d/usb", {"/run/media/u/WIN"});
        win.type = "ntfs";
        win.readOnly = true;
        Block bl;
        bl.path = "/b/sdb2";
        bl.usage = "crypto";
        bl.type = "BitLocker";
        bl.size = 32000000000ULL;
        bl.drive = "/d/usb";
        bl.backing = "/";
        bl.encrypted = true;
        const QVariantList rows = uqportal::drivelist::rows({win, bl}, disks);
        const QVariantMap w = named(rows, "WIN");
        QCOMPARE(w.value("kind").toString(), QString("NTFS"));
        QVERIFY(w.value("readOnly").toBool());
        QCOMPARE(w.value("detail").toString(), QString("64 GB, NTFS, read-only, SanDisk Ultra"));
        const QVariantMap b = named(rows, "32 GB BitLocker drive");
        QVERIFY(b.value("locked").toBool());
        QVERIFY(b.value("bitlocker").toBool());
        QCOMPARE(b.value("detail").toString(), QString("32 GB, BitLocker, locked, SanDisk Ultra"));
        QCOMPARE(kindName("vfat"), QString("FAT"));
        QCOMPARE(kindName("hfsplus"), QString("Mac (HFS+)"));
        QCOMPARE(kindName("zfs_member"), QString("zfs_member"));
    }

    void formatsAndNames()
    {
        const QVariantList f = formats();
        QCOMPARE(f.first().toMap().value("type").toString(), QString("exfat"));
        QStringList types;
        for (const QVariant &v : f)
            types << v.toMap().value("type").toString();
        QCOMPARE(types, QStringList({"exfat", "ntfs", "vfat", "ext4", "btrfs"}));
        QCOMPARE(labelProblem("exfat", "HOLIDAYS"), QString());
        QVERIFY(labelProblem("exfat", "HOLIDAYS 2026").contains("at most 11"));
        QCOMPARE(labelProblem("ntfs", "Windows games: 2026"), QString());
        QVERIFY(!labelProblem("vfat", "A:B").isEmpty());
        QVERIFY(!labelProblem("vfat", "ÄPFEL").isEmpty());
        QCOMPARE(labelProblem("vfat", "CAR MUSIC"), QString());
        QCOMPARE(packageFor("mkfs.exfat"), QString("exfatprogs"));
        QCOMPARE(packageFor("/usr/bin/mkntfs"), QString("ntfsprogs"));
        QCOMPARE(packageFor("ntfsfix"), QString("ntfsprogs"));
        QCOMPARE(packageFor("mkfs.vfat"), QString("dosfstools"));
        QCOMPARE(packageFor("fsck.vfat"), QString("dosfstools"));
        QCOMPARE(packageFor("mkfs.btrfs"), QString("btrfs-progs"));
        QCOMPARE(packageFor("mkfs.ext4"), QString("e2fsprogs"));
    }

    void readOnlyNotesAndUnknownKinds()
    {
        QVERIFY(readOnlyNote("ntfs", "WIN").contains("Fast Startup"));
        QVERIFY(readOnlyNote("ext4", "DATA").contains("Check and repair"));
        QCOMPARE(errorText("org.freedesktop.UDisks2.Error.Failed",
                           "Error mounting /dev/sdb1 at /run/media/u/MAC: Filesystem type apfs not configured in kernel.", "MAC", "mount"),
                 QString("This computer can't open “MAC”: its kind of drive isn't supported here."));
        QVERIFY(errorText("org.freedesktop.UDisks2.Error.Failed", "Error mounting /dev/sdb1: Windows is hibernated, refused to mount.", "WIN", "mount")
                    .startsWith("“WIN” can't be opened: Windows didn't fully shut down"));
        QCOMPARE(errorText("org.freedesktop.DBus.Error.ServiceUnknown", "", "STICK", "format"),
                 QString("The disk service (udisks2) isn't answering, so “STICK” can't be formatted."));
        QCOMPARE(errorText("org.freedesktop.DBus.Error.NoReply", "", "STICK", "rename"),
                 QString("The disk service (udisks2) isn't answering, so “STICK” can't be renamed."));
    }
};

QTEST_GUILESS_MAIN(TstDrives)
#include "tst_drives.moc"
