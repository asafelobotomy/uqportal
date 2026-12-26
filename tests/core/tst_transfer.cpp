// Copy and move into a folder: name clashes, part files, cancelling, and taking it all back.
#include "journal.h"
#include "transfer.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;
using transfer::Action;
using transfer::Step;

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
/// Every name below `dir`, hidden ones too: a part file left behind would show here.
QStringList names(const QString &dir)
{
    return QDir(dir).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
}
transfer::Hooks answering(Action a, bool all = false, int *asked = nullptr)
{
    transfer::Hooks h;
    h.ask = [a, all, asked](const transfer::Conflict &) {
        if (asked)
            ++*asked;
        return transfer::Choice{a, all};
    };
    return h;
}
} // namespace

class TstTransfer : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
private slots:
    void initTestCase()
    {
        // The trash goes under a home of the test's own.
        qputenv("XDG_DATA_HOME", m_home.filePath("share").toUtf8());
        qputenv("HOME", m_home.path().toUtf8());
    }

    void freeNames()
    {
        QTemporaryDir d;
        QCOMPARE(transfer::freeName(d.path(), "a.txt"), QString("a.txt"));
        touch(d.filePath("a.tar.gz"));
        QCOMPARE(transfer::freeName(d.path(), "a.tar.gz"), QString("a (copy).tar.gz"));
        touch(d.filePath("a (copy).tar.gz"));
        QCOMPARE(transfer::freeName(d.path(), "a.tar.gz"), QString("a (copy 2).tar.gz"));
        touch(d.filePath(".bashrc"));
        QCOMPARE(transfer::freeName(d.path(), ".bashrc"), QString(".bashrc (copy)"));
        QDir(d.path()).mkdir("v1.2");
        QCOMPARE(transfer::freeName(d.path(), "v1.2"), QString("v1.2 (copy)"));
    }

    void linksAreMadeAndTakenBack()
    {
        QTemporaryDir d;
        touch(d.filePath("a.txt"), "hello");
        QDir(d.path()).mkdir("in");
        auto r = transfer::link({d.filePath("a.txt")}, d.filePath("in"));
        QCOMPARE(r.error, QString());
        QCOMPARE(QFileInfo(d.filePath("in/a.txt")).symLinkTarget(), d.filePath("a.txt"));
        r = transfer::link({d.filePath("a.txt")}, d.path()); // beside itself: "Link to a.txt"
        QCOMPARE(QFileInfo(d.filePath("Link to a.txt")).symLinkTarget(), d.filePath("a.txt"));
        QCOMPARE(journal::undo(r.steps), QString());
        QVERIFY(!QFileInfo(d.filePath("Link to a.txt")).isSymLink());
        QCOMPARE(slurp(d.filePath("a.txt")), QByteArray("hello"));
    }

    void copyBesideItselfKeepsBothWithoutAsking()
    {
        QTemporaryDir d;
        touch(d.filePath("a.txt"), "hello");
        int asked = 0;
        const auto r = transfer::run({d.filePath("a.txt")}, d.path(), false, answering(Action::Replace, false, &asked));
        QCOMPARE(r.error, QString());
        QCOMPARE(asked, 0);
        QCOMPARE(slurp(d.filePath("a (copy).txt")), QByteArray("hello"));
        QCOMPARE(slurp(d.filePath("a.txt")), QByteArray("hello"));
    }

    void copyAndMoveFolders()
    {
        QTemporaryDir d;
        QDir root(d.path());
        root.mkpath("src/sub");
        root.mkdir("dst");
        touch(d.filePath("src/sub/f"));
        touch(d.filePath("src/.hidden"));
        QVERIFY(QFile::link("sub/f", d.filePath("src/link")));
        QCOMPARE(transfer::run({d.filePath("src")}, d.filePath("dst"), false).error, QString());
        QVERIFY(QFile::exists(d.filePath("dst/src/sub/f")));
        QVERIFY(QFile::exists(d.filePath("dst/src/.hidden")));
        QVERIFY(QFileInfo(d.filePath("dst/src/link")).isSymLink());
        // A relative link stays as written: it points into the copy, not back at the original.
        QCOMPARE(QFileInfo(d.filePath("dst/src/link")).readSymLink(), QString("sub/f"));
        QCOMPARE(QFileInfo(d.filePath("dst/src/link")).canonicalFilePath(), QFileInfo(d.filePath("dst/src/sub/f")).canonicalFilePath());
        // No hook: both are kept.
        QCOMPARE(transfer::run({d.filePath("src")}, d.filePath("dst"), true).error, QString());
        QVERIFY(!QFile::exists(d.filePath("src")));
        QVERIFY(QFile::exists(d.filePath("dst/src (copy)/sub/f")));
        QCOMPARE(names(d.filePath("dst")), QStringList({"src", "src (copy)"}));
    }

    void refusals()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("a/b");
        QVERIFY(transfer::run({d.filePath("a")}, d.filePath("a/b"), false).error.contains("“a”"));
        QVERIFY(transfer::run({d.filePath("a")}, d.filePath("a"), true).error.contains("“a”"));
        QVERIFY(!transfer::run({d.filePath("gone")}, d.path(), false).error.isEmpty());
        QVERIFY(!transfer::run({d.filePath("a")}, d.filePath("nowhere"), false).error.isEmpty());
        // Moving to where it already is does nothing and is no error.
        const auto r = transfer::run({d.filePath("a")}, d.path(), true);
        QCOMPARE(r.error, QString());
        QVERIFY(r.steps.isEmpty());
        QVERIFY(QFileInfo(d.filePath("a/b")).isDir());
    }

    void aClashAsksAndSkipLeavesBothAlone()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a.txt"), "new");
        touch(d.filePath("to/a.txt"), "old");
        int asked = 0;
        const auto r = transfer::run({d.filePath("a.txt")}, d.filePath("to"), true, answering(Action::Skip, false, &asked));
        QCOMPARE(asked, 1);
        QCOMPARE(r.skipped, 1);
        QCOMPARE(r.error, QString());
        QCOMPARE(slurp(d.filePath("a.txt")), QByteArray("new"));
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("old"));
    }

    void replaceSendsTheOldOneToTheTrashAndUndoBringsItBack()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a.txt"), "new");
        touch(d.filePath("to/a.txt"), "old");
        const auto r = transfer::run({d.filePath("a.txt")}, d.filePath("to"), true, answering(Action::Replace));
        QCOMPARE(r.error, QString());
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("new"));
        QVERIFY(!QFile::exists(d.filePath("a.txt")));
        QCOMPARE(r.steps.size(), 2);
        QCOMPARE(r.steps.first().kind, Step::Trashed);
        QCOMPARE(slurp(r.steps.first().to), QByteArray("old"));

        QCOMPARE(journal::undo(r.steps), QString());
        QCOMPARE(slurp(d.filePath("a.txt")), QByteArray("new"));
        QCOMPARE(slurp(d.filePath("to/a.txt")), QByteArray("old"));
        QVERIFY(!QFile::exists(r.steps.first().to));
    }

    void oneAnswerCanStandForTheRest()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        for (const char *n : {"a", "b", "c"}) {
            touch(d.filePath(n), "new");
            touch(d.filePath(QString("to/") + n), "old");
        }
        int asked = 0;
        const auto r = transfer::run({d.filePath("a"), d.filePath("b"), d.filePath("c")}, d.filePath("to"), false,
                                     answering(Action::KeepBoth, true, &asked));
        QCOMPARE(asked, 1);
        QCOMPARE(r.error, QString());
        QCOMPARE(names(d.filePath("to")), QStringList({"a", "a (copy)", "b", "b (copy)", "c", "c (copy)"}));
    }

    void replacingAFolderWithSomethingInsideItIsRefused()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("x/x");
        touch(d.filePath("x/x/keep"), "safe");
        const auto r = transfer::run({d.filePath("x/x")}, d.path(), true, answering(Action::Replace));
        QVERIFY(!r.error.isEmpty());
        QCOMPARE(slurp(d.filePath("x/x/keep")), QByteArray("safe"));
    }

    void cancelLeavesNoPartFileAndKeepsWhatWasDone()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("small"), "tiny");
        touch(d.filePath("big"), QByteArray(5 * 1024 * 1024, 'b'));
        transfer::Hooks h;
        bool stop = false;
        h.cancelled = [&stop] { return stop; };
        h.progress = [&stop](qint64 done, qint64, const QString &name) {
            if (name == "big" && done > 2 * 1024 * 1024)
                stop = true; // part-way through the big file
        };
        const auto r = transfer::run({d.filePath("small"), d.filePath("big")}, d.filePath("to"), false, h);
        QVERIFY(r.cancelled);
        QCOMPARE(names(d.filePath("to")), QStringList({"small"}));
        QCOMPARE(r.steps.size(), 1);
        QVERIFY(QFile::exists(d.filePath("big")));
        // A cancelled move keeps the original whole.
        stop = false;
        QDir(d.path()).mkdir("to2");
        QVERIFY(!transfer::copyItem(d.filePath("big"), d.filePath("to/small"), h, nullptr, 0)); // taken name
        QCOMPARE(slurp(d.filePath("to/small")), QByteArray("tiny"));
    }

    void aFailedCopyLeavesNothingBehind()
    {
        if (!QFile::exists("/dev/full"))
            QSKIP("no /dev/full here");
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        // An unreadable source fails mid-way the same way a full disk does: the part is removed.
        touch(d.filePath("secret"), "x");
        QFile::setPermissions(d.filePath("secret"), {});
        if (QFile(d.filePath("secret")).open(QIODevice::ReadOnly))
            QSKIP("running as root: every file is readable");
        const auto r = transfer::run({d.filePath("secret")}, d.filePath("to"), false);
        QVERIFY(r.error.contains("“secret”"));
        QVERIFY(names(d.filePath("to")).isEmpty());
    }

    void undoTakesACopyAwayButKeepsAChangedOne()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a"), "one");
        touch(d.filePath("b"), "two");
        const auto r = transfer::run({d.filePath("a"), d.filePath("b")}, d.filePath("to"), false);
        QCOMPARE(r.steps.size(), 2);
        // The copy of b is edited before the undo.
        touch(d.filePath("to/b"), "two, and more work");
        QCOMPARE(journal::undo(r.steps), QString());
        QVERIFY(names(d.filePath("to")).isEmpty());
        // Not deleted: it is in the trash.
        const QDir trash(m_home.filePath("share/Trash/files"));
        QVERIFY(trash.exists("b"));
        QCOMPARE(slurp(trash.filePath("b")), QByteArray("two, and more work"));
        QVERIFY(!trash.exists("a"));
    }

    void undoOfAMoveWontOverwrite()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("a"), "moved");
        const auto r = transfer::run({d.filePath("a")}, d.filePath("to"), true);
        QCOMPARE(r.steps.size(), 1);
        touch(d.filePath("a"), "someone else's");
        QVERIFY(journal::undo(r.steps).contains("“a”"));
        QCOMPARE(slurp(d.filePath("a")), QByteArray("someone else's"));
        QCOMPARE(slurp(d.filePath("to/a")), QByteArray("moved"));
    }

    void trashAndRestore()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("folder/in");
        touch(d.filePath("folder/in/f"), "deep");
        QList<Step> steps;
        QVERIFY(journal::trash(d.filePath("folder"), &steps));
        QVERIFY(!QFile::exists(d.filePath("folder")));
        const QString info = QFileInfo(steps.first().to).absolutePath() + "/../info/"
            + QFileInfo(steps.first().to).fileName() + ".trashinfo";
        QVERIFY(QFile::exists(info));
        QCOMPARE(journal::undo(steps), QString());
        QCOMPARE(slurp(d.filePath("folder/in/f")), QByteArray("deep"));
        QVERIFY(!QFile::exists(info));
    }
};

QTEST_GUILESS_MAIN(TstTransfer)
#include "tst_transfer.moc"
