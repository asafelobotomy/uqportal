// Each folder's own view (views.h): off, the config's values; on, a folder keeps its choices.
#include "config.h"
#include "views.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstViews : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
private slots:
    void initTestCase() { qputenv("UQPORTAL_CONFIG", (tmp.path() + "/config").toUtf8()); }

    void offMeansTheConfig()
    {
        Views v(tmp.path() + "/views");
        QCOMPARE(v.get("/home/u/Pictures", "view"), QString("grid")); // Dolphin's default
        QVERIFY(v.set("/home/u/Pictures", "view", "list")); // per-folder off: the config
        QCOMPARE(v.get("/home/u/Music", "view"), QString("list"));
        QVERIFY(!v.custom("/home/u/Pictures"));
        QVERIFY(v.set("/x", "view", "list"));
    }
    void onKeepsEachFolder()
    {
        QString error;
        QVERIFY(config::set("per_folder_view", "true", &error));
        Views v(tmp.path() + "/views");
        QSignalSpy changed(&v, &Views::changed);
        QVERIFY(v.set("/home/u/Pictures", "view", "grid"));
        QVERIFY(v.set("/home/u/Pictures", "zoom_grid", "3"));
        QCOMPARE(changed.count(), 2);
        QCOMPARE(v.get("/home/u/Pictures", "view"), QString("grid"));
        QCOMPARE(v.get("/home/u/Music", "view"), QString("list"));
        QVERIFY(v.custom("/home/u/Pictures"));
        QVERIFY(!v.set("/home/u/Pictures", "zoom_grid", "9")); // not a value the config takes
        // A setting that isn't a view setting, and a place that isn't a folder, go to the config.
        QVERIFY(v.set("recent:", "sort", "size"));
        QCOMPARE(config::load().value("sort").toString(), QString("size"));
        // Kept for the next window.
        Views again(tmp.path() + "/views");
        QCOMPARE(again.get("/home/u/Pictures", "zoom_grid"), QString("3"));
        again.forget("/home/u/Pictures");
        QCOMPARE(again.get("/home/u/Pictures", "view"), QString("list"));
        QVERIFY(config::set("per_folder_view", "false", &error));
    }
};

QTEST_GUILESS_MAIN(TstViews)
#include "tst_views.moc"
