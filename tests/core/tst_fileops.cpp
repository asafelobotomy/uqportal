// Rename, new file and bookmarks.
#include "fileops.h"

#include <QDir>
#include <QFile>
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
