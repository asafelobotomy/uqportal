#include "props.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

static void write(const QString &path, int bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray(bytes, 'x'));
}

class TstProps : public QObject {
    Q_OBJECT
private slots:
    void measuresFilesAndEverythingBelowFolders()
    {
        QTemporaryDir dir;
        write(dir.path() + "/a.txt", 100);
        write(dir.path() + "/D/b.txt", 20);
        write(dir.path() + "/D/.hidden", 3);
        write(dir.path() + "/D/E/c.txt", 4);
        QVERIFY(QFile::link(dir.path() + "/a.txt", dir.path() + "/D/link"));
        const std::atomic_bool go{false};
        const props::Total t = props::measure({dir.path() + "/a.txt", dir.path() + "/D"}, go);
        QCOMPARE(t.bytes, qint64(127)); // the link's target isn't counted twice
        QCOMPARE(t.files, 5);
        QCOMPARE(t.folders, 1);
        QVERIFY(t.whole);
    }
    void aLinkToAFolderIsNotFollowed()
    {
        QTemporaryDir dir;
        write(dir.path() + "/big/x", 1000);
        QDir().mkpath(dir.path() + "/D");
        QVERIFY(QFile::link(dir.path() + "/big", dir.path() + "/D/shortcut"));
        const std::atomic_bool go{false};
        const props::Total t = props::measure({dir.path() + "/D"}, go);
        QCOMPARE(t.bytes, qint64(0));
        QCOMPARE(t.files, 1);
    }
    void stoppingSaysItIsNotWhole()
    {
        QTemporaryDir dir;
        write(dir.path() + "/D/x", 10);
        const std::atomic_bool halt{true};
        QVERIFY(!props::measure({dir.path() + "/D"}, halt).whole);
    }
    void accessIsSaidInWords()
    {
        QCOMPARE(props::accessText(false, true, true), QString("You can open and change it"));
        QCOMPARE(props::accessText(false, true, false), QString("You can open it, but not change it"));
        QCOMPARE(props::accessText(true, false, false), QString("You can't look inside it"));
    }
    void infoAndTheCountedTotal()
    {
        QTemporaryDir dir;
        write(dir.path() + "/D/notes.txt", 42);
        Props p;
        const QVariantMap file = p.info(dir.path() + "/D/notes.txt");
        QCOMPARE(file.value("name").toString(), QString("notes.txt"));
        QCOMPARE(file.value("folder").toString(), dir.path() + "/D");
        QCOMPARE(file.value("size").toDouble(), 42.0);
        QCOMPARE(file.value("isDir").toBool(), false);
        QVERIFY(file.value("modified").toDouble() > 0);
        QCOMPARE(p.info(dir.path() + "/D").value("size").toDouble(), -1.0);
        QVERIFY(p.info(dir.path() + "/nothing").isEmpty());

        QSignalSpy spy(&p, &Props::totalChanged);
        p.measure({dir.path() + "/D"});
        QCOMPARE(p.total().value("done").toBool(), false);
        QTRY_VERIFY(p.total().value("done").toBool());
        QCOMPARE(p.total().value("bytes").toDouble(), 42.0);
        QCOMPARE(p.total().value("files").toInt(), 1);
        QVERIFY(spy.count() >= 2);
    }
    void canRunAsAProgram()
    {
        QTemporaryDir d;
        const QString f = d.filePath("run.sh");
        write(f, 4);
        QVERIFY(QFile::setPermissions(f, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser
                                             | QFileDevice::WriteUser | QFileDevice::ReadGroup));
        Props p;
        QVERIFY(p.info(f).value("canRun").toBool());
        QVERIFY(!p.info(f).value("executable").toBool());
        QCOMPARE(p.setExecutable(f, true), QString());
        const auto perms = QFileInfo(f).permissions();
        QVERIFY(perms & QFileDevice::ExeOwner);
        QVERIFY(perms & QFileDevice::ExeGroup); // the group may read it, so it may run it
        QVERIFY(!(perms & QFileDevice::ExeOther)); // others may not read it
        QCOMPARE(p.setExecutable(f, false), QString());
        QVERIFY(!(QFileInfo(f).permissions() & QFileDevice::ExeOwner));
        QVERIFY(!p.info(d.path()).value("canRun").toBool()); // a folder
        QVERIFY(!p.setExecutable(d.path(), true).isEmpty());
        QVERIFY(QFile::link(f, d.filePath("link")));
        QVERIFY(!p.setExecutable(d.filePath("link"), true).isEmpty());
    }

    void accessIsChangedForOneClassAtATime()
    {
        using P = QFileDevice;
        const int rw = P::ReadOwner | P::ReadUser | P::WriteOwner | P::WriteUser;
        QCOMPARE(props::withAccess(rw, false, "group", "read", true), rw | P::ReadGroup);
        QCOMPARE(props::withAccess(rw, false, "owner", "write", false), int(P::ReadOwner | P::ReadUser));
        // A folder's look-inside bit goes with read.
        QCOMPARE(props::withAccess(0, true, "other", "read", true), int(P::ReadOther | P::ExeOther));
        QTemporaryDir d;
        const QString f = d.filePath("a.txt");
        write(f, 3);
        QVERIFY(QFile::setPermissions(f, P::Permissions(rw)));
        Props p;
        QVERIFY(p.info(f).value("canChange").toBool());
        QCOMPARE(p.setAccess(f, "other", "read", true), QString());
        QVERIFY(QFileInfo(f).permissions() & P::ReadOther);
        QCOMPARE(p.info(f).value("permsText").toString(), QString("rw----r--"));
        QVERIFY(!p.setAccess(d.filePath("none"), "other", "read", true).isEmpty());
    }

    void checksumsOfAFile()
    {
        QTemporaryDir d;
        const QString f = d.filePath("abc");
        QFile out(f);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write("abc");
        out.close();
        std::atomic_bool stop{false};
        const props::Sums s = props::checksums(f, stop);
        QCOMPARE(s.md5, QString("900150983cd24fb0d6963f7d28e17f72"));
        QCOMPARE(s.sha1, QString("a9993e364706816aba3e25717850c26c9cd0d89d"));
        QCOMPARE(s.sha256, QString("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        QVERIFY(s.sha512.startsWith("ddaf35a193617aba"));
        QVERIFY(!props::checksums(d.path(), stop).error.isEmpty()); // a folder
        Props p;
        QSignalSpy spy(&p, &Props::sumsChanged);
        p.sum(f);
        QTRY_VERIFY(p.sums().value("done").toBool());
        QCOMPARE(p.sums().value("md5").toString(), s.md5);
    }
};

QTEST_GUILESS_MAIN(TstProps)
#include "tst_props.moc"
