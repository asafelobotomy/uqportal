#include "launch.h"

#include <QTemporaryDir>
#include <QTest>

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
