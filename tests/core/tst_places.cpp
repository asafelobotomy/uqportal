// Places, typed paths and New folder.
#include "places.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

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
};

QTEST_GUILESS_MAIN(TstPlaces)
#include "tst_places.moc"
