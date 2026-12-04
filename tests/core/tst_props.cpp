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
};

QTEST_GUILESS_MAIN(TstProps)
#include "tst_props.moc"
