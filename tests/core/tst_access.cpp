// Access.AccessDialog: the question read from its arguments, and the results sent back.
#include "access.h"

#include <QTest>

using namespace uqportal;

class TstAccess : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { registerDBusTypes(); }

    void defaults()
    {
        const access::Question q = access::parse("org.mozilla.firefox", "Allow Firefox to use the camera?",
                                                 "Firefox wants to use the camera.", "", {});
        QCOMPARE(q.title, QString("Allow Firefox to use the camera?"));
        QCOMPARE(q.grantLabel, QString("Allow"));
        QCOMPARE(q.denyLabel, QString("Don't allow"));
        QVERIFY(q.modal);
        QVERIFY(q.choices.isEmpty());
        QVERIFY(access::results(q, {}).isEmpty());
    }

    void options()
    {
        const DBusChoices choices{{"remember", "Remember this", {}, "true"},
                                  {"quality", "Quality", {{"hd", "HD"}, {"sd", "SD"}}, "sd"}};
        const QVariantMap o{{"grant_label", "Share"},
                            {"deny_label", "Not now"},
                            {"icon", "camera-web-symbolic"},
                            {"modal", false},
                            {"choices", QVariant::fromValue(choices)}};
        const access::Question q = access::parse("a", "t", "s", "b", o);
        QCOMPARE(q.grantLabel, QString("Share"));
        QCOMPARE(q.denyLabel, QString("Not now"));
        QCOMPARE(q.icon, QString("camera-web-symbolic"));
        QVERIFY(!q.modal);
        QCOMPARE(q.choices.size(), 2);
        const QVariantMap m = access::toMap(q);
        QCOMPARE(m.value("body").toString(), QString("b"));
        const QVariantList cm = m.value("choices").toList();
        QCOMPARE(cm.size(), 2);
        QCOMPARE(cm[1].toMap().value("options").toList()[0].toMap().value("label").toString(), QString("HD"));
    }

    void wrongTypesAreIgnored()
    {
        const QVariantMap o{{"grant_label", 3}, {"deny_label", ""}, {"modal", "no"}, {"choices", "x"}};
        const access::Question q = access::parse("a", "t", "s", "", o);
        QCOMPARE(q.grantLabel, QString("Allow"));
        QCOMPARE(q.denyLabel, QString("Don't allow"));
        QVERIFY(q.modal);
        QVERIFY(q.choices.isEmpty());
    }

    void resultsKeepOnlyTheQuestionsChoices()
    {
        const DBusChoices choices{{"remember", "Remember this", {}, "false"}};
        const access::Question q =
            access::parse("a", "t", "s", "", {{"choices", QVariant::fromValue(choices)}});
        const QVariantMap r = access::results(q, choicePairs({QVariantList{"remember", "true"},
                                                               QVariantList{"other", "x"}}));
        const DBusPairs got = r.value("choices").value<DBusPairs>();
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].first, QString("remember"));
        QCOMPARE(got[0].second, QString("true"));
    }
};

QTEST_GUILESS_MAIN(TstAccess)
#include "tst_access.moc"
