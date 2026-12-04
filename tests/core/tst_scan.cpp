// What uQportal reads from oysterAV about a folder, with a stand-in for oyst-cli.
#include "scan.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstScan : public QObject {
    Q_OBJECT
private slots:
    void parses()
    {
        const scan::State s = scan::parse(R"({"ok": true, "folder": "/d", "watched": true,
            "last_scan": {"job_id": "j", "finished_at": "2026-12-03T09:30:00", "clean": false},
            "flagged": [{"path": "/d/bad.exe", "threat": "Eicar-Test", "pack": "clamav"}, {"path": "relative"}]})");
        QVERIFY(s.known && s.watched && !s.lastClean);
        QCOMPARE(s.lastScan, QDateTime(QDate(2026, 12, 3), QTime(9, 30)));
        QCOMPARE(s.flagged.size(), 1);
        QCOMPARE(s.flagged.value("/d/bad.exe"), QString("Eicar-Test"));
        // oysterAV writes the time with microseconds.
        const scan::State real = scan::parse(R"({"ok": true, "last_scan": {"finished_at": "2026-12-04T21:48:23.636083", "clean": true}})");
        QCOMPARE(real.lastScan.date(), QDate(2026, 12, 4));
        QCOMPARE(real.lastScan.time().hour(), 21);
        QVERIFY(!scan::parse("Traceback…").known);
        QVERIFY(!scan::parse(R"({"ok": false})").known);
    }
    void summaries()
    {
        const QDateTime now(QDate(2026, 12, 4), QTime(12, 0));
        scan::State s;
        QCOMPARE(scan::summary(s, now), QString());
        s.known = true;
        QCOMPARE(scan::summary(s, now), QString("Never scanned by oysterAV"));
        s.lastScan = QDateTime(QDate(2026, 12, 3), QTime(9, 30));
        s.lastClean = true;
        QCOMPARE(scan::summary(s, now), QString("Scanned 3 Dec, clean"));
        s.lastScan = QDateTime(QDate(2026, 12, 4), QTime(9, 5));
        s.lastClean = false;
        s.watched = true;
        QCOMPARE(scan::summary(s, now), QString("Watched by oysterAV · Scanned today at 09:05, with findings"));
    }
    void asksOysterAV()
    {
        QTemporaryDir tmp;
        const QString stub = tmp.path() + "/oyst-cli";
        QFile f(stub);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#!/bin/sh\necho \"$*\" >>\"$(dirname \"$0\")/asked\"\n"
                "echo '{\"ok\": true, \"watched\": false, \"last_scan\": null, \"flagged\": ["
                "{\"path\": \"/d/bad.exe\", \"threat\": \"Eicar-Test\"}, {\"path\": \"/d/sub/deep.bin\", \"threat\": \"X\"}]}'\n");
        f.close();
        QVERIFY(QFile::setPermissions(stub, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        qputenv("UQPORTAL_OYST", stub.toLocal8Bit());
        Scan scan;
        QVERIFY(scan.available());
        QSignalSpy spy(&scan, &Scan::changed);
        scan.look("/d");
        scan.look("/d");         // one question at a time
        scan.look("network:");   // not a folder on this computer
        QVERIFY(spy.wait(5000));
        QCOMPARE(scan.revision(), 1);
        QCOMPARE(scan.threat("/d/bad.exe"), QString("Eicar-Test"));
        QCOMPARE(scan.threat("/d/sub"), QString("something inside"));
        QCOMPARE(scan.threat("/d/fine.txt"), QString());
        QCOMPARE(scan.flaggedIn("/d"), 2);
        QCOMPARE(scan.summary("/d"), QString("Never scanned by oysterAV"));
        scan.look("/d"); // asked a moment ago: not again
        QTest::qWait(300);
        QFile asked(tmp.path() + "/asked");
        QVERIFY(asked.open(QIODevice::ReadOnly));
        QCOMPARE(asked.readAll(), QByteArray("status folder /d --json\n"));
    }
    void withoutOysterAVNothingIsAsked()
    {
        qputenv("UQPORTAL_OYST", "");
        Scan scan;
        QVERIFY(!scan.available());
        scan.look("/d");
        QCOMPARE(scan.threat("/d/bad.exe"), QString());
        QCOMPARE(scan.summary("/d"), QString());
        qputenv("UQPORTAL_OYST", "/nonexistent/oyst-cli");
        Scan broken;
        QSignalSpy spy(&broken, &Scan::changed);
        broken.look("/d");
        QVERIFY(spy.wait(5000));
        QCOMPARE(broken.summary("/d"), QString());
    }
};

QTEST_GUILESS_MAIN(TstScan)
#include "tst_scan.moc"
