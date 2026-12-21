// The folder list: hidden files, filters, search, folders only, sorting, live updates.
#include "foldermodel.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QElapsedTimer>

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

    // Sets the folder and waits for its last entry.
    static void load(FolderModel &m, const QString &folder)
    {
        QSignalSpy spy(&m, &FolderModel::loaded);
        m.setFolder(folder);
        QVERIFY(m.loading());
        QVERIFY(spy.wait(3000));
        QVERIFY(!m.loading());
    }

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
        load(m, d.path());
        QCOMPARE(names(m), QStringList({"zdir", "a2.PNG", "a10.png", "b.txt"}));
        QVERIFY(m.get(0).value("isDir").toBool());
        QVERIFY(m.writable());
        QCOMPARE(m.get(1).value("isImage").toBool(), true);
    }

    void options()
    {
        FolderModel m;
        load(m, d.path());
        m.setShowHidden(true);
        QVERIFY(names(m).contains(".hidden"));
        m.setShowHidden(false);
        m.setGlobs({"*.png"});
        QCOMPARE(names(m), QStringList({"zdir", "a2.PNG", "a10.png"}));
        m.setSearch("10");
        QCOMPARE(names(m), QStringList({"a10.png"}));
        m.setSearch("A?.png"); // a pattern: the whole name, any case
        QCOMPARE(names(m), QStringList({"a2.PNG"}));
        m.setSearch("*0*");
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
        load(m, d.path() + "/gone");
        QCOMPARE(m.count(), 0);
        QVERIFY(!m.error().isEmpty());
    }

    void followsChanges()
    {
        FolderModel m;
        load(m, d.path());
        const int before = m.count();
        QSignalSpy spy(&m, &FolderModel::countChanged);
        touch(d.path() + "/new.txt");
        QVERIFY(spy.wait(3000));
        QCOMPARE(m.count(), before + 1);
    }

    // A big folder: setFolder returns at once, the first rows come before the rest, and a
    // reload keeps the rows shown until the new list is complete (and finding the same entries
    // changes nothing at all).
    void bigFolderStreams()
    {
        QTemporaryDir big;
        for (int i = 0; i < 3000; ++i)
            touch(big.path() + QString("/f%1.txt").arg(i));
        FolderModel m;
        QSignalSpy counts(&m, &FolderModel::countChanged);
        load(m, big.path());
        QCOMPARE(m.count(), 3000);
        QVERIFY(counts.count() >= 2); // cleared, first batch, the rest
        QSignalSpy reloaded(&m, &FolderModel::loaded);
        counts.clear();
        m.reload();
        QCOMPARE(m.count(), 3000);
        QVERIFY(reloaded.wait(3000));
        QCOMPARE(counts.count(), 0);
        QCOMPARE(m.count(), 3000);
        QVERIFY(m.fresh());
        // A file come on disk: the same list kept up to date, not a new one.
        const int rev = m.revision();
        touch(big.path() + "/zzz.txt");
        QVERIFY(reloaded.wait(5000));
        QCOMPARE(m.count(), 3001);
        QVERIFY(!m.fresh());
        QVERIFY(m.revision() > rev);
        QCOMPARE(m.rowsOf({big.path() + "/zzz.txt", big.path() + "/f10.txt", "/nowhere"}),
                 QList<int>({3000, 10, -1}));
        QCOMPARE(m.pathsOf({3000, 99999}), QStringList({big.path() + "/zzz.txt", QString()}));
        // A search is a new list again.
        m.setSearch("f1");
        QVERIFY(m.fresh());
    }

    // A folder that keeps changing (a copy into it) is still read again while it does, not only
    // once the changes stop.
    void busyFolderStillUpdates()
    {
        QTemporaryDir busy;
        FolderModel m;
        load(m, busy.path());
        QElapsedTimer clock;
        clock.start();
        int i = 0;
        while (m.count() == 0 && clock.elapsed() < 4000) {
            touch(busy.path() + QString("/part%1").arg(i++));
            QTest::qWait(50);
        }
        QVERIFY2(m.count() > 0, "the list never showed the files while they kept coming");
        QVERIFY(clock.elapsed() < 2500);
    }

    // Searching looks below the folder too, after the folder's own finds, and stops at the
    // search box's next change.
    void searchBelow()
    {
        QTemporaryDir root;
        QDir(root.path()).mkpath("a/b/c");
        QDir(root.path()).mkpath(".secret");
        touch(root.path() + "/report-top.txt");
        touch(root.path() + "/a/b/c/Report-deep.txt");
        touch(root.path() + "/a/other.txt");
        touch(root.path() + "/.secret/report-hidden.txt");
        FolderModel m;
        load(m, root.path());
        QSignalSpy done(&m, &FolderModel::searchingChanged);
        m.setSearch("report");
        QCOMPARE(names(m), QStringList({"report-top.txt"}));
        QTRY_VERIFY(names(m).size() == 2);
        QTRY_VERIFY(!m.searching());
        QCOMPARE(names(m), QStringList({"report-top.txt", "Report-deep.txt"}));
        QCOMPARE(m.data(m.index(1), FolderModel::Where).toString(), QString("a/b/c"));
        m.setGlobs({"*.png"});
        QCOMPARE(m.count(), 0);
        m.setGlobs({});
        m.setSearch("r");
        QCOMPARE(names(m), QStringList({"report-top.txt"})); // one letter: this folder only
        m.setSearch("");
        m.setSearchBelow(false);
        m.setSearch("report");
        QTest::qWait(400);
        QCOMPARE(m.count(), 1);
    }

    // With "Search inside files too", files holding the words follow the finds by name, with
    // the line found; a file found by name too is listed once.
    void searchInside()
    {
        QTemporaryDir root;
        QDir(root.path()).mkpath("a/b");
        const auto write = [](const QString &path, const QByteArray &text) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write(root.path() + "/budget.txt", "rent\nThe Budget for March\n");
        write(root.path() + "/notes.md", "first\n  remember the budget meeting  \nlast\n");
        write(root.path() + "/a/b/plan.txt", "no budget yet\n");
        write(root.path() + "/other.txt", "nothing\n");
        FolderModel m;
        load(m, root.path());
        m.setSearchInside(true);
        m.setSearch("budget");
        QTRY_VERIFY(names(m).size() == 3);
        QTRY_VERIFY(!m.searching());
        QCOMPARE(names(m), QStringList({"budget.txt", "notes.md", "plan.txt"}));
        QCOMPARE(m.data(m.index(0), FolderModel::Line).toString(), QString("The Budget for March"));
        QCOMPARE(m.data(m.index(1), FolderModel::Line).toString(), QString("…budget meeting"));
        QCOMPARE(m.data(m.index(2), FolderModel::Where).toString(), QString("a/b"));
        m.setSearch("bu"); // two letters: names only
        QTest::qWait(400);
        QCOMPARE(names(m), QStringList({"budget.txt"}));
        m.setSearchInside(false);
        m.setSearch("budget");
        QTest::qWait(400);
        QCOMPARE(names(m), QStringList({"budget.txt"}));
    }

    // Switching folder mid-load: only the new folder's entries end up in the list.
    void switchMidLoad()
    {
        QTemporaryDir small;
        touch(small.path() + "/only.txt");
        FolderModel m;
        QSignalSpy spy(&m, &FolderModel::loaded);
        m.setFolder(QDir::rootPath() + "usr/share");
        m.setFolder(small.path());
        QVERIFY(spy.wait(3000));
        QTRY_VERIFY(!m.loading());
        QCOMPARE(names(m), QStringList({"only.txt"}));
    }
};

QTEST_GUILESS_MAIN(TstFolderModel)
#include "tst_foldermodel.moc"
