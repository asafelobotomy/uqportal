// Account.GetUserInformation: who the user is and what is shared.
#include "account.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstAccount : public QObject {
    Q_OBJECT
    QTemporaryDir d;

    QString touch(const QString &name)
    {
        QFile f(d.filePath(name));
        if (f.open(QIODevice::WriteOnly))
            f.write("png");
        return f.fileName();
    }

private slots:
    void fromAccountsService()
    {
        const QString icon = touch("icon");
        const account::User u = account::pick({{"UserName", "ann"}, {"RealName", " Ann Lee "}, {"IconFile", icon}},
                                              "other", "Someone Else,,,", d.path());
        QCOMPARE(u.id, QString("ann"));
        QCOMPARE(u.name, QString("Ann Lee"));
        QCOMPARE(u.image, icon);
    }

    void fromThePasswordDatabase()
    {
        account::User u = account::pick({}, "ann", "Ann Lee,Room 1,,", d.path());
        QCOMPARE(u.id, QString("ann"));
        QCOMPARE(u.name, QString("Ann Lee"));
        QVERIFY(u.image.isEmpty());
        // No real name anywhere: the login.
        u = account::pick({{"RealName", ""}}, "ann", "", d.path());
        QCOMPARE(u.name, QString("ann"));
    }

    void pictureFallsBackToFace()
    {
        const QString face = touch(".face");
        const account::User u = account::pick({{"IconFile", d.filePath("missing")}}, "ann", "", d.path());
        QCOMPARE(u.image, face);
        QFile::remove(face);
    }

    void results()
    {
        const account::User u{"ann", "Ann Lee", "/var/lib/AccountsService/icons/a b"};
        QVariantMap r = account::results(u, "Annie", true);
        QCOMPARE(r.value("id").toString(), QString("ann"));
        QCOMPARE(r.value("name").toString(), QString("Annie"));
        QCOMPARE(r.value("image").toString(), QString("file:///var/lib/AccountsService/icons/a%20b"));
        r = account::results(u, "  ", false);
        QCOMPARE(r.value("name").toString(), QString("Ann Lee"));
        QCOMPARE(r.value("image").toString(), QString());
        QCOMPARE(account::results({"ann", "Ann", ""}, "Ann", true).value("image").toString(), QString());
    }
};

QTEST_GUILESS_MAIN(TstAccount)
#include "tst_account.moc"
