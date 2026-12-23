// Devices and network: remembered servers, Taildrop's device list, the apps offered by
// "Other app…" and what "Find an app" searches for.
#include "opener.h"
#include "sendto.h"
#include "servers.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstReaching : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

private slots:
    void initTestCase()
    {
        qputenv("UQPORTAL_KEEPS", m_dir.filePath("state").toUtf8());
    }

    void addressesAreTidied()
    {
        QCOMPARE(servers::tidy("sftp://me:secret@web/srv/www/"), QString("sftp://me@web/srv/www"));
        QCOMPARE(servers::tidy("smb://nas/photos"), QString("smb://nas/photos"));
        QCOMPARE(servers::tidy("ftp://files.example.org/"), QString("ftp://files.example.org"));
        QCOMPARE(servers::tidy("not an address"), QString());
        QCOMPARE(servers::tidy("file:///etc"), QString());
        QCOMPARE(servers::tidy("mtp://[usb:001,004]/"), QString()); // a phone isn't a server to remember
        QCOMPARE(servers::label("smb://nas/photos"), QString("photos on nas"));
        QCOMPARE(servers::label("sftp://me@web/srv/www"), QString("srv/www on web (me)"));
        QCOMPARE(servers::label("davs://cloud.example.org"), QString("cloud.example.org"));
        QCOMPARE(servers::kind("sftp://a"), QString("SSH"));
        QCOMPARE(servers::kind("smb://a/b"), QString("Windows share"));
        QCOMPARE(servers::kind("davs://a"), QString("WebDAV"));
        QCOMPARE(servers::kind("nfs://a/b"), QString("NFS"));
        QCOMPARE(servers::kind("ftp://a"), QString("FTP"));
    }

    void serversAreRememberedNewestFirst()
    {
        QVERIFY(servers::read().isEmpty());
        QVERIFY(servers::remember("smb://nas/photos"));
        QVERIFY(servers::remember("sftp://me:secret@web/srv"));
        QVERIFY(servers::remember("smb://nas/photos/")); // again: moves to the front, once
        QCOMPARE(servers::read(), QStringList({"smb://nas/photos", "sftp://me@web/srv"}));
        QFile f(servers::statePath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("secret"));
        QVERIFY(servers::remember("nothing")); // not an address: nothing changes
        QCOMPARE(servers::read().size(), 2);
        QCOMPARE(servers::rows(servers::read()).first().toMap().value("name").toString(), QString("photos on nas"));
        QVERIFY(servers::forget("smb://nas/photos"));
        QCOMPARE(servers::read(), QStringList({"sftp://me@web/srv"}));
        QStringList many;
        for (int i = 0; i < 20; ++i)
            many = servers::with(many, QStringLiteral("ftp://host%1").arg(i));
        QCOMPARE(many.size(), servers::kMost);
        QCOMPARE(many.first(), QString("ftp://host19"));
    }

    void taildropGoesToMyOwnDevicesThatAreOn()
    {
        const QByteArray status = R"({"BackendState":"Running","Self":{"UserID":7,"HostName":"solon"},"Peer":{
            "k1":{"HostName":"Pixel","DNSName":"pixel-9.tail1234.ts.net.","OS":"android","UserID":7,"Online":true,"TailscaleIPs":["100.64.0.2","fd7a::2"]},
            "k2":{"HostName":"laptop","DNSName":"laptop.tail1234.ts.net.","OS":"linux","UserID":7,"Online":false,"TailscaleIPs":["100.64.0.3"]},
            "k3":{"HostName":"friend","DNSName":"friend.tail9.ts.net.","OS":"windows","UserID":9,"Online":true,"TailscaleIPs":["100.64.0.4"]},
            "k4":{"HostName":"server","DNSName":"server.tail1234.ts.net.","OS":"linux","UserID":7,"Online":true,"Tags":["tag:server"],"TailscaleIPs":["100.64.0.5"]},
            "k5":{"HostName":"desk","DNSName":"desk.tail1234.ts.net.","OS":"linux","UserID":7,"Online":true,"TailscaleIPs":["100.64.0.6"]}}})";
        const QVariantList d = sendto::devices(status);
        QCOMPARE(d.size(), 2);
        QCOMPARE(d.at(0).toMap().value("name").toString(), QString("desk"));
        QCOMPARE(d.at(1).toMap().value("name").toString(), QString("pixel-9"));
        QCOMPARE(d.at(1).toMap().value("host").toString(), QString("100.64.0.2"));
        QCOMPARE(d.at(1).toMap().value("icon").toString(), QString("phone"));
        QVERIFY(sendto::devices(R"({"BackendState":"Stopped","Peer":{}})").isEmpty());
        QVERIFY(sendto::devices("not json").isEmpty());
        QVERIFY(sendto::problem("Access denied: file access denied", "desk").contains("scale_tail"));
        QVERIFY(sendto::problem("", "desk").contains("desk"));
    }

    void senderRunsTailscale()
    {
        // A stand-in tailscale: prints a status, and writes down what `file cp` was given.
        const QString fake = m_dir.filePath("tailscale");
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("#!/bin/sh\nif [ \"$1\" = status ]; then echo '{\"BackendState\":\"Running\",\"Self\":{\"UserID\":1},\"Peer\":{\"a\":{\"HostName\":\"desk\",\"UserID\":1,\"Online\":true,\"TailscaleIPs\":[\"100.64.0.6\"]}}}'; exit 0; fi\n"
                               "case \"$*\" in *100.64.0.9:*) echo 'no route' >&2; exit 1;; esac\nprintf '%s\\n' \"$@\" > '%1'\n").arg(m_dir.filePath("said")).toUtf8());
        f.close();
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("UQPORTAL_TAILSCALE", fake.toUtf8());
        Sender sender;
        QSignalSpy changed(&sender, &Sender::devicesChanged);
        sender.look();
        QVERIFY(changed.wait(5000));
        QCOMPARE(sender.devices().size(), 1);
        QSignalSpy sent(&sender, &Sender::sent);
        sender.taildrop({"/tmp/-odd name.txt", "/tmp/b.png"}, "100.64.0.6", "desk");
        QVERIFY(sent.wait(5000));
        QCOMPARE(sent.first().first().toString(), QString("Sent 2 files to “desk”."));
        QFile said(m_dir.filePath("said"));
        QVERIFY(said.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(said.readAll()), QString("file\ncp\n--\n/tmp/-odd name.txt\n/tmp/b.png\n100.64.0.6:\n"));
        QSignalSpy failed(&sender, &Sender::failed);
        sender.taildrop({"/tmp/a"}, "100.64.0.9", "phone");
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.first().first().toString(), QString("“phone” isn't reachable right now."));
        // Without Tailscale nothing is offered and a send says so.
        qputenv("UQPORTAL_TAILSCALE", "");
        Sender none;
        none.look();
        QVERIFY(none.devices().isEmpty());
        QSignalSpy no(&none, &Sender::failed);
        none.taildrop({"/tmp/a"}, "100.64.0.6", "desk");
        QCOMPARE(no.size(), 1);
    }

    void otherAppsAndFindAnApp()
    {
        QCOMPARE(Opener::findWords("application/epub+zip", "Book.EPUB"), QString("epub"));
        QCOMPARE(Opener::findWords("application/x-blender", "scene"), QString("blender"));
        QCOMPARE(Opener::findWords("image/vnd.djvu", "odd.name with spaces"), QString("djvu"));
        // Only apps that take a file are offered.
        const QString appsDir = m_dir.filePath("share/applications");
        QDir().mkpath(appsDir);
        const auto app = [&](const QString &id, const QString &body) {
            QFile f(appsDir + "/" + id + ".desktop");
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(("[Desktop Entry]\nType=Application\n" + body).toUtf8());
        };
        app("zeta", "Name=Zeta\nExec=zeta %f\n");
        app("alpha", "Name=Alpha\nExec=alpha %U\n");
        app("nofile", "Name=No File\nExec=nofile\n");
        app("hidden", "Name=Hidden\nExec=hidden %f\nNoDisplay=true\n");
        qputenv("XDG_DATA_HOME", m_dir.filePath("share").toUtf8());
        qputenv("XDG_DATA_DIRS", m_dir.filePath("none").toUtf8());
        Opener opener;
        QStringList names;
        for (const QVariant &v : opener.allApps())
            names << v.toMap().value("name").toString();
        QCOMPARE(names, QStringList({"Alpha", "Zeta"}));
        // "Find an app" runs bindaru's window with the search.
        const QString fake = m_dir.filePath("bindaru-gui");
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral("#!/bin/sh\nprintf '%s\\n' \"$@\" > '%1'\n").arg(m_dir.filePath("asked")).toUtf8());
        f.close();
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("UQPORTAL_BINDARU", fake.toUtf8());
        QVERIFY(opener.canFindApp());
        QVERIFY(opener.findApp("application/epub+zip", "Book.epub"));
        QTRY_VERIFY(QFile::exists(m_dir.filePath("asked")));
        const auto asked = [&] {
            QFile f(m_dir.filePath("asked"));
            return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
        };
        QTRY_COMPARE(asked(), QString("--search\nepub\n"));
        qputenv("UQPORTAL_BINDARU", "");
        QVERIFY(!opener.canFindApp());
        QVERIFY(!opener.findApp("application/epub+zip", "Book.epub"));
    }
};

QTEST_MAIN(TstReaching)
#include "tst_reaching.moc"
