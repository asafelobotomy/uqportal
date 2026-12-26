// What a copy keeps besides the bytes (dates, extended attributes), special files, and the
// flush before a move to another drive removes the original.
#include "transfer.h"
#include "transferkeep.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>

using namespace uqportal;

namespace {
void touch(const QString &path, const QByteArray &data = "x")
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}
void setOld(const QString &path, const QDateTime &when)
{
    const struct timespec t[2] = {{when.toSecsSinceEpoch(), 0}, {when.toSecsSinceEpoch(), 0}};
    QCOMPARE(::utimensat(AT_FDCWD, QFile::encodeName(path).constData(), t, AT_SYMLINK_NOFOLLOW), 0);
}
QDateTime changed(const QString &path)
{
    struct stat st;
    return ::lstat(QFile::encodeName(path).constData(), &st) == 0 ? QDateTime::fromSecsSinceEpoch(st.st_mtim.tv_sec)
                                                                  : QDateTime();
}
bool setNote(const QString &path, const QByteArray &value)
{
    return ::lsetxattr(QFile::encodeName(path).constData(), "user.xdg.comment", value.constData(), size_t(value.size()), 0) == 0;
}
QByteArray note(const QString &path)
{
    QByteArray v(64, '\0');
    const ssize_t n = ::lgetxattr(QFile::encodeName(path).constData(), "user.xdg.comment", v.data(), size_t(v.size()));
    return n < 0 ? QByteArray("<none>") : v.left(n);
}
bool isPipe(const QString &path)
{
    struct stat st;
    return ::lstat(QFile::encodeName(path).constData(), &st) == 0 && S_ISFIFO(st.st_mode);
}
} // namespace

class TstKeeping : public QObject {
    Q_OBJECT
private slots:
    void foldersAndLinksKeepTheirDates()
    {
        QTemporaryDir d;
        QDir root(d.path());
        root.mkpath("src/sub");
        root.mkdir("dst");
        touch(d.filePath("src/sub/f"));
        QVERIFY(QFile::link("sub/f", d.filePath("src/link")));
        const QDateTime old = QDateTime::fromSecsSinceEpoch(1000000000); // 2001
        for (const char *p : {"src/sub/f", "src/link", "src/sub", "src"})
            setOld(d.filePath(p), old.addDays(qstrlen(p)));
        QCOMPARE(transfer::run({d.filePath("src")}, d.filePath("dst"), false).error, QString());
        for (const char *p : {"src/sub/f", "src/link", "src/sub", "src"})
            QCOMPARE(changed(d.filePath(QStringLiteral("dst/") + p)), old.addDays(qstrlen(p)));
        // Copying read the originals: their dates are as they were.
        QCOMPARE(changed(d.filePath("src/sub")), old.addDays(7));
    }

    void notesAndTagsComeAlong()
    {
        QTemporaryDir d;
        QDir root(d.path());
        root.mkpath("src/sub");
        root.mkdir("dst");
        touch(d.filePath("src/sub/f"));
        if (!setNote(d.filePath("src/sub/f"), "from the bank"))
            QSKIP("this drive keeps no extended attributes");
        QVERIFY(setNote(d.filePath("src/sub"), "taxes"));
        QCOMPARE(transfer::run({d.filePath("src")}, d.filePath("dst"), false).error, QString());
        QCOMPARE(note(d.filePath("dst/src/sub/f")), QByteArray("from the bank"));
        QCOMPARE(note(d.filePath("dst/src/sub")), QByteArray("taxes"));
        QCOMPARE(note(d.filePath("dst/src")), QByteArray("<none>"));
    }

    void aPipeIsMadeAgainAndHoldsNothingUp()
    {
        QTemporaryDir d;
        QDir root(d.path());
        root.mkpath("src");
        root.mkdir("dst");
        touch(d.filePath("src/before"));
        QCOMPARE(::mkfifo(QFile::encodeName(d.filePath("src/pipe")).constData(), 0640), 0);
        touch(d.filePath("src/z-after"), "still copied");
        QVERIFY(transfer::isSpecial(d.filePath("src/pipe")));
        QVERIFY(!transfer::isSpecial(d.filePath("src/before")));
        QVERIFY(!transfer::isSpecial(d.filePath("src")));
        // Nobody writes to the pipe: opening it to read would never come back, and the test
        // would be killed by its time limit.
        QCOMPARE(transfer::run({d.filePath("src")}, d.filePath("dst"), false).error, QString());
        QVERIFY(isPipe(d.filePath("dst/src/pipe")));
        QCOMPARE(QFileInfo(d.filePath("dst/src/pipe")).permissions() & QFileDevice::Permissions(0x7777),
                 QFileInfo(d.filePath("src/pipe")).permissions() & QFileDevice::Permissions(0x7777));
        QVERIFY(QFile::exists(d.filePath("dst/src/z-after")));
        // On its own too, and a move takes it along.
        QCOMPARE(transfer::run({d.filePath("src/pipe")}, d.filePath("dst"), true).error, QString());
        QVERIFY(isPipe(d.filePath("dst/pipe")));
        QVERIFY(!QFileInfo::exists(d.filePath("src/pipe")));
    }

    void aMoveToAnotherDriveWaitsForTheDrive()
    {
        // Two drives: the temporary folder and the memory drive.
        QTemporaryDir a, b(QStringLiteral("/dev/shm/uqportal-keep-XXXXXX"));
        if (!b.isValid())
            QSKIP("no /dev/shm here");
        struct stat sa, sb;
        QCOMPARE(::stat(QFile::encodeName(a.path()).constData(), &sa), 0);
        QCOMPARE(::stat(QFile::encodeName(b.path()).constData(), &sb), 0);
        if (sa.st_dev == sb.st_dev)
            QSKIP("the temporary folder is on the memory drive");
        QDir(a.path()).mkpath("album/one");
        touch(a.filePath("album/one/song"), "la la");
        setOld(a.filePath("album"), QDateTime::fromSecsSinceEpoch(1000000000));

        // The drive fails as the copy ends: the original stays whole, nothing half-made is left.
        qputenv("UQPORTAL_TEST_FLUSH_FAILS", "1");
        QVERIFY(!transfer::moveItem(a.filePath("album"), b.filePath("album")));
        qunsetenv("UQPORTAL_TEST_FLUSH_FAILS");
        QVERIFY(QFile::exists(a.filePath("album/one/song")));
        QCOMPARE(QDir(b.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden), QStringList());

        QVERIFY(transfer::flushDrive(b.filePath("album")));
        QVERIFY(transfer::moveItem(a.filePath("album"), b.filePath("album")));
        QVERIFY(!QFile::exists(a.filePath("album")));
        QFile song(b.filePath("album/one/song"));
        QVERIFY(song.open(QIODevice::ReadOnly));
        QCOMPARE(song.readAll(), QByteArray("la la"));
        QCOMPARE(changed(b.filePath("album")), QDateTime::fromSecsSinceEpoch(1000000000));
    }
};

QTEST_GUILESS_MAIN(TstKeeping)
#include "tst_keeping.moc"
