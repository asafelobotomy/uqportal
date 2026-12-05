// Desktop entries for the Open with list.
#include "apps.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

static void write(const QString &path, const QByteArray &text)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}

class TstApps : public QObject {
    Q_OBJECT
private slots:
    void parseLocalised()
    {
        const auto e = apps::parse("x", "[Desktop Entry]\nType=Application\nName=Files\nName[de]=Dateien\n"
                                        "Icon=org.x\nMimeType=text/plain;image/png;\n[Desktop Action new]\nName=New\n", "de_DE");
        QVERIFY(e);
        QCOMPARE(e->name, QString("Dateien"));
        QCOMPARE(e->mimeTypes, QStringList({"text/plain", "image/png"}));
    }

    void parseRejects()
    {
        QVERIFY(!apps::parse("x", "[Desktop Entry]\nType=Link\nName=X\n", "C"));
        QVERIFY(!apps::parse("x", "[Desktop Entry]\nType=Application\n", "C"));
        QVERIFY(apps::parse("x", "[Desktop Entry]\nType=Application\nName=A\nNoDisplay=true\n", "C")->hidden);
    }

    void lookupNestedAndFallback()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("kde");
        write(d.path() + "/kde/org.kate.desktop", "[Desktop Entry]\nType=Application\nName=Kate\n");
        write(d.path() + "/org.app.desktop", "[Desktop Entry]\nType=Application\nName=App\\sOne\n");
        QCOMPARE(apps::lookup("kde-org.kate", {d.path()}).name, QString("Kate"));
        QCOMPARE(apps::lookup("org.app", {d.path()}).name, QString("App One"));
        const auto none = apps::lookup("org.kde.dolphin", {d.path()});
        QCOMPARE(none.name, QString("Dolphin"));
        QCOMPARE(apps::fileFor("../etc/x", {d.path()}), QString());
        // Telegram's id ends in .desktop; its file is org.telegram.desktop.desktop.
        write(d.path() + "/org.telegram.desktop.desktop", "[Desktop Entry]\nType=Application\nName=Telegram\n");
        QCOMPARE(apps::lookup("org.telegram.desktop", {d.path()}).name, QString("Telegram"));
        QCOMPARE(apps::lookup("org.telegram.desktop.desktop", {d.path()}).name, QString("Telegram"));
    }

    void searchOrder()
    {
        QList<apps::Entry> list{{"a", "Image viewer", "", "", "", {}, false, false, "", false}, {"b", "Viewer", "", "", "", {}, false, false, "", false},
                                {"c", "Paint", "", "draws and views", "", {}, false, false, "", false}};
        const auto r = apps::search(list, "view");
        QCOMPARE(r.size(), 3);
        QCOMPARE(r[0].id, QString("b"));
        QCOMPARE(r[1].id, QString("a"));
    }
};

QTEST_GUILESS_MAIN(TstApps)
#include "tst_apps.moc"
