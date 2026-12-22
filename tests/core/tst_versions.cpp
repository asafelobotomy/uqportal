#include "jobs.h"
#include "versions.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <sys/stat.h>
#include <unistd.h>

using namespace uqportal;

class TestVersions : public QObject {
    Q_OBJECT
    QTemporaryDir m_tmp;
    QString m_top;
    std::atomic_bool m_stop{false};

    static void write(const QString &path, const QByteArray &text, const QDateTime &at)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
        f.flush();
        QVERIFY(f.setFileTime(at, QFileDevice::FileModificationTime));
    }
    static QDateTime day(int d) { return QDateTime(QDate(2026, 12, d), QTime(10, 5)); }
    void snap(int n, const QByteArray &text, int changed, int taken)
    {
        const QString at = QStringLiteral("%1/.snapshots/%2").arg(m_top).arg(n);
        write(at + QStringLiteral("/snapshot/docs/a.txt"), text, day(changed));
        write(at + QStringLiteral("/info.xml"),
              QStringLiteral("<?xml version=\"1.0\"?>\n<snapshot><type>single</type><num>%1</num><date>2026-12-%2 09:00:00</date>"
                             "<description>timeline</description></snapshot>").arg(n).arg(taken).toUtf8(), day(taken));
    }

private slots:
    void init()
    {
        static int n = 0;
        m_top = m_tmp.path() + QStringLiteral("/t%1").arg(++n);
        write(m_top + QStringLiteral("/docs/a.txt"), "now", day(20));
    }

    void aFilesVersionsAreTheDifferentOnes()
    {
        snap(9, "old", 10, 11);
        snap(10, "old", 10, 12); // the same as in 9: one version, the newer snapshot's
        snap(11, "older still", 13, 14);
        snap(12, "now", 20, 21); // as it is now
        const QString path = m_top + QStringLiteral("/docs/a.txt");
        const versions::Store store = versions::storeFor(path);
        QCOMPARE(store.folder, m_top + QStringLiteral("/.snapshots"));
        QCOMPARE(store.top, m_top);
        const QList<versions::Version> all = versions::list(path, store, m_stop);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all.at(0).snapshot, QStringLiteral("11"));
        QCOMPARE(all.at(1).snapshot, QStringLiteral("10"));
        QCOMPARE(all.at(1).note, QStringLiteral("timeline"));
        QCOMPARE(all.at(1).taken.toUTC().time(), QTime(9, 0));
        QCOMPARE(all.at(1).size, 3);
        QCOMPARE(versions::originalOf(all.at(1).path), path);
    }

    void aFolderHasOnePerSnapshot()
    {
        snap(1, "a", 1, 2);
        snap(2, "a", 1, 3);
        const QString path = m_top + QStringLiteral("/docs");
        const QList<versions::Version> all = versions::list(path, versions::storeFor(path), m_stop);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all.first().snapshot, QStringLiteral("2"));
        QVERIFY(all.first().dir);
        // The top itself too.
        QCOMPARE(versions::list(m_top, versions::storeFor(m_top), m_stop).size(), 2);
    }

    void zfsGoesByTheDateInTheName()
    {
        const QString store = m_top + QStringLiteral("/.zfs/snapshot/");
        write(store + QStringLiteral("autosnap_2026-12-09_10:05:01_hourly/docs/a.txt"), "1", day(9));
        write(store + QStringLiteral("autosnap_2026-12-12_00:00:01_daily/docs/a.txt"), "22", day(11));
        const QString path = m_top + QStringLiteral("/docs/a.txt");
        const QList<versions::Version> all = versions::list(path, versions::storeFor(path), m_stop);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all.first().taken.date(), QDate(2026, 12, 12));
        QCOMPARE(all.last().taken.time(), QTime(10, 5));
        QCOMPARE(versions::originalOf(all.first().path), path);
    }

    void pathsOutsideASnapshotHaveNoOriginal()
    {
        QCOMPARE(versions::originalOf(QStringLiteral("/home/me/a.txt")), QString());
        QCOMPARE(versions::originalOf(QStringLiteral("/.snapshots/3/snapshot")), QStringLiteral("/"));
        QCOMPARE(versions::originalOf(QStringLiteral("/.snapshots/3/snapshot/etc/fstab")), QStringLiteral("/etc/fstab"));
        QCOMPARE(versions::originalOf(QStringLiteral("/home/.snapshots/notes/snapshot/x")), QString());
    }

    void namesCarryTheDate()
    {
        QCOMPARE(versions::datedName(QStringLiteral("a.b.txt"), false, day(2)), QStringLiteral("a.b (2 Dec 2026 10.05).txt"));
        QCOMPARE(versions::datedName(QStringLiteral(".profile"), false, day(2)), QStringLiteral(".profile (2 Dec 2026 10.05)"));
        QCOMPARE(versions::datedName(QStringLiteral("v1.2"), true, day(2)), QStringLiteral("v1.2 (2 Dec 2026 10.05)"));
    }

    void lookSaysWhatItFound()
    {
        Versions v;
        QSignalSpy spy(&v, &Versions::foundChanged);
        v.look(m_top + QStringLiteral("/docs/a.txt"));
        QTRY_VERIFY(v.found().value(QStringLiteral("done")).toBool());
        QCOMPARE(v.found().value(QStringLiteral("state")).toString(), QStringLiteral("none"));
        snap(1, "now", 20, 21);
        v.look(m_top + QStringLiteral("/docs/a.txt"));
        QTRY_COMPARE(v.found().value(QStringLiteral("state")).toString(), QStringLiteral("same"));
        snap(2, "x", 3, 22);
        v.look(m_top + QStringLiteral("/docs/a.txt"));
        QTRY_COMPARE(v.found().value(QStringLiteral("state")).toString(), QStringLiteral("ok"));
        if (::geteuid() == 0)
            return; // root may look anywhere
        QVERIFY(QFile::setPermissions(m_top + QStringLiteral("/.snapshots"), QFile::Permissions()));
        v.look(m_top + QStringLiteral("/docs/a.txt"));
        QTRY_COMPARE(v.found().value(QStringLiteral("state")).toString(), QStringLiteral("locked"));
        QFile::setPermissions(m_top + QStringLiteral("/.snapshots"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    void putBackReplacesAndCanBeUndone()
    {
        qputenv("XDG_DATA_HOME", (m_top + QStringLiteral("/data")).toUtf8());
        snap(1, "old", 10, 11);
        const QString path = m_top + QStringLiteral("/docs/a.txt");
        const QString old = m_top + QStringLiteral("/.snapshots/1/snapshot/docs/a.txt");
        const auto text = [](const QString &p) { QFile f(p); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("?"); };
        Jobs jobs;
        QSignalSpy done(&jobs, &Jobs::finished);
        jobs.putBack(old, m_top + QStringLiteral("/docs"));
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(done.first().first().toString(), QString());
        QCOMPARE(text(path), QByteArray("old"));
        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(text(path), QByteArray("now"));

        jobs.copyAs(old, m_top + QStringLiteral("/docs"), QStringLiteral("a (then).txt"));
        jobs.copyAs(old, m_top + QStringLiteral("/docs"), QStringLiteral("a (then).txt"));
        QTRY_COMPARE(done.size(), 3);
        QCOMPARE(text(path), QByteArray("now"));
        QCOMPARE(QDir(m_top + QStringLiteral("/docs")).entryList(QDir::Files).size(), 3);
        QCOMPARE(jobs.undo(), QString());
        QCOMPARE(QDir(m_top + QStringLiteral("/docs")).entryList(QDir::Files).size(), 2);
        QCOMPARE(text(old), QByteArray("old"));
    }
};

QTEST_GUILESS_MAIN(TestVersions)
#include "tst_versions.moc"
