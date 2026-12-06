// The mount table: which paths are on network or automounted filesystems.
#include "mounts.h"

#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstMounts : public QObject {
    Q_OBJECT
private slots:
    void parseAndType()
    {
        const QString info =
            "22 1 0:21 / / rw,relatime shared:1 - ext4 /dev/vda rw\n"
            "40 22 0:35 / /mnt/nas rw shared:20 - nfs4 nas:/share rw\n"
            "41 22 0:36 / /home/u/My\\040Box rw - fuse.sshfs u@box: rw\n"
            "42 40 0:37 / /mnt/nas/local rw - ext4 /dev/vdb rw\n"
            "43 22 0:38 / /media/auto rw - autofs systemd-1 rw\n"
            "garbage line\n";
        const auto t = mounts::parse(info);
        QCOMPARE(t.size(), 5);
        QCOMPARE(t[2].point, QString("/home/u/My Box"));
        QCOMPARE(mounts::typeOf("/home/u/file", t), QString("ext4"));
        QCOMPARE(mounts::typeOf("/mnt/nas", t), QString("nfs4"));
        QCOMPARE(mounts::typeOf("/mnt/nas/a/b", t), QString("nfs4"));
        QCOMPARE(mounts::typeOf("/mnt/nas/local/x", t), QString("ext4"));
        QCOMPARE(mounts::typeOf("/mnt/nasty", t), QString("ext4"));
        QCOMPARE(mounts::typeOf("/home/u/My Box/doc", t), QString("fuse.sshfs"));
        QVERIFY(mounts::isSlowType("nfs4"));
        QVERIFY(mounts::isSlowType("fuse.sshfs"));
        QVERIFY(mounts::isSlowType("autofs"));
        QVERIFY(!mounts::isSlowType("ext4"));
        QVERIFY(!mounts::isSlowType("fuse.portal"));
    }

    void readOnlyFromEitherOptions()
    {
        // The new kernel NTFS driver opens a hibernated Windows drive read-only by itself: only
        // the super options (last field) say "ro" then.
        const QString info = "40 30 8:17 / /run/media/u/WIN rw,nosuid,nodev,relatime shared:1 - ntfs /dev/sdb1 ro,uid=1000\n"
                             "41 30 8:18 / /run/media/u/CD ro,nosuid shared:2 - iso9660 /dev/sr0 ro\n"
                             "42 30 8:19 / /run/media/u/STICK rw,relatime shared:3 - exfat /dev/sdc1 rw,errors=remount-ro\n";
        const auto t = mounts::parse(info);
        QCOMPARE(t.size(), 3);
        QVERIFY(t[0].readOnly);
        QVERIFY(t[1].readOnly);
        QVERIFY(!t[2].readOnly);
    }

    void localDirs()
    {
        QTemporaryDir d;
        QVERIFY(!mounts::isSlow(d.path()));
        QVERIFY(mounts::isDirWithin(d.path(), 100));
        QVERIFY(!mounts::isDirWithin(d.path() + "/nope", 100));
        QVERIFY(!mounts::isDirWithin("", 100));
    }
};

QTEST_GUILESS_MAIN(TstMounts)
#include "tst_mounts.moc"
