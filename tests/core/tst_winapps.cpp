// uQexec's right-click entries: which apps there are, what a program or prefix gets, and that a
// quick command reports what it did.
#include "winapps.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstWinApps : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    QString m_root;
    QList<winapps::App> m_apps;

    static void write(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static QStringList names(const QVariantList &l)
    {
        QStringList out;
        for (const QVariant &v : l)
            out << v.toMap().value(QStringLiteral("name")).toString();
        return out;
    }
    static QStringList argv(const QVariantList &l, const QString &name)
    {
        for (const QVariant &v : l)
            if (v.toMap().value(QStringLiteral("name")).toString() == name)
                return v.toMap().value(QStringLiteral("argv")).toStringList();
        return {};
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("UQEXEC_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8());
        m_root = winapps::appsRoot();
        QCOMPARE(m_root, m_dir.filePath(QStringLiteral("data/uqexec/apps")));
        write(m_root + QStringLiteral("/seven/app.json"), R"({"id": "seven", "name": "7-Zip"})");
        write(m_root + QStringLiteral("/seven/prefix/system.reg"), "WINE REGISTRY");
        QDir().mkpath(m_root + QStringLiteral("/seven/prefix/drive_c/Program Files/7-Zip"));
        write(m_root + QStringLiteral("/aa-game/app.json"), R"({"name": "Zork"})");
        write(m_root + QStringLiteral("/run-once/app.json"), R"({"name": "Run once"})");
        QDir().mkpath(m_root + QStringLiteral("/broken")); // no app.json
        m_apps = winapps::list(m_root);
    }

    void apps()
    {
        QCOMPARE(m_apps.size(), 2);
        QCOMPARE(m_apps.at(0).name, QStringLiteral("7-Zip")); // by name, not id
        QCOMPARE(m_apps.at(1).name, QStringLiteral("Zork"));
        QCOMPARE(winapps::appOf(m_root + QStringLiteral("/seven/prefix/drive_c/x.exe"), m_apps), 0);
        QCOMPARE(winapps::appOf(m_root + QStringLiteral("/sevenup/x.exe"), m_apps), -1);
        QVERIFY(winapps::isProgram(QStringLiteral("/d/SETUP.EXE")));
        QVERIFY(winapps::isProgram(QStringLiteral("/d/a.msi")));
        QVERIFY(!winapps::isProgram(QStringLiteral("/d/a.lnk")));
        QVERIFY(winapps::isShortcut(QStringLiteral("/d/A.LNK")));
    }

    void programOutsideApps()
    {
        const QVariantList l = winapps::entries(QStringLiteral("/home/u/Downloads/setup.exe"), false, false, m_apps,
                                                QStringLiteral("uqexec"), QStringLiteral("/home/u"));
        QCOMPARE(names(l), (QStringList{"Install as an app…", "Run once in a sandbox", "Run in 7-Zip", "Run in Zork"}));
        QCOMPARE(argv(l, "Install as an app…"), (QStringList{"uqexec", "/home/u/Downloads/setup.exe"}));
        QCOMPARE(argv(l, "Run in 7-Zip"), (QStringList{"uqexec", "run", "--app", "seven", "/home/u/Downloads/setup.exe"}));
        QVERIFY(winapps::entries(QStringLiteral("/d/notes.txt"), false, false, m_apps, "uqexec", "/home/u").isEmpty());
        QVERIFY(winapps::entries(QStringLiteral("/d/a.lnk"), false, false, m_apps, "uqexec", "/home/u").isEmpty());
        QVERIFY(winapps::entries(QStringLiteral("/d/a.exe"), false, false, m_apps, QString(), "/home/u").isEmpty());
    }

    void programInsideApp()
    {
        const QString exe = m_root + QStringLiteral("/seven/prefix/drive_c/Program Files/7-Zip/7zG.exe");
        const QVariantList l = winapps::entries(exe, false, false, m_apps, "uqexec", "/home/u");
        QCOMPARE(names(l), (QStringList{"Run in 7-Zip", "Add to the app menu", "Open 7-Zip in uQexec"}));
        QCOMPARE(argv(l, "Add to the app menu"), (QStringList{"uqexec", "entry-add", "seven", exe}));
        QVERIFY(l.at(1).toMap().value("quick").toBool());
        const QVariantList lnk = winapps::entries(m_root + "/seven/prefix/drive_c/a.lnk", false, false, m_apps, "uqexec", "/home/u");
        QCOMPARE(names(lnk), (QStringList{"Add to the app menu", "Open 7-Zip in uQexec"}));
        const QVariantList msi = winapps::entries(m_root + "/seven/prefix/drive_c/patch.msi", false, false, m_apps, "uqexec", "/home/u");
        QCOMPARE(names(msi), (QStringList{"Run in 7-Zip", "Open 7-Zip in uQexec"}));
        QVERIFY(winapps::entries(m_root + "/seven/prefix/drive_c/readme.txt", false, false, m_apps, "uqexec", "/home/u").isEmpty());
    }

    void appFolders()
    {
        const QString pfx = m_root + QStringLiteral("/seven/prefix");
        const QVariantList l = winapps::entries(pfx, true, false, m_apps, "uqexec", "/home/u");
        QCOMPARE(names(l).mid(0, 3), (QStringList{"Open 7-Zip in uQexec", "Open its C: drive", "Wine settings"}));
        QCOMPARE(l.at(1).toMap().value("go").toString(), pfx + "/drive_c");
        QCOMPARE(argv(l, "Registry"), (QStringList{"uqexec", "tool", "seven", "regedit"}));
        QVERIFY(names(l).contains("Command prompt"));
        // A picked folder deeper in: nothing; the folder on show there: the app's tools.
        const QString deep = pfx + "/drive_c/Program Files/7-Zip";
        QVERIFY(winapps::entries(deep, true, false, m_apps, "uqexec", "/home/u").isEmpty());
        QCOMPARE(names(winapps::entries(deep, true, true, m_apps, "uqexec", "/home/u")).first(), QStringLiteral("Open 7-Zip in uQexec"));
        // On its C: drive, no "Open its C: drive".
        QVERIFY(!names(winapps::entries(pfx + "/drive_c", true, false, m_apps, "uqexec", "/home/u")).contains("Open its C: drive"));
    }

    void otherPrefixes()
    {
        const QString home = m_dir.filePath(QStringLiteral("home"));
        const QString wine = home + QStringLiteral("/.wine");
        write(wine + "/system.reg", "x");
        QDir().mkpath(wine + "/drive_c/Games/Old");
        const QVariantList l = winapps::entries(wine, true, false, m_apps, "uqexec", home);
        QVERIFY(!names(l).contains("Command prompt"));
        QVERIFY(names(l).contains("Stop all programs"));
        QCOMPARE(argv(l, "Wine settings"), (QStringList{"uqexec", "tool", "--prefix", wine, "winecfg"}));
        // The folder on show inside it finds the prefix above; a picked one there doesn't.
        QCOMPARE(names(winapps::entries(wine + "/drive_c/Games/Old", true, true, m_apps, "uqexec", home)).first(), QStringLiteral("Open its C: drive"));
        QVERIFY(winapps::entries(wine + "/drive_c/Games/Old", true, false, m_apps, "uqexec", home).isEmpty());
        QCOMPARE(names(winapps::entries(wine + "/drive_c", true, false, m_apps, "uqexec", home)).first(), QStringLiteral("Wine settings"));
        QVERIFY(winapps::entries(home, true, true, m_apps, "uqexec", home).isEmpty());
        // Proton's and Bottles' prefixes: only their C: drive.
        const QString proton = home + "/steamapps/compatdata/42/pfx";
        write(proton + "/system.reg", "x");
        QDir().mkpath(proton + "/drive_c");
        QCOMPARE(names(winapps::entries(proton, true, false, m_apps, "uqexec", home)), QStringList{"Open its C: drive"});
        const QString bottle = home + "/bottles/Games";
        write(bottle + "/system.reg", "x");
        write(bottle + "/bottle.yml", "Runner: soda");
        QDir().mkpath(bottle + "/drive_c");
        QVERIFY(winapps::ownedElsewhere(bottle));
        QCOMPARE(names(winapps::entries(bottle, true, false, m_apps, "uqexec", home)), QStringList{"Open its C: drive"});
    }

    void quickCommand()
    {
        // A stand-in uqexec that answers as entry-add does.
        const QString fake = m_dir.filePath(QStringLiteral("uqexec"));
        write(fake, "#!/bin/sh\nif [ \"$2\" = seven ]; then echo 'Added entry 2: Seven FM'; exit 0; fi\n"
                    "echo 'uqexec: no app gone' >&2; exit 2\n");
        QFile::setPermissions(fake, QFile::permissions(fake) | QFile::ExeUser);
        qputenv("UQPORTAL_UQEXEC", fake.toUtf8());
        WinApps w;
        QVERIFY(w.available());
        QSignalSpy spy(&w, &WinApps::finished);
        QCOMPARE(w.run({{"name", "x"}, {"argv", QStringList{"sh", "-c", "true"}}}), QStringLiteral("That isn't a uQexec command."));
        QCOMPARE(w.run({{"name", "Add"}, {"argv", QStringList{fake, "entry-add", "seven", "/x.lnk"}}, {"quick", true}}), QString());
        QVERIFY(spy.wait(5000));
        QCOMPARE(spy.last().at(0).toString(), QString());
        QCOMPARE(spy.last().at(1).toString(), QStringLiteral("Added “Seven FM” to the app menu."));
        QCOMPARE(w.run({{"name", "Add"}, {"argv", QStringList{fake, "entry-add", "gone", "/x.lnk"}}, {"quick", true}}), QString());
        QVERIFY(spy.wait(5000));
        QCOMPARE(spy.last().at(0).toString(), QStringLiteral("uQexec couldn't do it: no app gone"));
        qputenv("UQPORTAL_UQEXEC", "");
        QVERIFY(!WinApps().available());
        QVERIFY(WinApps().entriesFor("/d/a.exe", false, false).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstWinApps)
#include "tst_winapps.moc"
