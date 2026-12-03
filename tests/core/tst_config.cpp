// Settings: defaults, bad values, set/reset, and the folder each app used last.
#include "config.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstConfig : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
private slots:
    void initTestCase()
    {
        qputenv("UQPORTAL_CONFIG", (tmp.path() + "/config").toUtf8());
        qputenv("UQPORTAL_STATE", (tmp.path() + "/state/last-folders").toUtf8());
    }

    void defaultsAndBadValues()
    {
        const QVariantMap m = config::parse("show_hidden = yes\nsort = size\n# x\nnope = 1\n");
        QCOMPARE(m.value("show_hidden").toString(), QString("false"));
        QCOMPARE(m.value("sort").toString(), QString("size"));
        QCOMPARE(m.size(), config::keys().size());
    }

    void setAndReset()
    {
        QString err;
        QVERIFY(config::set("show_hidden", "true", &err));
        QCOMPARE(config::load().value("show_hidden").toString(), QString("true"));
        QVERIFY(!config::set("show_hidden", "maybe", &err));
        QVERIFY(err.contains("true or false"));
        QVERIFY(!config::set("colour", "red", &err));
        QVERIFY(config::set("show_hidden", "", &err));
        QCOMPARE(config::load().value("show_hidden").toString(), QString("false"));
    }

    void withValueReplacesOnce()
    {
        QString err;
        QCOMPARE(config::withValue("sort = name\nsort = size\n", "sort", "modified", &err), QString("sort = modified\n"));
    }

    void startFolder()
    {
        const QVariantMap cfg = config::parse("");
        QCOMPARE(config::startFolder("app", tmp.path(), cfg), tmp.path());
        QCOMPARE(config::startFolder("app", "", cfg), QDir::homePath());
        config::rememberFolder("app", tmp.path());
        config::rememberFolder("other", "/");
        QCOMPARE(config::startFolder("app", "", cfg), tmp.path());
        QCOMPARE(config::startFolder("app", "", config::parse("start_in = home")), QDir::homePath());
        QCOMPARE(config::startFolder("app", "/no/such/dir", cfg), tmp.path());
        config::rememberFolder("app", "/");
        QCOMPARE(config::startFolder("app", "", cfg), QString("/"));
    }

    void windowSizeRemembered()
    {
        QTemporaryDir st;
        qputenv("UQPORTAL_STATE", (st.path() + "/last-folders").toUtf8());
        QCOMPARE(config::windowSize(), QSize(980, 620));
        config::rememberWindowSize(QSize(1200, 800));
        QCOMPARE(config::windowSize(), QSize(1200, 800));
        config::rememberWindowSize(QSize(100, 50000));
        QCOMPARE(config::windowSize(), QSize(640, 3000));
        qunsetenv("UQPORTAL_STATE");
    }
};

QTEST_GUILESS_MAIN(TstConfig)
#include "tst_config.moc"
