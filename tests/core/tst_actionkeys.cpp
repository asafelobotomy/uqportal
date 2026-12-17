// Keys for apps' right-click entries (Opener::setActionKeys): saved, checked, taken off.
#include "opener.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstActionKeys : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
private slots:
    void initTestCase() { qputenv("UQPORTAL_ACTION_KEYS", (tmp.path() + "/action-keys").toUtf8()); }

    void setCheckAndClear()
    {
        Opener o;
        QSignalSpy changed(&o, &Opener::actionKeysChanged);
        QCOMPARE(o.setActionKeys("/usr/share/kio/servicemenus/kyko.desktop", "open", "ctrl+alt+k"), QString());
        QCOMPARE(o.actionKeys().value("kyko.desktop#open").toString(), QString("Ctrl+Alt+K"));
        QCOMPARE(changed.count(), 1);
        QVERIFY(!o.setActionKeys("/x/scan.desktop", "scan", "Ctrl+Alt+K").isEmpty()); // taken
        QVERIFY(!o.setActionKeys("/x/scan.desktop", "scan", "K").isEmpty());          // no modifier
        QVERIFY(!o.setActionKeys("/x/scan.desktop", "scan", "Ctrl+K, Ctrl+L").isEmpty());
        QCOMPARE(o.setActionKeys("/x/scan.desktop", "scan", "F9"), QString());
        QCOMPARE(o.setActionKeys("/elsewhere/kyko.desktop", "open", ""), QString());
        QVERIFY(!o.actionKeys().contains("kyko.desktop#open"));
        QCOMPARE(o.actionKeys().value("scan.desktop#scan").toString(), QString("F9"));
    }
};

QTEST_GUILESS_MAIN(TstActionKeys)
#include "tst_actionkeys.moc"
