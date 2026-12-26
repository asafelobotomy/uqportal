#include "folderloader.h"
#include "jobs.h"
#include "transfer.h"
#include "trash.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>

using namespace uqportal;

static void write(const QString &path, const QByteArray &text = "x")
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}

class TstTrash : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
    QString m_work;

private slots:
    void initTestCase()
    {
        // The trash under test is this run's own.
        qputenv("XDG_DATA_HOME", (m_home.path() + "/share").toUtf8());
        m_work = m_home.path() + "/work";
        QDir().mkpath(m_work);
        QCOMPARE(trash::homeDir(), m_home.path() + "/share/Trash");
    }
    void cleanup() { trash::empty(trash::homeDir()); }

    void parsesARecord()
    {
        const trash::Entry e = trash::parseInfo("[Trash Info]\nPath=/home/u/My%20notes.txt\nDeletionDate=2026-12-04T10:20:30\n");
        QCOMPARE(e.original, QString("/home/u/My notes.txt"));
        QCOMPARE(e.deleted, QDateTime(QDate(2026, 12, 4), QTime(10, 20, 30)));
        // A drive's trash keeps paths relative to the drive.
        QCOMPARE(trash::parseInfo("[Trash Info]\nPath=Music/a.flac\n", "/run/media/u/USB").original,
                 QString("/run/media/u/USB/Music/a.flac"));
        QVERIFY(trash::parseInfo("Path=/outside/the/group\n").original.isEmpty());
        QVERIFY(trash::parseInfo("[Trash Info]\nPath=relative-without-a-drive\n").original.isEmpty());
    }
    void listsWhatWasTrashedAndWhereFrom()
    {
        write(m_work + "/a.txt");
        write(m_work + "/Folder/inner.txt");
        QString inTrash;
        QVERIFY(transfer::trashItem(m_work + "/a.txt", &inTrash));
        QVERIFY(transfer::trashItem(m_work + "/Folder"));
        const QList<trash::Entry> all = trash::list(trash::homeDir());
        QCOMPARE(all.size(), 2);
        QStringList originals;
        for (const trash::Entry &e : all) {
            originals << e.original;
            QVERIFY(e.deleted.isValid());
        }
        originals.sort();
        QCOMPARE(originals, QStringList({m_work + "/Folder", m_work + "/a.txt"}));
        QCOMPARE(trash::originalOf(inTrash), m_work + "/a.txt");
    }
    void thePlaceShowsOriginalNames()
    {
        // Two things with one name: the second lies in the trash under another name.
        write(m_work + "/one/notes.txt");
        write(m_work + "/two/notes.txt");
        QVERIFY(transfer::trashItem(m_work + "/one/notes.txt"));
        QVERIFY(transfer::trashItem(m_work + "/two/notes.txt"));
        QFuture<FolderBatch> f = loadFolder(trash::kPlace);
        f.waitForFinished();
        const FolderBatch b = f.results().last();
        QVERIFY(b.done);
        QCOMPARE(b.items.size(), 2);
        QStringList wheres;
        for (const FileItem &it : b.items) {
            QCOMPARE(it.name, QString("notes.txt"));
            QVERIFY(it.path.startsWith(trash::homeDir() + "/files/"));
            QVERIFY(it.used > 0);
            wheres << it.where;
        }
        wheres.sort();
        QCOMPARE(wheres, QStringList({m_work + "/one", m_work + "/two"}));
    }
    void findsTheTrashesOnOtherDrives()
    {
        const QString usb = m_home.path() + "/usb", nas = m_home.path() + "/shared", bare = m_home.path() + "/bare";
        write(usb + "/.Trash-1000/files/old.txt");
        write(usb + "/.Trash-1000/info/old.txt.trashinfo", "[Trash Info]\nPath=Docs/old.txt\nDeletionDate=2026-12-01T08:00:00\n");
        write(usb + "/.Trash-1001/files/not-mine.txt");
        write(nas + "/.Trash/1000/files/n.txt");
        QDir().mkpath(bare);
        QCOMPARE(trash::dirsUnder({usb, nas, bare}, 1000), QStringList({usb + "/.Trash-1000", nas + "/.Trash/1000"}));
        QCOMPARE(trash::topOf(usb + "/.Trash-1000"), usb);
        QCOMPARE(trash::topOf(nas + "/.Trash/1000"), nas);
        QCOMPARE(trash::topOf(trash::homeDir()), QString());
        // A record on a drive names the place from the drive's top.
        const auto list = trash::list(usb + "/.Trash-1000");
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().original, usb + "/Docs/old.txt");
        QCOMPARE(trash::originalOf(usb + "/.Trash-1000/files/old.txt"), usb + "/Docs/old.txt");
        // Restore and delete for good work there as in the home trash.
        Jobs jobs;
        QCOMPARE(jobs.restore({usb + "/.Trash-1000/files/old.txt"}), QString());
        QVERIFY(QFile::exists(usb + "/Docs/old.txt"));
        QVERIFY(!QFile::exists(usb + "/.Trash-1000/info/old.txt.trashinfo"));
        QVERIFY(trash::erase(nas + "/.Trash/1000/files/n.txt"));
        QCOMPARE(trash::empty(usb + "/.Trash-1001"), 0);
        QVERIFY(trash::dirs().contains(trash::homeDir()));
    }

    void restorePutsItBack()
    {
        write(m_work + "/r/keep.txt", "kept");
        QString inTrash;
        QVERIFY(transfer::trashItem(m_work + "/r/keep.txt", &inTrash));
        QDir(m_work + "/r").removeRecursively(); // its folder went too
        Jobs jobs;
        QCOMPARE(jobs.restore({inTrash}), QString());
        QFile f(m_work + "/r/keep.txt");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("kept"));
        QVERIFY(trash::list(trash::homeDir()).isEmpty());
        QVERIFY(QDir(trash::homeDir() + "/info").isEmpty());
    }
    void restoreNeverOverwrites()
    {
        write(m_work + "/c/x.txt", "old");
        QString inTrash;
        QVERIFY(transfer::trashItem(m_work + "/c/x.txt", &inTrash));
        write(m_work + "/c/x.txt", "new");
        Jobs jobs;
        QVERIFY(jobs.restore({inTrash}).contains("“x.txt” wasn't put back"));
        QFile f(m_work + "/c/x.txt");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("new"));
        QVERIFY(QFileInfo::exists(inTrash));
    }
    void eraseOnlyTouchesTheTrash()
    {
        write(m_work + "/e/gone.txt");
        write(m_work + "/e/stays.txt");
        QString inTrash;
        QVERIFY(transfer::trashItem(m_work + "/e/gone.txt", &inTrash));
        QVERIFY(!trash::erase(m_work + "/e/stays.txt"));
        QVERIFY(!trash::erase(trash::homeDir() + "/files"));
        QVERIFY(!trash::erase(trash::homeDir() + "/files/.."));
        QVERIFY(QFileInfo::exists(m_work + "/e/stays.txt"));
        // Jobs deletes away from the window: finished() says how it went.
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QCOMPARE(jobs.erase({inTrash}), QString());
        QVERIFY(done.wait(5000));
        QCOMPARE(done.takeFirst().at(0).toString(), QString());
        QVERIFY(!QFileInfo::exists(inTrash));
        QVERIFY(QDir(trash::homeDir() + "/info").isEmpty());
        jobs.erase({m_work + "/e/stays.txt"});
        QVERIFY(done.wait(5000));
        QVERIFY(done.takeFirst().at(0).toString().contains("Couldn't delete “stays.txt”"));
        QVERIFY(QFileInfo::exists(m_work + "/e/stays.txt"));
    }
    void emptyRemovesEverythingAndStrayRecords()
    {
        write(m_work + "/m/1.txt");
        write(m_work + "/m/D/2.txt");
        QVERIFY(transfer::trashItem(m_work + "/m/1.txt"));
        QVERIFY(transfer::trashItem(m_work + "/m/D"));
        write(trash::homeDir() + "/info/ghost.trashinfo", "[Trash Info]\nPath=/nowhere\n");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QCOMPARE(jobs.emptyTrash(), QString());
        QVERIFY(jobs.busy()); // a job, not a wait in the window
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).toString(), QString());
        QVERIFY(QDir(trash::homeDir() + "/files").isEmpty());
        QVERIFY(QDir(trash::homeDir() + "/info").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstTrash)
#include "tst_trash.moc"
