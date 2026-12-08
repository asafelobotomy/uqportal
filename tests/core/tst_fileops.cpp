// Rename, new file and bookmarks.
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
    void templates()
    {
        QTemporaryDir d;
        QVERIFY(QDir(d.path()).mkpath("Templates/Sub"));
        touch(d.filePath("Templates/letter.odt"), "Dear");
        touch(d.filePath("Templates/Budget.ods"));
        const QVariantList list = FileOps::templatesIn(d.filePath("Templates"));
        QCOMPARE(list.size(), 2); // folders are left out
        QCOMPARE(list[0].toMap()["name"].toString(), QString("Budget.ods"));
        QCOMPARE(list[1].toMap()["path"].toString(), d.filePath("Templates/letter.odt"));
        QVERIFY(FileOps::templatesIn(d.filePath("none")).isEmpty());
        QVERIFY(FileOps::templatesIn(QDir::homePath()).isEmpty());

        FileOps ops;
        QCOMPARE(ops.newFile(d.path(), "to Ann.odt", d.filePath("Templates/letter.odt")), QString());
        QFile made(d.filePath("to Ann.odt"));
        QVERIFY(made.open(QIODevice::ReadOnly));
        QCOMPARE(made.readAll(), QByteArray("Dear"));
        QVERIFY(ops.newFile(d.path(), "to Ann.odt", d.filePath("Templates/letter.odt")).contains("already"));
        QVERIFY(ops.newFile(d.path(), "x.odt", d.filePath("Templates/gone.odt")).contains("gone"));
        QVERIFY(!QFile::exists(d.filePath("x.odt")));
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
        f.close();
        QCOMPARE(ops.bookmark("/tmp/b"), QString());
        QCOMPARE(ops.bookmark("/tmp/c"), QString());
        QCOMPARE(ops.renameBookmark("/tmp/b", "  Bee  "), QString());
        QCOMPARE(ops.moveBookmark("/tmp/c", -5), QString()); // clamps to the top
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("file:///tmp/c\nfile:///tmp/My%20Stuff\nfile:///tmp/b Bee\n"));
        f.close();
        QVERIFY(!ops.renameBookmark("/tmp/b", "a\x07" "b").isEmpty());
        QCOMPARE(ops.renameBookmark("/tmp/b", ""), QString());
        QCOMPARE(ops.unbookmark("/tmp/My Stuff"), QString());
        QVERIFY(!ops.unbookmark("/tmp/nope").isEmpty());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("file:///tmp/c\nfile:///tmp/b\n"));
    }
    void bookmarksRenamedAndRemoved()
    {
        QTemporaryDir cfg;
        qputenv("XDG_CONFIG_HOME", cfg.path().toUtf8());
        QDir().mkpath(cfg.filePath("gtk-3.0"));
        const QString file = cfg.filePath("gtk-3.0/bookmarks");
        const auto write = [&](const QByteArray &text) {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(text);
        };
        const auto read = [&] {
            QFile f(file);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        write("file:///home/u/Code Code\nsftp://host/x Server\nfile:///tmp/My%20Stuff\n");
        FileOps ops;
        QSignalSpy changed(&ops, &FileOps::bookmarksChanged);
        QCOMPARE(ops.renameBookmark("/tmp/My Stuff", "  Stuff\nof mine "), QString());
        QCOMPARE(read(), QByteArray("file:///home/u/Code Code\nsftp://host/x Server\nfile:///tmp/My%20Stuff Stuff of mine\n"));
        QCOMPARE(ops.renameBookmark("/home/u/Code/", ""), QString());
        QCOMPARE(read(), QByteArray("file:///home/u/Code\nsftp://host/x Server\nfile:///tmp/My%20Stuff Stuff of mine\n"));
        QCOMPARE(ops.unbookmark("/tmp/My Stuff"), QString());
        QCOMPARE(read(), QByteArray("file:///home/u/Code\nsftp://host/x Server\n"));
        QCOMPARE(changed.count(), 3);
        QVERIFY(!ops.unbookmark("/tmp/My Stuff").isEmpty());
        QVERIFY(!ops.renameBookmark("/nowhere", "x").isEmpty());
        QCOMPARE(changed.count(), 3);
        QCOMPARE(read(), QByteArray("file:///home/u/Code\nsftp://host/x Server\n"));
    }
};

QTEST_GUILESS_MAIN(TstFileOps)
#include "tst_fileops.moc"
