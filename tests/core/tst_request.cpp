// The portal's options vardict → Request, and Request → results vardict.
#include "request.h"

#include <QTest>

using namespace uqportal;

class TstRequest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { registerDBusTypes(); }

    void openDefaults()
    {
        const Request r = parseRequest(Request::Open, "org.app", "", "Pick", {});
        QCOMPARE(r.kind, Request::Open);
        QVERIFY(r.modal);
        QVERIFY(!r.multiple);
        QCOMPARE(r.currentFilter, -1);
    }

    void filtersAndMime()
    {
        DBusFilters fs{{"Pictures", {{1, "image/png"}, {0, "*.jpg"}}}, {"Text", {{0, "*.txt"}}}};
        const QVariantMap o{{"filters", QVariant::fromValue(fs)}, {"multiple", true}};
        const Request r = parseRequest(Request::Open, "", "", "", o);
        QCOMPARE(r.filters.size(), 2);
        QVERIFY(r.filters[0].globs.contains("*.png"));
        QVERIFY(r.filters[0].globs.contains("*.jpg"));
        QCOMPARE(r.currentFilter, 0);
        QVERIFY(r.multiple);
    }

    void currentFilterNotInListBecomesOnly()
    {
        DBusFilter cur{"Text", {{0, "*.txt"}}};
        const Request r = parseRequest(Request::Open, "", "", "", {{"current_filter", QVariant::fromValue(cur)}});
        QCOMPARE(r.filters.size(), 1);
        QCOMPARE(r.currentFilter, 0);
    }

    void currentFilterInList()
    {
        DBusFilters fs{{"A", {{0, "*.a"}}}, {"B", {{0, "*.b"}}}};
        DBusFilter cur{"B", {{0, "*.b"}}};
        const Request r = parseRequest(Request::Open, "", "", "",
                                       {{"filters", QVariant::fromValue(fs)}, {"current_filter", QVariant::fromValue(cur)}});
        QCOMPARE(r.filters.size(), 2);
        QCOMPARE(r.currentFilter, 1);
    }

    void saveReadsByteStrings()
    {
        const QVariantMap o{{"current_name", "a.txt"}, {"current_folder", QByteArray("/tmp\0", 5)}};
        const Request r = parseRequest(Request::Save, "", "", "", o);
        QCOMPARE(r.currentFolder, QString("/tmp"));
        QCOMPARE(r.currentName, QString("a.txt"));
        QVERIFY(!r.multiple); // multiple is Open only
    }

    void saveFromCurrentFile()
    {
        const Request r = parseRequest(Request::Save, "", "", "", {{"current_file", QByteArray("/tmp/x/notes.md")}});
        QCOMPARE(r.currentFolder, QString("/tmp/x"));
        QCOMPARE(r.currentName, QString("notes.md"));
    }

    void saveManyNamesStayInFolder()
    {
        QCOMPARE(saveManyPaths("/tmp/out", {"a.png", "../../etc/passwd", ""}),
                 QStringList({"/tmp/out/a.png", "/tmp/out/passwd"}));
    }

    void resultsCarryUrisAndFilter()
    {
        DBusFilters fs{{"Text", {{0, "*.txt"}}}};
        const Request r = parseRequest(Request::Open, "", "", "", {{"filters", QVariant::fromValue(fs)}});
        const QVariantMap m = results(r, {"/tmp/a b#.txt"}, {{"enc", "utf8"}}, 0);
        QCOMPARE(m.value("uris").toStringList(), QStringList({"file:///tmp/a%20b%23.txt"}));
        QVERIFY(m.contains("current_filter"));
        QVERIFY(m.contains("choices"));
        QCOMPARE(m.value("writable").toBool(), true);
        QVERIFY(!results(r, {}, {}, -1).contains("current_filter"));
    }

    void mimeWildcard()
    {
        const QStringList g = globsForMime("image/*");
        QVERIFY(g.contains("*.png"));
        QVERIFY(g.contains("*.jpg"));
        QVERIFY(globsForMime("no/such").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstRequest)
#include "tst_request.moc"
