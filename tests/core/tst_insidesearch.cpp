// Searching inside files: the line found, what is skipped, and the walk below a folder.
#include "insidesearch.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstInsideSearch : public QObject {
    Q_OBJECT
    static void write(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }

private slots:
    void line()
    {
        QCOMPARE(inside::matchLine("one\n  Two words here \nthree", "WORDS"), QString("Two words here"));
        QCOMPARE(inside::matchLine("only line", "only"), QString("only line"));
        QCOMPARE(inside::matchLine("nothing", "words"), QString());
        QCOMPARE(inside::matchLine("any", ""), QString());
        // Not text: a zero byte near the start.
        QCOMPARE(inside::matchLine(QByteArray("PK\0words", 8), "words"), QString());
        // Accents and other scripts are found any case.
        QCOMPARE(inside::matchLine("Le CAFÉ est fermé", "café"), QString("Le CAFÉ est fermé"));
        // A long line keeps the part around the find.
        const QString cut = inside::matchLine(QByteArray(300, 'a') + " needle " + QByteArray(300, 'b'), "needle");
        QVERIFY(cut.startsWith("…") && cut.endsWith("…"));
        QVERIFY(cut.contains("needle"));
        QVERIFY(cut.size() <= 122);
    }

    void skips()
    {
        QVERIFY(inside::skipFolder("node_modules"));
        QVERIFY(inside::skipFolder(".git"));
        QVERIFY(!inside::skipFolder("Documents"));
    }

    void walks()
    {
        QTemporaryDir root;
        QDir(root.path()).mkpath("deep/er");
        QDir(root.path()).mkpath("node_modules");
        QDir(root.path()).mkpath(".hidden");
        write(root.path() + "/top.txt", "the invoice is here\n");
        write(root.path() + "/deep/er/low.md", "# Invoice 12\n");
        write(root.path() + "/node_modules/pkg.js", "invoice\n");
        write(root.path() + "/.hidden/secret.txt", "invoice\n");
        write(root.path() + "/picture.bin", QByteArray("\0\0invoice", 9));
        write(root.path() + "/big.txt", QByteArray(int(inside::kMaxFile) + 1, 'x') + "invoice");
        write(root.path() + "/none.txt", "nothing to see\n");

        auto run = [&](bool hidden, int depth) {
            QStringList found;
            auto f = inside::search(root.path(), "invoice", hidden, depth);
            f.waitForFinished();
            for (const FolderBatch &b : f.results())
                for (const FileItem &it : b.items)
                    found << (it.where.isEmpty() ? it.name : it.where + "/" + it.name) + "=" + it.line;
            found.sort();
            return found;
        };
        QCOMPARE(run(false, 8), QStringList({"deep/er/low.md=# Invoice 12", "top.txt=the invoice is here"}));
        QCOMPARE(run(true, 8), QStringList({".hidden/secret.txt=invoice", "deep/er/low.md=# Invoice 12", "top.txt=the invoice is here"}));
        QCOMPARE(run(false, 1), QStringList({"top.txt=the invoice is here"})); // this folder only
    }

    void stopsAtTheLimit()
    {
        QTemporaryDir root;
        for (int i = 0; i < 20; ++i)
            write(root.path() + QString("/f%1.txt").arg(i), "match\n");
        auto f = inside::search(root.path(), "match", false, 8, 5);
        f.waitForFinished();
        int n = 0;
        for (const FolderBatch &b : f.results())
            n += int(b.items.size());
        QCOMPARE(n, 5);
    }
};

QTEST_GUILESS_MAIN(TstInsideSearch)
#include "tst_insidesearch.moc"
