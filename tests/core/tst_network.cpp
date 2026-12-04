// Network addresses as typed. Connecting is tried for real by tests/gui/network.sh.
#include "network.h"

#include <QTest>

using namespace uqportal;

class TstNetwork : public QObject {
    Q_OBJECT
private slots:
    void addresses()
    {
        QCOMPARE(network::address(QStringLiteral("sftp://me@nas/srv")), QStringLiteral("sftp://me@nas/srv"));
        QCOMPARE(network::address(QStringLiteral(" SSH://nas ")), QStringLiteral("sftp://nas"));
        QCOMPARE(network::address(QStringLiteral("\\\\nas\\photos")), QStringLiteral("smb://nas/photos"));
        QCOMPARE(network::address(QStringLiteral("//nas/photos")), QStringLiteral("smb://nas/photos"));
        QCOMPARE(network::address(QStringLiteral("smb://nas/")), QStringLiteral("smb://nas/"));
        // Not network addresses: plain paths, our own places, a scheme with nothing after it.
        QCOMPARE(network::address(QStringLiteral("/home/me")), QString());
        QCOMPARE(network::address(QStringLiteral("~/notes")), QString());
        QCOMPARE(network::address(QStringLiteral("file:///etc")), QString());
        QCOMPARE(network::address(QStringLiteral("trash:")), QString());
        QCOMPARE(network::address(QStringLiteral("sftp://")), QString());
        QCOMPARE(network::address(QStringLiteral("a b://x")), QString());
        QCOMPARE(network::address(QStringLiteral("///three")), QString());
    }
    void noPlaceForALocalPath()
    {
        Network n;
        QVERIFY(n.placeFor(QStringLiteral("/home/me")).isEmpty());
        QVERIFY(n.question().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstNetwork)
#include "tst_network.moc"
