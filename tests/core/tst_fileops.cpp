// Copy, move, rename, new file, trash names and bookmarks.
#include "fileops.h"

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
} // namespace

class TstFileOps : public QObject {
    Q_OBJECT
private slots:
    void freeNames()
    {
        QTemporaryDir d;
        QCOMPARE(FileOps::freeName(d.path(), "a.txt"), QString("a.txt"));
        touch(d.filePath("a.tar.gz"));
        QCOMPARE(FileOps::freeName(d.path(), "a.tar.gz"), QString("a (copy).tar.gz"));
        touch(d.filePath("a (copy).tar.gz"));
        QCOMPARE(FileOps::freeName(d.path(), "a.tar.gz"), QString("a (copy 2).tar.gz"));
        touch(d.filePath(".bashrc"));
        QCOMPARE(FileOps::freeName(d.path(), ".bashrc"), QString(".bashrc (copy)"));
        QDir(d.path()).mkdir("v1.2");
        QCOMPARE(FileOps::freeName(d.path(), "v1.2"), QString("v1.2 (copy)"));
    }

    void copyIntoSameFolderKeepsBoth()
    {
        QTemporaryDir d;
        touch(d.filePath("a.txt"), "hello");
        QCOMPARE(FileOps::run({d.filePath("a.txt")}, d.path(), false), QString());
        QFile c(d.filePath("a (copy).txt"));
        QVERIFY(c.open(QIODevice::ReadOnly));
        QCOMPARE(c.readAll(), QByteArray("hello"));
        QVERIFY(QFile::exists(d.filePath("a.txt")));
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
        QCOMPARE(FileOps::run({d.filePath("src")}, d.filePath("dst"), false), QString());
        QVERIFY(QFile::exists(d.filePath("dst/src/sub/f")));
        QVERIFY(QFile::exists(d.filePath("dst/src/.hidden")));
        QVERIFY(QFileInfo(d.filePath("dst/src/link")).isSymLink());
        QCOMPARE(FileOps::run({d.filePath("src")}, d.filePath("dst"), true), QString());
        QVERIFY(!QFile::exists(d.filePath("src")));
        QVERIFY(QFile::exists(d.filePath("dst/src (copy)/sub/f")));
    }

    void refusals()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("a/b");
        QVERIFY(FileOps::run({d.filePath("a")}, d.filePath("a/b"), false).contains("“a”"));
        QVERIFY(FileOps::run({d.filePath("a")}, d.filePath("a"), true).contains("“a”"));
        QVERIFY(!FileOps::run({d.filePath("gone")}, d.path(), false).isEmpty());
        QVERIFY(!FileOps::run({d.filePath("a")}, d.filePath("nowhere"), false).isEmpty());
        // Moving to where it already is does nothing and is no error.
        QCOMPARE(FileOps::run({d.filePath("a")}, d.path(), true), QString());
        QVERIFY(QFileInfo(d.filePath("a/b")).isDir());
    }

    void renameAndNewFile()
    {
        QTemporaryDir d;
        FileOps ops;
        QCOMPARE(ops.newFile(d.path(), "n.txt"), QString());
        QVERIFY(!ops.newFile(d.path(), "n.txt").isEmpty());
        QVERIFY(!ops.newFile(d.path(), "a/b").isEmpty());
        QCOMPARE(ops.rename(d.filePath("n.txt"), "m.txt"), QString());
        QVERIFY(QFile::exists(d.filePath("m.txt")));
        QCOMPARE(ops.rename(d.filePath("m.txt"), "m.txt"), QString());
        touch(d.filePath("o.txt"));
        QVERIFY(ops.rename(d.filePath("m.txt"), "o.txt").contains("already"));
        QVERIFY(!ops.rename(d.filePath("m.txt"), "..").isEmpty());
    }

    void transferRunsInBackground()
    {
        QTemporaryDir d;
        QDir(d.path()).mkdir("to");
        touch(d.filePath("f"));
        FileOps ops;
        QSignalSpy done(&ops, &FileOps::finished);
        QVERIFY(ops.transfer({d.filePath("f")}, d.filePath("to"), true));
        QVERIFY(ops.busy());
        QVERIFY(!ops.transfer({d.filePath("f")}, d.filePath("to"), true));
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().at(0).toString(), QString());
        QVERIFY(!ops.busy());
        QVERIFY(QFile::exists(d.filePath("to/f")));
    }

    void bookmarks()
    {
        QTemporaryDir cfg;
        qputenv("XDG_CONFIG_HOME", cfg.path().toUtf8());
        FileOps ops;
        QVERIFY(!ops.isBookmarked("/tmp/My Stuff"));
        QCOMPARE(ops.bookmark("/tmp/My Stuff"), QString());
        QCOMPARE(ops.bookmark("/tmp/My Stuff"), QString());
        QVERIFY(ops.isBookmarked("/tmp/My Stuff"));
        QFile f(cfg.filePath("gtk-3.0/bookmarks"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("file:///tmp/My%20Stuff\n"));
    }
};

QTEST_GUILESS_MAIN(TstFileOps)
#include "tst_fileops.moc"
