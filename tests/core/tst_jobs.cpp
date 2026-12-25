// The job queue: jobs run one after another in the background, a clash waits for an answer,
// Cancel stops a job, and Undo takes back copies, renames, new files and the trash.
#include "jobs.h"

#include <QDir>
#include <QFile>
#include <QProcess>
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

class TstJobs : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
private slots:
    void initTestCase()
    {
        qputenv("XDG_DATA_HOME", m_home.filePath("share").toUtf8());
        qputenv("HOME", m_home.path().toUtf8());
    }

    void jobsQueueAndFinishInOrder()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("f"));
        touch(d.filePath("g"));
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        jobs.transfer({d.filePath("f")}, d.filePath("to"), true);
        QVERIFY(jobs.busy());
        jobs.transfer({d.filePath("g")}, d.filePath("to"), false);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 2, 5000);
        QCOMPARE(done.at(0).at(0).toString(), QString());
        QVERIFY(!jobs.busy());
        QVERIFY(QFile::exists(d.filePath("to/f")));
        QVERIFY(QFile::exists(d.filePath("to/g")));
        QCOMPARE(jobs.undoLabel(), QString("Copy of “g”"));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(!QFile::exists(d.filePath("to/g")));
        QCOMPARE(jobs.undoLabel(), QString("Move of “f”"));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("f")));
        QCOMPARE(jobs.undoLabel(), QString());
        QVERIFY(!jobs.undo().isEmpty());
    }

    void thingsComeOutOfAnArchive()
    {
        QTemporaryDir d;
        QDir().mkpath(d.filePath("src/docs"));
        touch(d.filePath("src/docs/a.txt"), "alpha");
        touch(d.filePath("src/b.txt"), "beta");
        QProcess tar;
        tar.setWorkingDirectory(d.filePath("src"));
        tar.start("bsdtar", {"--format", "zip", "-cf", d.filePath("x.zip"), "docs", "b.txt"});
        QVERIFY(tar.waitForFinished() && tar.exitCode() == 0);
        const QString top = "archive:" + d.filePath("x.zip");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QSignalSpy opened(&jobs, &Jobs::unpackedToOpen);
        jobs.extractPicked({top + "//docs/a.txt"}, d.filePath("to"));
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 5000);
        QCOMPARE(done.at(0).at(0).toString(), QString());
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("alpha"));
        QCOMPARE(jobs.undoLabel(), QString("Unpacking of “to”"));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(!QFileInfo::exists(d.filePath("to")));

        jobs.openFromArchive(top + "//b.txt");
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 5000);
        QCOMPARE(opened.at(0).at(0).toString(), top + "//b.txt");
        const QString path = opened.at(0).at(1).toString();
        QCOMPARE(QFileInfo(path).fileName(), QString("b.txt"));
        QCOMPARE(slurp(path), QByteArray("beta"));
        QCOMPARE(opened.at(0).at(2).toString(), QString("text/plain"));
        QVERIFY(jobs.undoLabel().isEmpty());
        QDir(QFileInfo(path).absolutePath()).removeRecursively();
    }

    void aPasswordIsAskedForThenUsed()
    {
        QTemporaryDir d;
        touch(d.filePath("s.txt"), "hush");
        QProcess tar;
        tar.setWorkingDirectory(d.path());
        tar.start("bsdtar", {"--format", "zip", "--options", "zip:encryption=zipcrypt", "--passphrase", "pw", "-cf", "s.zip", "s.txt"});
        QVERIFY(tar.waitForFinished() && tar.exitCode() == 0);
        QFile::remove(d.filePath("s.txt"));
        const QString zip = d.filePath("s.zip");
        Jobs jobs;
        QSignalSpy asked(&jobs, &Jobs::needsPassword);
        QSignalSpy done(&jobs, &Jobs::finished);
        jobs.extract({zip}, d.path());
        QTRY_COMPARE_WITH_TIMEOUT(asked.size(), 1, 20000);
        QCOMPARE(asked.at(0).at(0).toString(), zip);
        QVERIFY(!asked.at(0).at(1).toBool());
        QVERIFY(!jobs.triedPassword(zip));
        jobs.unlock(zip, "nope");
        QTRY_COMPARE_WITH_TIMEOUT(asked.size(), 2, 20000);
        QVERIFY(asked.at(1).at(1).toBool()); // wrong
        jobs.unlock(zip, "pw");
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 3, 20000);
        QCOMPARE(done.at(2).at(0).toString(), QString());
        QCOMPARE(slurp(d.filePath("s.txt")), QByteArray("hush"));
        // The password is kept for the next job.
        jobs.extract({zip}, d.filePath("again"));
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 4, 20000);
        QCOMPARE(slurp(d.filePath("again/s.txt")), QByteArray("hush"));
        QCOMPARE(asked.size(), 2);
        // Closing the question drops what waited: a later password doesn't start it.
        const QString other = d.filePath("t.zip");
        QFile::copy(zip, other);
        jobs.extract({other}, d.filePath("dropped"));
        QTRY_COMPARE_WITH_TIMEOUT(asked.size(), 3, 5000);
        jobs.dropLocked(other);
        jobs.unlock(other, "pw");
        QTest::qWait(300);
        QVERIFY(!jobs.busy());
        QVERIFY(!QFileInfo::exists(d.filePath("dropped")));
    }

    void aClashWaitsForItsAnswer()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a.txt"), "new");
        touch(d.filePath("to/a.txt"), "old");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QSignalSpy asked(&jobs, &Jobs::conflictChanged);
        jobs.transfer({d.filePath("a.txt")}, d.filePath("to"), false);
        QVERIFY(asked.wait(5000));
        QCOMPARE(jobs.conflict().value("name").toString(), QString("a.txt"));
        QCOMPARE(jobs.conflict().value("left").toInt(), 0);
        QVERIFY(done.isEmpty());
        QVERIFY(jobs.busy());
        jobs.answer("replace", false);
        QVERIFY(jobs.conflict().isEmpty());
        QVERIFY(done.wait(5000));
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("new"));
        // Undo removes the copy and brings the replaced file back from the trash.
        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("old"));
    }

    void cancelAnswersAWaitingClash()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a"), "new");
        touch(d.filePath("to/a"), "old");
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QSignalSpy asked(&jobs, &Jobs::conflictChanged);
        jobs.transfer({d.filePath("a")}, d.filePath("to"), true);
        QVERIFY(asked.wait(5000));
        jobs.cancel();
        QVERIFY(done.wait(5000));
        QVERIFY(done.first().at(2).toString().startsWith("Stopped"));
        QCOMPARE(slurp(d.filePath("to/a")), QByteArray("old"));
        QCOMPARE(slurp(d.filePath("a")), QByteArray("new"));
    }

    void renameManyIsOneUndo()
    {
        QTemporaryDir d;
        Jobs jobs;
        for (const char *n : {"a.jpg", "b.jpg", "c.jpg", "taken.jpg"})
            QCOMPARE(jobs.newFile(d.path(), n), QString());
        const QStringList paths{d.filePath("a.jpg"), d.filePath("b.jpg"), d.filePath("c.jpg")};
        // A taken name, or one name twice, and nothing moves.
        QVERIFY(jobs.renameMany(paths, {"x.jpg", "taken.jpg", "z.jpg"}).contains("already here"));
        QVERIFY(jobs.renameMany(paths, {"x.jpg", "x.jpg", "z.jpg"}).contains("Two of them"));
        QVERIFY(!jobs.renameMany(paths, {"x.jpg", "a/b", "z.jpg"}).isEmpty());
        QVERIFY(QFile::exists(d.filePath("a.jpg")));
        QCOMPARE(jobs.renameMany(paths, {"Trip 1.jpg", "b.jpg", "Trip 3.jpg"}), QString());
        QVERIFY(QFile::exists(d.filePath("Trip 1.jpg")) && QFile::exists(d.filePath("b.jpg")) && QFile::exists(d.filePath("Trip 3.jpg")));
        QCOMPARE(jobs.undoLabel(), QString("Rename of 2 items"));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("a.jpg")) && QFile::exists(d.filePath("c.jpg")));
        QVERIFY(!QFile::exists(d.filePath("Trip 1.jpg")));
    }

    void renameNewAndTrashCanBeUndone()
    {
        QTemporaryDir d;
        Jobs jobs;
        QCOMPARE(jobs.newFile(d.path(), "n.txt"), QString());
        QCOMPARE(jobs.rename(d.filePath("n.txt"), "m.txt"), QString());
        QCOMPARE(jobs.newFolder(d.path(), "dir"), QString());
        QCOMPARE(jobs.trash({d.filePath("m.txt"), d.filePath("dir")}), QString());
        QVERIFY(QDir(d.path()).isEmpty());
        QCOMPARE(jobs.undoLabel(), QString("Move to trash of 2 items"));
        QCOMPARE(jobs.undo(), QString());
        QVERIFY(QFile::exists(d.filePath("m.txt")));
        QVERIFY(QFileInfo(d.filePath("dir")).isDir());
        QCOMPARE(jobs.undo(), QString()); // the new folder
        QCOMPARE(jobs.undo(), QString()); // the rename
        QVERIFY(QFile::exists(d.filePath("n.txt")));
        QCOMPARE(jobs.undo(), QString()); // the new file
        QVERIFY(QDir(d.path()).isEmpty());
        QVERIFY(!jobs.trash({d.filePath("gone")}).isEmpty());
    }

    void removeForGoodDeletesLinksNotWhatTheyPointTo()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("folder/inner");
        touch(d.filePath("folder/inner/a"));
        touch(d.filePath("file"));
        QDir(d.path()).mkdir("kept");
        touch(d.filePath("kept/b"));
        QVERIFY(QFile::link(d.filePath("kept"), d.filePath("link")));
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QCOMPARE(jobs.removeForGood({d.filePath("folder"), d.filePath("file"), d.filePath("link")}), QString());
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).toString(), QString());
        QVERIFY(!QFileInfo::exists(d.filePath("folder")));
        QVERIFY(!QFileInfo::exists(d.filePath("file")));
        QVERIFY(!QFileInfo(d.filePath("link")).isSymLink());
        QVERIFY(QFile::exists(d.filePath("kept/b")));
        QCOMPARE(jobs.undoLabel(), QString()); // nothing to undo
    }
    void aBigDeleteCanBeStopped()
    {
        QTemporaryDir d;
        for (int i = 0; i < 3000; ++i) {
            if (i % 100 == 0)
                QDir(d.path()).mkpath(QStringLiteral("big/%1").arg(i / 100));
            touch(d.filePath(QStringLiteral("big/%1/%2").arg(i / 100).arg(i)));
        }
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        QCOMPARE(jobs.removeForGood({d.filePath("big")}), QString());
        QVERIFY(jobs.busy());
        jobs.cancel();
        QVERIFY(done.wait(5000));
        QVERIFY(done.first().at(2).toString().startsWith("Stopped"));
        QVERIFY(QFileInfo::exists(d.filePath("big"))); // stopped before it was all gone
    }
    void removeForGoodRefusesTheHomeFolderAndTopFolders()
    {
        QTemporaryDir d;
        touch(d.filePath("file"));
        Jobs jobs;
        for (const QString &p : {m_home.path(), m_home.path() + "/", QString("/usr"), QString("/"), QString("rel")}) {
            QVERIFY2(!jobs.removeForGood({d.filePath("file"), p}).isEmpty(), qPrintable(p));
            QVERIFY(QFile::exists(d.filePath("file"))); // nothing goes when one is refused
        }
        QVERIFY(QFileInfo::exists(m_home.path()));
    }
    void closingWithAJobWaitingDoesNotHang()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a"));
        touch(d.filePath("to/a"));
        auto *jobs = new Jobs;
        QSignalSpy asked(jobs, &Jobs::conflictChanged);
        jobs->transfer({d.filePath("a")}, d.filePath("to"), false);
        QVERIFY(asked.wait(5000));
        delete jobs; // must return
        QCOMPARE(slurp(d.filePath("to/a")), QByteArray("x"));
    }
};

QTEST_GUILESS_MAIN(TstJobs)
#include "tst_jobs.moc"
