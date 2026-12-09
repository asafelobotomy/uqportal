#include "launch.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstring>

namespace {

/// A listening Unix socket at `path`, as a compositor's; -1 if it couldn't be made.
int listenAt(const QString &path)
{
    const QByteArray bytes = QFile::encodeName(path);
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, bytes.constData(), size_t(bytes.size()));
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0 || ::bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof addr) != 0 || ::listen(fd, 4) != 0)
        return -1;
    return fd;
}

} // namespace

using namespace uqportal::launch;

class TstLaunch : public QObject {
    Q_OBJECT
private slots:
    void toPathForms()
    {
        QCOMPARE(toPath("file:///tmp/a%20b", "/cwd", "/home/u"), QString("/tmp/a b"));
        QCOMPARE(toPath("~", "/cwd", "/home/u"), QString("/home/u"));
        QCOMPARE(toPath("~/Music", "/cwd", "/home/u"), QString("/home/u/Music"));
        QCOMPARE(toPath("notes", "/cwd", "/home/u"), QString("/cwd/notes"));
        QCOMPARE(toPath("/a/../b/", "/cwd", "/home/u"), QString("/b"));
        QCOMPARE(toPath(".", "/cwd", "/home/u"), QString("/cwd"));
    }
    void displayReachableOnlyWithALiveSocket()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // Nothing set and no wayland-0: no display at all.
        QVERIFY(!displayReachable(QString(), dir.path(), QString()));
        // X11 only: Qt can try it.
        QVERIFY(displayReachable(QString(), dir.path(), ":0"));
        // The session ended: WAYLAND_DISPLAY names a socket nobody listens on.
        QVERIFY(!displayReachable("wayland-1", dir.path(), QString()));
        QVERIFY(!displayReachable("wayland-1", dir.path(), ":0"));
        const int fd = listenAt(dir.filePath("wayland-1"));
        QVERIFY(fd >= 0);
        QVERIFY(displayReachable("wayland-1", dir.path(), QString()));
        QVERIFY(displayReachable(dir.filePath("wayland-1"), "/nowhere", QString()));
        // Neither set: libwayland's wayland-0.
        QVERIFY(!displayReachable(QString(), dir.path(), QString()));
        const int fd0 = listenAt(dir.filePath("wayland-0"));
        QVERIFY(fd0 >= 0);
        QVERIFY(displayReachable(QString(), dir.path(), QString()));
        ::close(fd0);
        // The compositor went away; its socket file stays behind.
        ::close(fd);
        QVERIFY(!displayReachable("wayland-1", dir.path(), QString()));
    }
    void nothingOpensTheFileManager()
    {
        const Launch l = parse({}, "/cwd", "/home/u");
        QCOMPARE(l.kind, Kind::Files);
        QVERIFY(l.paths.isEmpty());
    }
    void commandsStayCommands()
    {
        QCOMPARE(parse({"service"}, "/", "/").kind, Kind::Service);
        QCOMPARE(parse({"service", "--replace"}, "/", "/").kind, Kind::Service);
        QCOMPARE(parse({"--daemon"}, "/", "/").kind, Kind::Daemon);
        QVERIFY(parse({"--daemon"}, "/", "/").paths.isEmpty());
        for (const char *c : {"status", "enable", "disable", "config", "--help", "-h", "--version"})
            QCOMPARE(parse({QString::fromLatin1(c)}, "/", "/").kind, Kind::Cli);
    }
    void pathsOpenTheFileManager()
    {
        const Launch l = parse({"~/Music", "file:///tmp", "./x"}, "/cwd", "/home/u");
        QCOMPARE(l.kind, Kind::Files);
        QCOMPARE(l.paths, QStringList({"/home/u/Music", "/tmp", "/cwd/x"}));
        QCOMPARE(parse({"open", "notes"}, "/cwd", "/home/u").paths, QStringList({"/cwd/notes"}));
    }
    void selectShowsAPathInItsFolder()
    {
        const Launch l = parse({"--select", "/tmp/a", "--other"}, "/cwd", "/home/u");
        QCOMPARE(l.kind, Kind::Files);
        QVERIFY(l.select);
        QCOMPARE(l.paths, QStringList({"/tmp/a"}));
        QVERIFY(!parse({"/tmp/a"}, "/cwd", "/home/u").select);
    }
    void archiveShowsWhatIsInIt()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath("a.zip"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        const Launch l = parse({"--archive", "a.zip", dir.path()}, dir.path(), "/home/u");
        QCOMPARE(l.kind, Kind::Files);
        QCOMPARE(l.paths, QStringList({"archive:" + dir.filePath("a.zip"), dir.path()}));
        QCOMPARE(parse({"a.zip"}, dir.path(), "/home/u").paths, QStringList({dir.filePath("a.zip")}));
        QCOMPARE(toPath("archive:/a/b.zip//x/", "/cwd", "/home/u"), QString("archive:/a/b.zip//x"));
        QCOMPARE(toPath("archive:b.zip", "/cwd", "/home/u"), QString());
    }
    void aBareWordIsAPathOnlyWhenItExists()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("Reports"));
        const Launch there = parse({"Reports"}, dir.path(), "/home/u");
        QCOMPARE(there.kind, Kind::Files);
        QCOMPARE(there.paths, QStringList({dir.path() + "/Reports"}));
        const Launch typo = parse({"statsu"}, dir.path(), "/home/u");
        QCOMPARE(typo.kind, Kind::Unknown);
        QCOMPARE(typo.paths, QStringList({"statsu"}));
    }
    void aFolderNamedLikeACommandNeedsOpenOrADot()
    {
        QCOMPARE(parse({"./status"}, "/cwd", "/home/u").kind, Kind::Files);
        QCOMPARE(parse({"open", "status"}, "/cwd", "/home/u").paths, QStringList({"/cwd/status"}));
    }
};

QTEST_GUILESS_MAIN(TstLaunch)
#include "tst_launch.moc"
