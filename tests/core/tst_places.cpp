// Places, typed paths and New folder.
#include "places.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include <sys/stat.h>

using namespace uqportal;

class TstPlaces : public QObject {
    Q_OBJECT
private slots:
    void bookmarks()
    {
        const QVariantList b = Fs::parseBookmarks("file:///home/u/Code Code\nfile:///home/u/My%20Stuff\nsftp://host/x\n");
        QCOMPARE(b.size(), 2);
        QCOMPARE(b[0].toMap().value("name").toString(), QString("Code"));
        QCOMPARE(b[1].toMap().value("path").toString(), QString("/home/u/My Stuff"));
        QCOMPARE(b[1].toMap().value("name").toString(), QString("My Stuff"));
    }

    void placesStartAtHome()
    {
        Fs fs;
        const QVariantList p = fs.places();
        QCOMPARE(p.first().toMap().value("path").toString(), QDir::homePath());
        QCOMPARE(p.at(1).toMap().value("path").toString(), QString("recent:"));
        bool computer = false;
        for (const QVariant &v : p)
            computer |= v.toMap().value("path").toString() == "/";
        QVERIFY(computer);
    }

    void resolve()
    {
        Fs fs;
        QCOMPARE(fs.resolve("~", "/x"), QDir::homePath());
        QCOMPARE(fs.resolve("recent:", "/x"), QString("recent:"));
        QCOMPARE(fs.resolve("a", "recent:"), QDir::homePath() + "/a");
        QCOMPARE(fs.resolve("~/a/../b", "/x"), QDir::homePath() + "/b");
        QCOMPARE(fs.resolve("c", "/x"), QString("/x/c"));
        QCOMPARE(fs.resolve("/usr/", "/x"), QString("/usr/"));
        QCOMPARE(fs.resolve("", "/x"), QString());
    }

    void archiveAddresses()
    {
        QTemporaryDir d;
        Fs fs;
        const QString zip = d.path() + "/a.zip";
        QFile f(zip);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        QCOMPARE(fs.resolve("archive:" + zip + "//docs/", "/x"), "archive:" + zip + "//docs");
        QCOMPARE(fs.resolve("b.txt", "archive:" + zip + "//docs"), d.path() + "/b.txt");
        QVERIFY(fs.isDir("archive:" + zip + "//docs"));
        QVERIFY(!fs.isDir("archive:" + d.path() + "/gone.zip"));
        QCOMPARE(fs.parentOf("archive:" + zip + "//docs/sub"), "archive:" + zip + "//docs");
        QCOMPARE(fs.parentOf("archive:" + zip), d.path());
    }

    void completeAndMake()
    {
        QTemporaryDir d;
        Fs fs;
        QCOMPARE(fs.makeFolder(d.path(), "Photos"), QString());
        QCOMPARE(fs.makeFolder(d.path(), "Pictures"), QString());
        QVERIFY(!fs.makeFolder(d.path(), "Photos").isEmpty());
        QVERIFY(!fs.makeFolder(d.path(), "a/b").isEmpty());
        QVERIFY(!fs.makeFolder(d.path(), "..").isEmpty());
        QDir(d.path()).mkdir(".secret");
        QCOMPARE(fs.complete("P", d.path(), true), QStringList({d.path() + "/Photos/", d.path() + "/Pictures/"}));
        QCOMPARE(fs.complete("Ph", d.path(), true), QStringList({d.path() + "/Photos/"}));
        QCOMPARE(fs.complete(".s", d.path(), true), QStringList({d.path() + "/.secret/"}));
        QVERIFY(fs.isWritableDir(d.path()));
        QCOMPARE(fs.parentOf(d.path() + "/Photos"), d.path());
        QCOMPARE(fs.parentOf("/"), QString("/"));
        QCOMPARE(fs.parentOf("/usr"), QString("/"));
    }
    void textPreviewTakesAsMuchAsAsked()
    {
        QTemporaryDir tmp;
        const QString p = tmp.filePath(QStringLiteral("long.txt"));
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        for (int i = 0; i < 300; ++i)
            f.write("a line of text\n");
        f.close();
        Fs fs;
        QCOMPARE(fs.textPreview(p).count(QLatin1Char('\n')), 39); // the default: 40 lines
        QCOMPARE(fs.textPreview(p, 65536, 2000).count(QLatin1Char('\n')), 300); // quick look: all of it
        QCOMPARE(fs.textPreview(p, 65536, 100).count(QLatin1Char('\n')), 99);
    }
    void namesWithHiddenCharactersAreRefused()
    {
        QVERIFY(nameProblem("report 2026.txt").isEmpty());
        QVERIFY(nameProblem("ünïcødé 名前 ✓.txt").isEmpty());
        QVERIFY(!nameProblem("a\nb").isEmpty());
        QVERIFY(!nameProblem("a\tb").isEmpty());
        QVERIFY(!nameProblem(QString("a") + QChar(0x7f)).isEmpty());
        QVERIFY(!nameProblem(QString("invoice") + QChar(0x202E) + "fdp.exe").isEmpty()); // reads "invoiceexe.pdf"
        QVERIFY(!nameProblem(QString("x") + QChar(0x2067) + "y").isEmpty());
        QVERIFY(!nameProblem("a/b").isEmpty());
        QVERIFY(!nameProblem("..").isEmpty());
    }
    void hoverFactsCountAFolderAndMeasureAPicture()
    {
        QTemporaryDir tmp;
        QDir(tmp.path()).mkdir(QStringLiteral("box"));
        for (const char *n : {"a", ".hidden", "b"})
            QVERIFY(QFile(tmp.filePath(QStringLiteral("box/") + QLatin1String(n))).open(QIODevice::WriteOnly));
        Fs fs;
        const QVariantMap box = fs.hoverFacts(tmp.filePath(QStringLiteral("box")), true);
        QCOMPARE(box.value("items").toInt(), 3);
        QCOMPARE(box.value("more").toBool(), false);
        QImage img(64, 48, QImage::Format_RGB32);
        img.fill(Qt::red);
        const QString pic = tmp.filePath(QStringLiteral("pic.png"));
        QVERIFY(img.save(pic));
        const QVariantMap facts = fs.hoverFacts(pic, false);
        QCOMPARE(facts.value("width").toInt(), 64);
        QCOMPARE(facts.value("height").toInt(), 48);
        // Not a picture, and a pipe: nothing (and nothing opened).
        QVERIFY(fs.hoverFacts(tmp.filePath(QStringLiteral("box/a")), false).isEmpty());
        const QString pipe = tmp.filePath(QStringLiteral("p.png"));
        QCOMPARE(::mkfifo(QFile::encodeName(pipe).constData(), 0600), 0);
        QVERIFY(fs.hoverFacts(pipe, false).isEmpty());
    }
    void textPreviewNeverOpensAPipe()
    {
        // Opening a named pipe waits for a writer: the preview must not even try (it would hold
        // the window, and in the picker every app's dialog).
        QTemporaryDir tmp;
        const QString pipe = tmp.filePath(QStringLiteral("notes.txt"));
        QCOMPARE(::mkfifo(QFile::encodeName(pipe).constData(), 0600), 0);
        Fs fs;
        QCOMPARE(fs.textPreview(pipe), QString());
        QCOMPARE(fs.textPreview(QStringLiteral("/dev/zero")), QString());
    }
};

QTEST_GUILESS_MAIN(TstPlaces)
#include "tst_places.moc"
