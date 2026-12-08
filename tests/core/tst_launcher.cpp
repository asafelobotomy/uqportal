// DynamicLauncher: PrepareInstall read, the icon's preview, the results and the token policy.
#include "launcher.h"

#include <QDBusVariant>
#include <QTest>

using namespace uqportal;

namespace {

const QByteArray kPng = QByteArray("\x89PNG\r\n\x1a\n", 8) + "rest";

} // namespace

class TstLauncher : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { launcher::registerDBusTypes(); }

    void defaults()
    {
        const launcher::Prepare p = launcher::parse("org.example.Browser", "Maps",
                                                    QVariant::fromValue(launcher::Icon{"bytes", kPng}), {});
        QCOMPARE(p.name, QString("Maps"));
        QCOMPARE(p.type, launcher::kApplication);
        QVERIFY(p.editableName);
        QVERIFY(p.modal);
        QCOMPARE(p.icon.bytes, kPng);
    }

    void webapp()
    {
        const QVariantMap o{{"launcher_type", 2u}, {"target", "https://maps.example.org/"},
                            {"editable_name", false}, {"modal", false}};
        const launcher::Prepare p = launcher::parse("a", "Maps", {}, o);
        QCOMPARE(p.type, launcher::kWebapp);
        QCOMPARE(p.target, QString("https://maps.example.org/"));
        QVERIFY(!p.editableName);
        QVERIFY(!p.modal);
        const QVariantMap m = launcher::toMap(p);
        QVERIFY(m.value("webapp").toBool());
        QCOMPARE(m.value("icon").toString(), QString());
    }

    void wrongOptionsAreIgnored()
    {
        const launcher::Prepare p = launcher::parse("a", "n", {}, {{"launcher_type", 7u}, {"target", "x"}, {"editable_name", "no"}});
        QCOMPARE(p.type, launcher::kApplication);
        QVERIFY(p.target.isEmpty()); // only a web app has one
        QVERIFY(p.editableName);
    }

    void iconForms()
    {
        const launcher::Icon i{"bytes", kPng};
        QCOMPARE(launcher::iconIn(QVariant::fromValue(QDBusVariant(QVariant::fromValue(i)))).bytes, kPng);
        // A themed icon (("themed", <["x"]>)) isn't something the portal sends; it is left out.
        QVERIFY(launcher::iconIn(QVariant::fromValue(launcher::Icon{"themed", "x"})).bytes.isEmpty());
        QVERIFY(launcher::iconIn(QVariant("x")).bytes.isEmpty());
    }

    void preview()
    {
        QCOMPARE(launcher::previewUrl(kPng), "data:image/png;base64," + QString::fromLatin1(kPng.toBase64()));
        QVERIFY(launcher::previewUrl("\xff\xd8\xff\xe0 jfif").startsWith("data:image/jpeg;base64,"));
        QVERIFY(launcher::previewUrl("<?xml version=\"1.0\"?>\n<svg xmlns=\"…\"/>").startsWith("data:image/svg+xml;base64,"));
        QVERIFY(launcher::previewUrl("GIF89a").isEmpty());
    }

    void results()
    {
        launcher::Prepare p = launcher::parse("a", "Maps", QVariant::fromValue(launcher::Icon{"bytes", kPng}), {});
        QVariantMap r = launcher::results(p, " My maps ");
        QCOMPARE(r.value("name").toString(), QString("My maps"));
        // The icon goes back as a variant holding the serialized icon.
        const QVariant inner = r.value("icon").value<QDBusVariant>().variant();
        QCOMPARE(inner.value<launcher::Icon>().bytes, kPng);
        QCOMPARE(launcher::results(p, "").value("name").toString(), QString("Maps"));
        p.editableName = false;
        QCOMPARE(launcher::results(p, "Other").value("name").toString(), QString("Maps"));
    }

    void tokenPolicy()
    {
        QCOMPARE(launcher::tokenResponse("org.gnome.Epiphany"), 0u);
        QCOMPARE(launcher::tokenResponse("org.gnome.Software"), 0u);
        QCOMPARE(launcher::tokenResponse("org.mozilla.firefox"), 2u);
        QCOMPARE(launcher::tokenResponse(""), 2u);
    }

    void supportedTypes() { QCOMPARE(launcher::kSupportedTypes, 3u); }
};

QTEST_GUILESS_MAIN(TstLauncher)
#include "tst_launcher.moc"
