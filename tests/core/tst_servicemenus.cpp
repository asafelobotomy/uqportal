#include "opener.h"
#include "servicemenus.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal::servicemenus;

static const char *kScan = "[Desktop Entry]\nType=Service\nMimeType=all/allfiles;inode/directory;\n"
                           "Actions=scan;update\nX-KDE-Submenu=oysterAV\nX-KDE-Submenu[de]=AusternAV\n\n"
                           "[Desktop Action scan]\nName=Scan for threats\nName[de]=Auf Bedrohungen prüfen\n"
                           "Icon=oysterav\nExec=oyst-cli scan %F\n\n"
                           "[Desktop Action update]\nName=No exec\n";

class TstServiceMenus : public QObject {
    Q_OBJECT
private slots:
    void parsesActions()
    {
        const Menu m = parse("/x/scan.desktop", kScan, "C");
        QCOMPARE(m.mimes, QStringList({"all/allfiles", "inode/directory"}));
        QCOMPARE(m.actions.size(), 1); // the one without Exec is dropped
        QCOMPARE(m.actions.first().name, QString("Scan for threats"));
        QCOMPARE(m.actions.first().exec, QString("oyst-cli scan %F"));
        QCOMPARE(m.actions.first().submenu, QString("oysterAV"));
        QCOMPARE(m.actions.first().file, QString("/x/scan.desktop"));
        const Menu de = parse("/x/scan.desktop", kScan, "de_DE");
        QCOMPARE(de.actions.first().name, QString("Auf Bedrohungen prüfen"));
        QCOMPARE(de.actions.first().submenu, QString("AusternAV"));
    }
    void terminalOnTheMenuOrTheAction()
    {
        const QString text = "[Desktop Entry]\nType=Service\nMimeType=all/all;\nTerminal=true\nActions=a;b\n"
                             "[Desktop Action a]\nName=A\nExec=a %f\n"
                             "[Desktop Action b]\nName=B\nExec=b %f\nTerminal=false\n";
        const Menu m = parse("f", text, "C");
        QVERIFY(m.actions.at(0).terminal);
        QVERIFY(!m.actions.at(1).terminal);
        QVERIFY(!parse("/x/scan.desktop", kScan, "C").actions.first().terminal);
    }
    void aTerminalEntryRunsInTheTerminal()
    {
        QTemporaryDir dir;
        const QString menus = dir.path() + "/share/kio/servicemenus", out = dir.path() + "/argv";
        QDir().mkpath(menus);
        QFile menu(menus + "/crumbs-uninstall.desktop");
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write("[Desktop Entry]\nType=Service\nMimeType=all/allfiles;\nTerminal=true\nActions=uninstall\n"
                   "[Desktop Action uninstall]\nName=Uninstall with crumbs…\nExec=crumbs uninstall --file %f\n");
        menu.close();
        QFile term(dir.path() + "/term");
        QVERIFY(term.open(QIODevice::WriteOnly));
        term.write(QString("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1.part' && mv '%1.part' '%1'\n").arg(out).toUtf8());
        term.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        term.close();
        qputenv("XDG_DATA_HOME", (dir.path() + "/home").toUtf8());
        qputenv("XDG_DATA_DIRS", (dir.path() + "/share").toUtf8());
        qputenv("TERMINAL", term.fileName().toUtf8());
        QVERIFY(uqportal::Opener().runAction(menu.fileName(), "uninstall", {"/apps/My App.AppImage"}));
        QTRY_VERIFY(QFile::exists(out));
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(f.readAll()), QString("-e\ncrumbs\nuninstall\n--file\n/apps/My App.AppImage\n"));
    }
    void onlyServices()
    {
        QVERIFY(parse("f", "[Desktop Entry]\nType=Application\nActions=a\n[Desktop Action a]\nName=A\nExec=a\n", "C").actions.isEmpty());
        QVERIFY(parse("f", QString(kScan).replace("Type=Service", "Type=Service\nHidden=true"), "C").actions.isEmpty());
        QVERIFY(parse("f", QString(kScan).replace("Type=Service", "Type=Service\nX-uQportal-Hide=true"), "C").actions.isEmpty());
    }
    void matching()
    {
        const QStringList png{"image/png", "application/octet-stream"};
        const QStringList py{"text/x-python", "text/plain", "application/octet-stream"};
        const QStringList dir{"inode/directory"};
        QVERIFY(matches({"all/all"}, dir, true));
        QVERIFY(matches({"all/allfiles"}, png, false));
        QVERIFY(!matches({"all/allfiles"}, dir, true));
        QVERIFY(matches({"image/*"}, png, false));
        QVERIFY(!matches({"image/*"}, py, false));
        QVERIFY(!matches({"application/*"}, png, false)); // not through the widest type
        QVERIFY(matches({"text/plain"}, py, false));      // a kind of plain text
        QVERIFY(matches({"application/octet-stream"}, png, false));
        QVERIFY(!matches({"application/octet-stream"}, dir, true));
        QVERIFY(matches({"inode/directory"}, dir, true));
        QVERIFY(!matches({}, png, false));
    }
    void everySelectedItemMustMatchAndCountsApply()
    {
        Menu images = parse("img", "[Desktop Entry]\nType=Service\nMimeType=image/*;\nActions=a\nX-KDE-MinNumberOfUrls=2\n"
                                   "[Desktop Action a]\nName=Join\nExec=join %F\n", "C");
        const QStringList png{"image/png", "application/octet-stream"}, txt{"text/plain", "application/octet-stream"};
        QCOMPARE(forSelection({images}, {png, png}, {false, false}).size(), 1);
        QVERIFY(forSelection({images}, {png}, {false}).isEmpty());             // fewer than the minimum
        QVERIFY(forSelection({images}, {png, txt}, {false, false}).isEmpty()); // one isn't a picture
        images.minFiles = 0;
        images.maxFiles = 1;
        QVERIFY(forSelection({images}, {png, png}, {false, false}).isEmpty());
        QVERIFY(forSelection({images}, {}, {}).isEmpty());
    }
    void usersMenusNeedTheExecutableMarkAndHideSystemOnes()
    {
        QTemporaryDir dir;
        const QString mine = dir.path() + "/mine", sys = dir.path() + "/sys";
        QDir().mkpath(mine);
        QDir().mkpath(sys);
        const auto write = [](const QString &file, const QString &name, bool exec) {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QString("[Desktop Entry]\nType=Service\nMimeType=all/all;\nActions=a\n[Desktop Action a]\nName=%1\nExec=x %F\n").arg(name).toUtf8());
            f.setPermissions(exec ? QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner : QFile::ReadOwner | QFile::WriteOwner);
        };
        write(mine + "/downloaded.desktop", "Downloaded", false);
        write(mine + "/trusted.desktop", "Trusted", true);
        write(mine + "/shadow.desktop", "Shadowed, off", false);
        write(sys + "/shadow.desktop", "System one the user turned off", false);
        write(sys + "/system.desktop", "System", false);
        QStringList names;
        for (const Menu &m : installed({mine, sys}))
            names << m.actions.first().name;
        names.sort();
        QCOMPARE(names, QStringList({"System", "Trusted"}));
    }
};

QTEST_GUILESS_MAIN(TstServiceMenus)
#include "tst_servicemenus.moc"
