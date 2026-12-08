// Email.ComposeEmail: the options read, the mailto: URI and the mail app's command.
#include "email.h"

#include <QTest>
#include <QUrl>
#include <QUrlQuery>

using namespace uqportal;

namespace {

email::Message sample()
{
    return email::parse({{"address", "ann@example.org"},
                         {"addresses", QStringList{"bob@example.org", "ann@example.org"}},
                         {"cc", QStringList{"cat@example.org"}},
                         {"bcc", QStringList{"dan@example.org"}},
                         {"subject", "Q3 & Q4 numbers"},
                         {"body", "Hi,\nit's attached."},
                         {"attachments", QStringList{"/home/u/a b.ods", "file:///tmp/x,y.pdf", "https://e.org/z"}}});
}

} // namespace

class TstEmail : public QObject {
    Q_OBJECT
private slots:
    void parse()
    {
        const email::Message m = sample();
        QCOMPARE(m.to, QStringList({"ann@example.org", "bob@example.org"}));
        QCOMPARE(m.cc, QStringList({"cat@example.org"}));
        QCOMPARE(m.bcc, QStringList({"dan@example.org"}));
        QCOMPARE(m.subject, QString("Q3 & Q4 numbers"));
        QCOMPARE(m.attachments, QStringList({"/home/u/a b.ods", "/tmp/x,y.pdf"}));
    }

    void wrongTypesAreIgnored()
    {
        const email::Message m = email::parse({{"address", 5}, {"cc", "not a list"}, {"subject", QStringList{"x"}}});
        QVERIFY(m.to.isEmpty());
        QVERIFY(m.cc.isEmpty());
        QVERIFY(m.subject.isEmpty());
    }

    void mailtoRoundTrips()
    {
        const QUrl u(email::mailto(sample()));
        QCOMPARE(u.scheme(), QString("mailto"));
        QCOMPARE(u.path(), QString("ann@example.org,bob@example.org"));
        const QUrlQuery q(u);
        QCOMPARE(q.queryItemValue("subject", QUrl::FullyDecoded), QString("Q3 & Q4 numbers"));
        QCOMPARE(q.queryItemValue("body", QUrl::FullyDecoded), QString("Hi,\nit's attached."));
        QCOMPARE(q.queryItemValue("cc", QUrl::FullyDecoded), QString("cat@example.org"));
        const QStringList attach = q.allQueryItemValues("attach", QUrl::FullyDecoded);
        QCOMPARE(attach.size(), 2);
        QCOMPARE(QUrl(attach[0]).toLocalFile(), QString("/home/u/a b.ods"));
    }

    void mailtoWithoutAnything()
    {
        QCOMPARE(email::mailto({}), QString("mailto:"));
    }

    void commandForAMailtoApp()
    {
        const QStringList c = email::command("org.gnome.Evolution", "evolution %U", sample());
        QCOMPARE(c.size(), 2);
        QCOMPARE(c[0], QString("evolution"));
        QVERIFY(c[1].startsWith("mailto:ann@example.org"));
        // No field code: the URI goes last. Other codes are dropped, %% is a %.
        QCOMPARE(email::command("claws", "claws-mail --compose", {}), QStringList({"claws-mail", "--compose", "mailto:"}));
        QCOMPARE(email::command("x", "mua --icon %i --name %c 50%%", {}), QStringList({"mua", "--icon", "--name", "50%", "mailto:"}));
        QVERIFY(email::command("x", "\"broken", {}).isEmpty());
    }

    void commandForThunderbird()
    {
        const QStringList c = email::command("org.mozilla.Thunderbird", "/usr/lib/thunderbird/thunderbird %u", sample());
        QCOMPARE(c.size(), 3);
        QCOMPARE(c[1], QString("-compose"));
        QVERIFY(c[2].startsWith("to='ann@example.org,bob@example.org',cc='cat@example.org',bcc='dan@example.org'"));
        QVERIFY2(c[2].contains("body='Hi,\nit\u2019s attached.'"), qPrintable(c[2]));
        QVERIFY2(c[2].contains("attachment='file:///home/u/a%20b.ods,file:///tmp/x%2Cy.pdf'"), qPrintable(c[2]));
    }

    void thunderbirdFlatpakLeavesFileForwarding()
    {
        const QStringList c = email::command("org.mozilla.Thunderbird",
                                             "/usr/bin/flatpak run --command=thunderbird --file-forwarding org.mozilla.Thunderbird @@u %u @@",
                                             sample());
        QCOMPARE(c.mid(0, 5), QStringList({"/usr/bin/flatpak", "run", "--command=thunderbird", "--file-forwarding",
                                           "org.mozilla.Thunderbird"}));
        QCOMPARE(c.value(5), QString("-compose"));
        QCOMPARE(c.size(), 7);
    }
};

QTEST_GUILESS_MAIN(TstEmail)
#include "tst_email.moc"
