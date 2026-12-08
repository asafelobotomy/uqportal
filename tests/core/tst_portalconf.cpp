// portals.conf: enable, disable and the check, on the files people really have.
#include "portalconf.h"

#include <QTest>

using namespace uqportal;

static const QString kHypr = "[preferred]\ndefault=hyprland;gtk\n";

class TstPortalConf : public QObject {
    Q_OBJECT
private slots:
    void desktopName()
    {
        QCOMPARE(conf::desktopName("Hyprland"), QString("hyprland"));
        QCOMPARE(conf::desktopName("uQ:Hyprland"), QString("uq"));
        QCOMPARE(conf::desktopName(""), QString("hyprland"));
    }

    void enableFromSystemFile()
    {
        const QString t = conf::enable("", kHypr);
        QVERIFY(t.startsWith(conf::header));
        QVERIFY(t.contains("default=hyprland;gtk"));
        QVERIFY(t.contains("org.freedesktop.impl.portal.FileChooser=uq\n"));
        QVERIFY(t.contains("org.freedesktop.impl.portal.AppChooser=uq\n"));
        QVERIFY(t.contains("org.freedesktop.impl.portal.Access=uq\n"));
        QVERIFY(conf::isEnabled(t));
        QVERIFY(conf::notRouted(t).isEmpty());
        QVERIFY(!conf::isEnabled(kHypr));
        QCOMPARE(conf::notRouted(kHypr), QStringList({"FileChooser", "AppChooser", "Access", "Email", "Account", "DynamicLauncher", "Print"}));
    }

    void anOlderEnableStillCountsAsOn()
    {
        // The file `uqportal enable` wrote before Access was added.
        const QString old = conf::header + "\n[preferred]\norg.freedesktop.impl.portal.FileChooser=uq\n"
                                           "org.freedesktop.impl.portal.AppChooser=uq\ndefault=hyprland;gtk\n";
        QVERIFY(conf::isEnabled(old));
        QCOMPARE(conf::notRouted(old), QStringList({"Access", "Email", "Account", "DynamicLauncher", "Print"}));
        const QString now = conf::enable(old, kHypr);
        QVERIFY(conf::notRouted(now).isEmpty());
        QCOMPARE(now.count("FileChooser="), 1);
        QVERIFY(conf::disable(now, kHypr).isEmpty());
    }

    void onlyCoreInterfacesDecideEnabled()
    {
        QVERIFY(!conf::isEnabled("[preferred]\norg.freedesktop.impl.portal.Access=uq\n"
                                 "org.freedesktop.impl.portal.FileChooser=uq\n"));
        QVERIFY(!conf::isEnabled("[preferred]\norg.freedesktop.impl.portal.FileChooser=gtk;uq\n"
                                 "org.freedesktop.impl.portal.AppChooser=uq\n"));
        QVERIFY(!conf::isEnabled("[other]\norg.freedesktop.impl.portal.FileChooser=uq\n"
                                 "org.freedesktop.impl.portal.AppChooser=uq\n"));
    }

    void enableKeepsUsersLines()
    {
        const QString mine = "[preferred]\ndefault=gtk\norg.freedesktop.impl.portal.FileChooser=kde\n"
                             "org.freedesktop.impl.portal.Settings=darkman\n";
        const QString t = conf::enable(mine, kHypr);
        QVERIFY(!t.startsWith(conf::header));
        QVERIFY(t.contains("Settings=darkman"));
        QVERIFY(!t.contains("FileChooser=kde"));
        QCOMPARE(t.count("FileChooser="), 1);
        QVERIFY(conf::isEnabled(t));
        QCOMPARE(conf::enable(t, kHypr), t); // twice changes nothing
    }

    void enableWithoutPreferredSection()
    {
        const QString t = conf::enable("# mine\n", "");
        QVERIFY(t.contains("# mine\n\n[preferred]\norg.freedesktop.impl.portal.FileChooser=uq"));
    }

    void disableOwnFileDeletesIt()
    {
        QVERIFY(conf::disable(conf::enable("", kHypr), kHypr).isEmpty());
        QVERIFY(conf::disable(conf::enable("", ""), "").isEmpty());
    }

    void disableKeepsUserAdditions()
    {
        QString t = conf::enable("", kHypr);
        t += "org.freedesktop.impl.portal.Settings=darkman\n";
        const QString after = conf::disable(t, kHypr);
        QVERIFY(after.contains("darkman"));
        QVERIFY(!conf::isEnabled(after));
    }

    void disableLeavesOtherBackends()
    {
        const QString t = "[preferred]\norg.freedesktop.impl.portal.FileChooser=kde\n";
        QCOMPARE(conf::disable(t, kHypr), t);
    }
};

QTEST_GUILESS_MAIN(TstPortalConf)
#include "tst_portalconf.moc"
