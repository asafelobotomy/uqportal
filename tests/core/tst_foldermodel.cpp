// The folder list: hidden files, filters, search, folders only, sorting, live updates.
#include "foldermodel.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

static void touch(const QString &path, int bytes = 0)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray(bytes, 'x'));
}

class TstFolderModel : public QObject {
    Q_OBJECT
    QTemporaryDir d;

    QStringList names(const FolderModel &m)
    {
        QStringList out;
        for (int i = 0; i < m.count(); ++i)
            out << m.get(i).value("name").toString();
        return out;
    }
private slots:
    void initTestCase()
    {
        touch(d.path() + "/b.txt", 10);
        touch(d.path() + "/a10.png", 300);
        touch(d.path() + "/a2.PNG", 20);
        touch(d.path() + "/.hidden");
        QDir(d.path()).mkdir("zdir");
    }

    void defaultOrder()
    {
        FolderModel m;
        m.setFolder(d.path());
        QCOMPARE(names(m), QStringList({"zdir", "a2.PNG", "a10.png", "b.txt"}));
        QVERIFY(m.get(0).value("isDir").toBool());
        QCOMPARE(m.get(1).value("isImage").toBool(), true);
    }

    void options()
    {
        FolderModel m;
        m.setFolder(d.path());
        m.setShowHidden(true);
        QVERIFY(names(m).contains(".hidden"));
        m.setShowHidden(false);
        m.setGlobs({"*.png"});
        QCOMPARE(names(m), QStringList({"zdir", "a2.PNG", "a10.png"}));
        m.setSearch("10");
        QCOMPARE(names(m), QStringList({"a10.png"}));
        m.setSearch("");
        m.setGlobs({});
        m.setDirsOnly(true);
        QCOMPARE(names(m), QStringList({"zdir"}));
        m.setDirsOnly(false);
        m.setSortKey("size");
        m.setFoldersFirst(false);
        QCOMPARE(names(m).first(), QString("a10.png"));
        QCOMPARE(m.indexOf("b.txt"), names(m).indexOf("b.txt"));
        QCOMPARE(m.indexOf("nope"), -1);
        QVERIFY(m.get(99).isEmpty());
    }

    void missingFolder()
    {
        FolderModel m;
        m.setFolder(d.path() + "/gone");
        QCOMPARE(m.count(), 0);
        QVERIFY(!m.error().isEmpty());
    }

    void followsChanges()
    {
        FolderModel m;
        m.setFolder(d.path());
        const int before = m.count();
        QSignalSpy spy(&m, &FolderModel::countChanged);
        touch(d.path() + "/new.txt");
        QVERIFY(spy.wait(3000));
        QCOMPARE(m.count(), before + 1);
    }
};

QTEST_GUILESS_MAIN(TstFolderModel)
#include "tst_foldermodel.moc"
