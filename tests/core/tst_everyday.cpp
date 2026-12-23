// Everyday file work: Redo, merging folders, a pasted picture or text as a file, what a job
// made, pausing, and what the list knows about links and how much a folder holds.
#include "folderloader.h"
#include "jobs.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

namespace {
void touch(const QString &path, const QByteArray &data = "x")
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}
QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<unreadable>");
}
} // namespace

class TstEveryday : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
private slots:
    void initTestCase()
    {
        qputenv("XDG_DATA_HOME", m_home.filePath("share").toUtf8());
        qputenv("HOME", m_home.path().toUtf8());
    }

    void redoDoesAgainWhatUndoTookBack()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("f"));
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QCOMPARE(jobs.redo(), QString("There's nothing to redo."));
        jobs.transfer({d.filePath("f")}, d.filePath("to"), true);
        QVERIFY(done.wait(5000));
        QCOMPARE(jobs.redoLabel(), QString());
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("f")));
        QCOMPARE(jobs.redoLabel(), QString("Move of “f”"));
        QCOMPARE(jobs.redo(), QString());
        QVERIFY(done.wait(5000));
        QVERIFY(QFile::exists(d.filePath("to/f")) && !QFile::exists(d.filePath("f")));
        QCOMPARE(jobs.redoLabel(), QString());
        QCOMPARE(jobs.undoLabel(), QString("Move of “f”"));

        // The small changes too, in their order; something new drops what could be redone.
        QCOMPARE(jobs.newFolder(d.path(), "made"), QString());
        QCOMPARE(jobs.rename(d.filePath("made"), "named"), QString());
        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(!QFile::exists(d.filePath("made")) && !QFile::exists(d.filePath("named")));
        QCOMPARE(jobs.redoLabel(), QString("New folder “made”"));
        QCOMPARE(jobs.redo(), QString());
        QCOMPARE(jobs.redoLabel(), QString("Rename of “made”"));
        QCOMPARE(jobs.redo(), QString());
        QVERIFY(QFileInfo(d.filePath("named")).isDir());
        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(jobs.redoLabel(), QString("Rename of “made”"));
        QCOMPARE(jobs.newFolder(d.path(), "other"), QString());
        QCOMPARE(jobs.redoLabel(), QString());

        // The trash: redone, the file is in the trash again.
        touch(d.filePath("t.txt"));
        QCOMPARE(jobs.trash({d.filePath("t.txt")}), QString());
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("t.txt")));
        QCOMPARE(jobs.redo(), QString());
        QVERIFY(!QFile::exists(d.filePath("t.txt")));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("t.txt")));
    }

    void foldersMergeAndAClashInsideAsksAgain()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("A/sub");
        QDir(d.path()).mkpath("to/A/sub");
        touch(d.filePath("A/one"), "1");
        touch(d.filePath("A/both"), "new");
        touch(d.filePath("A/sub/deep"), "d");
        touch(d.filePath("to/A/two"), "2");
        touch(d.filePath("to/A/both"), "old");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QSignalSpy asked(&jobs, &Jobs::conflictChanged);
        QSignalSpy made(&jobs, &Jobs::made);
        jobs.transfer({d.filePath("A")}, d.filePath("to"), true);
        QVERIFY(asked.wait(5000));
        QCOMPARE(jobs.conflict().value("name").toString(), QString("A"));
        QVERIFY(jobs.conflict().value("merge").toBool());
        jobs.answer("merge", false);
        // "both" is in both: a file, so it can't be merged and is asked about on its own.
        QTRY_COMPARE_WITH_TIMEOUT(jobs.conflict().value("name").toString(), QString("both"), 5000);
        QVERIFY(!jobs.conflict().value("merge").toBool());
        jobs.answer("replace", true); // "the same for the others" must not replace the folder "sub"
        QTRY_COMPARE_WITH_TIMEOUT(jobs.conflict().value("name").toString(), QString("sub"), 5000);
        QVERIFY(jobs.conflict().value("merge").toBool());
        jobs.answer("merge", false);
        QVERIFY(done.wait(5000));
        QCOMPARE(done.last().at(0).toString(), QString());
        QCOMPARE(slurp(d.filePath("to/A/one")), QByteArray("1"));
        QCOMPARE(slurp(d.filePath("to/A/two")), QByteArray("2"));
        QCOMPARE(slurp(d.filePath("to/A/both")), QByteArray("new"));
        QCOMPARE(slurp(d.filePath("to/A/sub/deep")), QByteArray("d"));
        // Moved and emptied: the folder that came is gone (to the trash, so Undo has it).
        QVERIFY(!QFile::exists(d.filePath("A")));
        QVERIFY(!made.isEmpty());

        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(slurp(d.filePath("A/one")), QByteArray("1"));
        QCOMPARE(slurp(d.filePath("A/both")), QByteArray("new"));
        QCOMPARE(slurp(d.filePath("A/sub/deep")), QByteArray("d"));
        QCOMPARE(slurp(d.filePath("to/A/both")), QByteArray("old"));
        QVERIFY(!QFile::exists(d.filePath("to/A/one")) && QFile::exists(d.filePath("to/A/two")));
        QVERIFY(QFileInfo(d.filePath("to/A/sub")).isDir());
    }

    void aFileMeetingAFolderCannotMerge()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("to/x");
        touch(d.filePath("x"), "file");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QSignalSpy asked(&jobs, &Jobs::conflictChanged);
        jobs.transfer({d.filePath("x")}, d.filePath("to"), false);
        QVERIFY(asked.wait(5000));
        QVERIFY(!jobs.conflict().value("merge").toBool());
        jobs.answer("merge", false); // not offered; taken as Keep both
        QVERIFY(done.wait(5000));
        QVERIFY(QFileInfo(d.filePath("to/x")).isDir());
        QCOMPARE(slurp(d.filePath("to/x (copy)")), QByteArray("file"));
    }

    void pastedContentBecomesAFile()
    {
        QTemporaryDir d;
        Jobs jobs;
        QSignalSpy made(&jobs, &Jobs::made);
        QCOMPARE(jobs.newFileWith(d.path(), "Pasted text.txt", "hello"), QString());
        QCOMPARE(slurp(d.filePath("Pasted text.txt")), QByteArray("hello"));
        QCOMPARE(made.last().at(0).toStringList(), QStringList{d.filePath("Pasted text.txt")});
        QCOMPARE(jobs.newFileWith(d.path(), "Pasted text.txt", "again"), QString());
        QCOMPARE(slurp(d.filePath("Pasted text (copy).txt")), QByteArray("again"));
        QCOMPARE(slurp(d.filePath("Pasted text.txt")), QByteArray("hello"));
        // Undo: it holds something, so it goes to the trash, not away for good.
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(!QFile::exists(d.filePath("Pasted text (copy).txt")));
        QVERIFY(!jobs.newFileWith(d.filePath("nowhere"), "a.txt", "x").isEmpty());
    }

    void aPausedJobWaits()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("big"), QByteArray(4 * 1024 * 1024, 'b'));
        qputenv("UQPORTAL_SLOW_COPY_MS", "150");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        jobs.transfer({d.filePath("big")}, d.filePath("to"), false);
        jobs.setPaused(true);
        QVERIFY(jobs.paused());
        QTest::qWait(1500);
        QVERIFY(done.isEmpty());
        QVERIFY(!QFile::exists(d.filePath("to/big")));
        jobs.setPaused(false);
        QVERIFY(done.wait(8000));
        qunsetenv("UQPORTAL_SLOW_COPY_MS");
        QCOMPARE(QFileInfo(d.filePath("to/big")).size(), qint64(4 * 1024 * 1024));
        QVERIFY(!jobs.paused());
    }

    void theListKnowsLinksAndHowMuchAFolderHolds()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("dir");
        touch(d.filePath("dir/a"));
        touch(d.filePath("dir/.b"));
        touch(d.filePath("file"));
        QVERIFY(QFile::link("file", d.filePath("good")));
        QVERIFY(QFile::link("/no/such/place", d.filePath("bad")));
        const FileItem dir = readItem(QFileInfo(d.filePath("dir")), false, true);
        QCOMPARE(dir.count, 2);
        QVERIFY(!dir.link);
        QCOMPARE(readItem(QFileInfo(d.filePath("dir")), false).count, -1);
        const FileItem good = readItem(QFileInfo(d.filePath("good")), false);
        QVERIFY(good.link && !good.broken);
        QCOMPARE(good.target, QString("file"));
        const FileItem bad = readItem(QFileInfo(d.filePath("bad")), false);
        QVERIFY(bad.link && bad.broken);
        QCOMPARE(bad.target, QString("/no/such/place"));
        QVERIFY(!readItem(QFileInfo(d.filePath("file")), false).link);
    }
};

QTEST_GUILESS_MAIN(TstEveryday)
#include "tst_everyday.moc"
