#include "mimeapps.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QDateTime>
#include <QTest>

#include <sys/time.h>

using namespace uqportal;

static apps::Entry app(const QString &id, const QString &name, const QStringList &mimes)
{
    apps::Entry e;
    e.id = id;
    e.name = name;
    e.mimeTypes = mimes;
    e.exec = id + " %F";
    return e;
}

static QStringList ids(const QList<apps::Entry> &l)
{
    QStringList out;
    for (const apps::Entry &e : l)
        out << e.id;
    return out;
}

class TstMimeApps : public QObject {
    Q_OBJECT
    QList<apps::Entry> m_all{app("gimp", "GIMP", {"image/png", "image/jpeg"}), app("qview", "Qview", {"image/png"}),
                             app("kate", "Kate", {"text/plain"}), app("hexedit", "Hex", {"application/octet-stream"})};

private slots:
    void parsesTheThreeGroups()
    {
        const mimeapps::Lists l = mimeapps::parse("[Default Applications]\nimage/png=qview.desktop;gimp.desktop;\n"
                                                  "[Added Associations]\ntext/plain=kate.desktop\n"
                                                  "[Removed Associations]\nimage/png=gimp.desktop;\n");
        QCOMPARE(l.defaults.value("image/png"), QStringList({"qview", "gimp"}));
        QCOMPARE(l.added.value("text/plain"), QStringList({"kate"}));
        QCOMPARE(l.removed.value("image/png"), QStringList({"gimp"}));
    }
    void chainWidens()
    {
        const QStringList c = mimeapps::chain("text/x-python");
        QCOMPARE(c.first(), QString("text/x-python"));
        QVERIFY(c.contains("text/plain"));
        QVERIFY(c.indexOf("text/plain") < c.indexOf("application/octet-stream"));
    }
    void withoutListsAppsThatNameTheTypeByName()
    {
        QCOMPARE(ids(mimeapps::pick({"image/png", "application/octet-stream"}, {}, m_all)),
                 QStringList({"gimp", "qview", "hexedit"}));
    }
    void theDefaultComesFirst()
    {
        const mimeapps::Lists user = mimeapps::parse("[Default Applications]\nimage/png=qview.desktop\n");
        QCOMPARE(ids(mimeapps::pick({"image/png"}, {user}, m_all)), QStringList({"qview", "gimp"}));
        // The user's list wins over the system's.
        const mimeapps::Lists sys = mimeapps::parse("[Default Applications]\nimage/png=gimp.desktop\n");
        QCOMPARE(ids(mimeapps::pick({"image/png"}, {user, sys}, m_all)).first(), QString("qview"));
    }
    void aDefaultForANearerTypeBeatsAWiderOne()
    {
        const mimeapps::Lists l = mimeapps::parse("[Default Applications]\ntext/plain=kate.desktop\n"
                                                  "application/octet-stream=hexedit.desktop\n");
        QCOMPARE(ids(mimeapps::pick({"text/x-python", "text/plain", "application/octet-stream"}, {l}, m_all)),
                 QStringList({"kate", "hexedit"}));
    }
    void removedAndMissingAppsAreNotOffered()
    {
        const mimeapps::Lists l = mimeapps::parse("[Default Applications]\nimage/png=uninstalled.desktop;qview.desktop\n"
                                                  "[Removed Associations]\nimage/png=gimp.desktop\n");
        QCOMPARE(ids(mimeapps::pick({"image/png"}, {l}, m_all)), QStringList({"qview"}));
        QList<apps::Entry> all = m_all;
        all[1].removed = true; // Hidden=true
        QCOMPARE(ids(mimeapps::pick({"image/png"}, {}, all)), QStringList({"gimp"}));
    }
    void addedAssociationsCount()
    {
        const mimeapps::Lists l = mimeapps::parse("[Added Associations]\nimage/png=kate.desktop\n");
        QCOMPARE(ids(mimeapps::pick({"image/png"}, {l}, m_all)), QStringList({"kate", "gimp", "qview"}));
    }
    void withDefaultKeepsTheRest()
    {
        QCOMPARE(mimeapps::withDefault("", "image/png", "qview"), QString("[Default Applications]\nimage/png=qview.desktop;\n"));
        const QString before = "[Added Associations]\ntext/plain=kate.desktop;\n\n[Default Applications]\n"
                               "image/png=gimp.desktop;\ntext/plain=kate.desktop;\n\n[Removed Associations]\nx/y=z.desktop;\n";
        QCOMPARE(mimeapps::withDefault(before, "image/png", "qview.desktop"),
                 QString("[Added Associations]\ntext/plain=kate.desktop;\n\n[Default Applications]\n"
                         "image/png=qview.desktop;\ntext/plain=kate.desktop;\n\n[Removed Associations]\nx/y=z.desktop;\n"));
        QCOMPARE(mimeapps::withDefault(before, "video/mp4", "reelo"),
                 QString("[Added Associations]\ntext/plain=kate.desktop;\n\n[Default Applications]\n"
                         "image/png=gimp.desktop;\ntext/plain=kate.desktop;\nvideo/mp4=reelo.desktop;\n\n"
                         "[Removed Associations]\nx/y=z.desktop;\n"));
        // A key of the same name in another group is left alone.
        QCOMPARE(mimeapps::withDefault("[Added Associations]\nimage/png=a.desktop;\n", "image/png", "b"),
                 QString("[Added Associations]\nimage/png=a.desktop;\n\n[Default Applications]\nimage/png=b.desktop;\n"));
    }
    void readsThisSystemAndSavesADefault()
    {
        QTemporaryDir dir;
        qputenv("XDG_DATA_HOME", (dir.path() + "/share").toUtf8());
        qputenv("XDG_DATA_DIRS", (dir.path() + "/sys").toUtf8());
        qputenv("XDG_CONFIG_HOME", (dir.path() + "/config").toUtf8());
        qputenv("XDG_CONFIG_DIRS", (dir.path() + "/etc").toUtf8());
        const auto write = [&](const QString &rel, const QString &text) {
            QDir().mkpath(QFileInfo(dir.path() + "/" + rel).absolutePath());
            QFile f(dir.path() + "/" + rel);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text.toUtf8());
        };
        write("sys/applications/b-view.desktop", "[Desktop Entry]\nType=Application\nName=B view\nExec=bview %f\nMimeType=image/png;\n");
        write("sys/applications/kde/org.a.desktop", "[Desktop Entry]\nType=Application\nName=A view\nExec=aview %U\nMimeType=image/png;\nNoDisplay=true\n");
        write("share/applications/b-view.desktop", "[Desktop Entry]\nType=Application\nName=B view (mine)\nExec=mine %f\nMimeType=image/png;\n");
        QCOMPARE(ids(mimeapps::appsFor("image/png")), QStringList({"kde-org.a", "b-view"}));
        QCOMPARE(mimeapps::appsFor("image/png").at(1).name, QString("B view (mine)"));
        QVERIFY(mimeapps::setDefault("image/png", "b-view"));
        QCOMPARE(ids(mimeapps::appsFor("image/png")), QStringList({"b-view", "kde-org.a"}));
        QVERIFY(mimeapps::appsFor("audio/flac").isEmpty());
        // Telegram's id ends in .desktop: the default names its real file.
        write("sys/applications/org.telegram.desktop.desktop", "[Desktop Entry]\nType=Application\nName=Telegram\nExec=Telegram -- %u\nMimeType=x-scheme-handler/tg;\n");
        // The list of installed apps is kept until a folder's time changes. Written in the same
        // clock tick as the read above (often, on CI's overlay filesystem), the folder keeps its
        // time: move it on, as a later install would.
        const QByteArray apps = QFile::encodeName(dir.path() + "/sys/applications");
        const struct timeval later[2] = {{QDateTime::currentSecsSinceEpoch() + 5, 0}, {QDateTime::currentSecsSinceEpoch() + 5, 0}};
        QCOMPARE(::utimes(apps.constData(), later), 0);
        QCOMPARE(ids(mimeapps::appsFor("x-scheme-handler/tg")), QStringList({"org.telegram.desktop"}));
        QVERIFY(mimeapps::setDefault("x-scheme-handler/tg", "org.telegram.desktop"));
        QFile list(dir.path() + "/config/mimeapps.list");
        QVERIFY(list.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(list.readAll()).contains("x-scheme-handler/tg=org.telegram.desktop.desktop;"));
    }
};

QTEST_GUILESS_MAIN(TstMimeApps)
#include "tst_mimeapps.moc"
