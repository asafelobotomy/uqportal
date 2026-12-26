// Folder sizes (core/foldersizes.h): how deep a count goes, what it leaves out, and App.sizes'
// keeping, asking again and sorting by them.
#include "foldermodel.h"
#include "foldersizes.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

namespace {
void put(const QString &path, int bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray(bytes, 'x'));
}
} // namespace

class TstFolderSizes : public QObject {
    Q_OBJECT
    std::atomic_bool m_go{false};

private slots:
    void levels()
    {
        QCOMPARE(foldersizes::levelsOf("off"), -1);
        QCOMPARE(foldersizes::levelsOf(""), -1);
        QCOMPARE(foldersizes::levelsOf("10"), 10);
        QCOMPARE(foldersizes::levelsOf("all"), 0);
    }

    // Twelve folders in one another, 100 bytes in each: ten levels see ten of them.
    void depth()
    {
        QTemporaryDir t;
        QString at = t.path();
        for (int i = 0; i < 12; ++i) {
            put(at + "/f", 100);
            at += "/d";
        }
        foldersizes::Sum s = foldersizes::measure(t.path(), 10, {}, m_go);
        QCOMPARE(s.bytes, 1000);
        QVERIFY(!s.whole);
        s = foldersizes::measure(t.path(), 1, {}, m_go);
        QCOMPARE(s.bytes, 100);
        s = foldersizes::measure(t.path(), 0, {}, m_go);
        QCOMPARE(s.bytes, 1200);
        QVERIFY(s.whole);
        QCOMPARE(foldersizes::measure(t.path(), 12, {}, m_go).whole, true);
    }

    void leavesOut()
    {
        QTemporaryDir t, other;
        put(other.path() + "/big", 5000);
        put(t.path() + "/.hidden/a", 10);
        put(t.path() + "/skipped/b", 20);
        QVERIFY(QFile::link(other.path(), t.path() + "/link"));
        QVERIFY(QFile::link(other.path() + "/big", t.path() + "/filelink"));
        QCOMPARE(foldersizes::measure(t.path(), 0, {}, m_go).bytes, 30);
        QCOMPARE(foldersizes::measure(t.path(), 0, {t.path() + "/skipped"}, m_go).bytes, 10);
        std::atomic_bool stop{true};
        QCOMPARE(foldersizes::measure(t.path(), 0, {}, stop).whole, false);
    }

    void keepsAndAsksAgain()
    {
        QTemporaryDir t;
        put(t.path() + "/a", 10);
        FolderSizes sizes;
        QCOMPARE(sizes.bytesOf(t.path()), -1); // off
        sizes.setSetting("10");
        QCOMPARE(sizes.bytesOf("trash:"), -1);
        QVERIFY(!sizes.of(t.path()).value("known").toBool());
        QTRY_COMPARE(sizes.bytesOf(t.path()), 10);
        put(t.path() + "/b", 5);
        QCOMPARE(sizes.bytesOf(t.path()), 10);
        sizes.outdate();
        QCOMPARE(sizes.bytesOf(t.path()), 10); // the old one until the new one is in
        QTRY_COMPARE(sizes.bytesOf(t.path()), 15);
        // Asked and dropped, then asked again: nothing is stuck.
        put(t.path() + "/c/d", 5);
        sizes.bytesOf(t.path() + "/c");
        sizes.moved();
        QTRY_COMPARE(sizes.bytesOf(t.path() + "/c"), 5);
        // An empty folder holds nothing, and says so; one that isn't there says nothing.
        QDir(t.path()).mkdir("empty");
        QTRY_COMPARE(sizes.bytesOf(t.path() + "/empty"), 0);
        QSignalSpy settled(&sizes, &FolderSizes::settled);
        sizes.bytesOf(t.path() + "/gone");
        QTRY_COMPARE(settled.size(), 1);
        QCOMPARE(sizes.bytesOf(t.path() + "/gone"), -1);
        QTest::qWait(250);
        QCOMPARE(settled.size(), 1); // and isn't asked for over and over
    }

    void sorts()
    {
        QTemporaryDir t;
        put(t.path() + "/a/f", 10);
        put(t.path() + "/b/f", 3000);
        put(t.path() + "/c/f", 200);
        FolderSizes sizes;
        sizes.setSetting("10");
        FolderModel m;
        m.setSizes(&sizes);
        m.setSortKey("size");
        m.setFolder(t.path());
        const auto names = [&m] {
            QString s;
            for (int i = 0; i < m.count(); ++i)
                s += m.get(i).value("name").toString();
            return s;
        };
        QTRY_COMPARE(names(), QString("bca"));
        m.setSortReverse(true);
        QCOMPARE(names(), QString("acb"));
        m.setSortKey("name");
        m.setSortReverse(false);
        QCOMPARE(names(), QString("abc"));
    }
};

QTEST_GUILESS_MAIN(TstFolderSizes)
#include "tst_foldersizes.moc"
