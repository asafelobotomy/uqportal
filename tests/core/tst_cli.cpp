// The CLI against a temporary XDG_CONFIG_HOME: enable, status, disable, config.
#include "cli.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstCli : public QObject {
    Q_OBJECT
    QTemporaryDir d;

    int run(const QStringList &args, QString *out = nullptr)
    {
        QString o, e;
        QTextStream so(&o), se(&e);
        const int code = runCli(args, so, se);
        so.flush();
        if (out)
            *out = o + e;
        return code;
    }
    bool enabled()
    {
        QString o;
        run({"status"}, &o);
        return QJsonDocument::fromJson(o.toUtf8()).object().value("enabled").toBool();
    }
private slots:
    void initTestCase()
    {
        qputenv("XDG_CONFIG_HOME", d.path().toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "Hyprland");
        qputenv("UQPORTAL_NO_RESTART", "1");
        qputenv("UQPORTAL_CONFIG", (d.path() + "/uqportal/config").toUtf8());
    }

    void enableDisable()
    {
        QVERIFY(!enabled());
        QCOMPARE(run({"enable"}), 0);
        QVERIFY(QFile::exists(d.path() + "/xdg-desktop-portal/hyprland-portals.conf"));
        QVERIFY(enabled());
        QCOMPARE(run({"disable"}), 0);
        QVERIFY(!enabled());
    }

    void statusListsInterfacesAnOlderEnableLeftOut()
    {
        // What `uqportal enable` wrote before Access was added.
        const QString file = d.path() + "/xdg-desktop-portal/hyprland-portals.conf";
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[preferred]\norg.freedesktop.impl.portal.FileChooser=uq\n"
                "org.freedesktop.impl.portal.AppChooser=uq\ndefault=hyprland;gtk\n");
        f.close();
        QString o;
        run({"status"}, &o);
        QJsonObject s = QJsonDocument::fromJson(o.toUtf8()).object();
        QVERIFY(s.value("enabled").toBool());
        QVERIFY(s.value("notRouted").toArray().contains("Access"));
        QCOMPARE(run({"enable"}), 0);
        run({"status"}, &o);
        s = QJsonDocument::fromJson(o.toUtf8()).object();
        QVERIFY(s.value("enabled").toBool());
        QCOMPARE(s.value("notRouted").toArray().size(), 0);
        QCOMPARE(run({"disable"}), 0);
        QVERIFY(!QFile::exists(file) || !enabled());
    }

    void usage()
    {
        QVERIFY(isCliCommand({"status"}));
        QVERIFY(!isCliCommand({"service"}));
        QCOMPARE(run({"status", "x"}), 2);
        QCOMPARE(run({"config", "set", "x"}), 2);
    }

    void config()
    {
        QString o;
        QCOMPARE(run({"config", "set", "sort", "size"}), 0);
        QCOMPARE(run({"config"}, &o), 0);
        QCOMPARE(QJsonDocument::fromJson(o.toUtf8()).object().value("sort").toString(), QString("size"));
        QCOMPARE(QJsonDocument::fromJson(o.toUtf8()).object().value("defaults").toObject().value("sort").toString(), QString("name"));
        QCOMPARE(run({"config", "set", "sort", "colour"}, &o), 1);
        QCOMPARE(run({"config", "reset", "sort"}), 0);
    }
};

QTEST_GUILESS_MAIN(TstCli)
#include "tst_cli.moc"
