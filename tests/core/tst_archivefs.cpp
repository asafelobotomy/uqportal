// The inside of an archive as folders: addresses, listings with the folders the archive only
// implies, hostile paths left out, and the folder model showing one.
#include "archivefs.h"
#include "foldermodel.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

namespace {
void touch(const QString &path, const QByteArray &data = "x")
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}
bool bsdtar(const QStringList &args, const QString &in)
{
    QProcess p;
    p.setWorkingDirectory(in);
    p.start(QStringLiteral("bsdtar"), args);
    return p.waitForFinished(20000) && p.exitCode() == 0;
}
QStringList paths(const QList<archivefs::Entry> &entries)
{
    QStringList out;
    for (const archivefs::Entry &e : entries)
        out << e.path + (e.dir ? QStringLiteral("/") : QString());
    out.sort();
    return out;
}
} // namespace

class TstArchiveFs : public QObject {
    Q_OBJECT
private slots:
    void addresses()
    {
        QVERIFY(archivefs::isAddress(QStringLiteral("archive:/a/b.zip")));
        QVERIFY(!archivefs::isAddress(QStringLiteral("/a/b.zip")));
        auto a = archivefs::parse(QStringLiteral("archive:/a/b.zip//docs/./sub/"));
        QVERIFY(a);
        QCOMPARE(a->archive, QStringLiteral("/a/b.zip"));
        QCOMPARE(a->inner, QStringLiteral("docs/sub"));
        a = archivefs::parse(QStringLiteral("archive:/a/b.zip"));
        QVERIFY(a);
        QCOMPARE(a->inner, QString());
        QVERIFY(!archivefs::parse(QStringLiteral("archive:b.zip")));
        QVERIFY(!archivefs::parse(QStringLiteral("archive:/")));
        QVERIFY(!archivefs::parse(QStringLiteral("archive:/a/b.zip//../../etc")));
        QCOMPARE(archivefs::address(QStringLiteral("/a/b.zip")), QStringLiteral("archive:/a/b.zip"));
        QCOMPARE(archivefs::address(QStringLiteral("/a/b.zip"), QStringLiteral("docs")), QStringLiteral("archive:/a/b.zip//docs"));
        QCOMPARE(archivefs::parentOf(QStringLiteral("archive:/a/b.zip//docs/sub")), QStringLiteral("archive:/a/b.zip//docs"));
        QCOMPARE(archivefs::parentOf(QStringLiteral("archive:/a/b.zip//docs")), QStringLiteral("archive:/a/b.zip"));
        QCOMPARE(archivefs::parentOf(QStringLiteral("archive:/a/b.zip")), QStringLiteral("/a"));
    }

    void listsWhatIsIn()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("src/docs/sub/x.txt")), "hello");
        touch(d.filePath(QStringLiteral("src/top.txt")));
        // Files named one by one: the zip has no entries for docs/ and docs/sub/.
        QVERIFY(bsdtar({QStringLiteral("--format"), QStringLiteral("zip"), QStringLiteral("-cf"), d.filePath(QStringLiteral("a.zip")),
                        QStringLiteral("top.txt"), QStringLiteral("docs/sub/x.txt")},
                       d.filePath(QStringLiteral("src"))));
        const archivefs::Listing l = archivefs::list(d.filePath(QStringLiteral("a.zip")));
        QCOMPARE(l.error, QString());
        QCOMPARE(paths(l.entries), QStringList({"docs/", "docs/sub/", "docs/sub/x.txt", "top.txt"}));
        QCOMPARE(paths(archivefs::childrenOf(l.entries, {})), QStringList({"docs/", "top.txt"}));
        const QList<archivefs::Entry> sub = archivefs::childrenOf(l.entries, QStringLiteral("docs/sub"));
        QCOMPARE(sub.size(), 1);
        QCOMPARE(sub[0].size, 5);
        QVERIFY(sub[0].modified.isValid());
        QVERIFY(archivefs::childrenOf(l.entries, QStringLiteral("nothere")).isEmpty());
    }

    void leavesOutPathsThatClimbOut()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("top.txt")));
        touch(d.filePath(QStringLiteral("ok.txt")));
        QVERIFY(bsdtar({QStringLiteral("-P"), QStringLiteral("-s"), QStringLiteral(",^top,../evil,"), QStringLiteral("-cf"),
                        QStringLiteral("evil.tar"), QStringLiteral("top.txt"), QStringLiteral("ok.txt")},
                       d.path()));
        const archivefs::Listing l = archivefs::list(d.filePath(QStringLiteral("evil.tar")));
        QCOMPARE(paths(l.entries), QStringList({"ok.txt"}));
    }

    void notAnArchive()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("x.zip")), "not a zip at all");
        QVERIFY(!archivefs::list(d.filePath(QStringLiteral("x.zip"))).error.isEmpty());
        QVERIFY(!archivefs::list(d.filePath(QStringLiteral("gone.zip"))).error.isEmpty());
    }

    void marksLockedEntries()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("secret.txt")));
        QVERIFY(bsdtar({QStringLiteral("--format"), QStringLiteral("zip"), QStringLiteral("--options"),
                        QStringLiteral("zip:encryption=zipcrypt"), QStringLiteral("--passphrase"), QStringLiteral("pw"),
                        QStringLiteral("-cf"), QStringLiteral("locked.zip"), QStringLiteral("secret.txt")},
                       d.path()));
        const archivefs::Listing l = archivefs::list(d.filePath(QStringLiteral("locked.zip")));
        QCOMPARE(l.entries.size(), 1);
        QVERIFY(l.entries[0].encrypted);
    }

    void folderModelShowsOne()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("src/docs/a.txt")));
        touch(d.filePath(QStringLiteral("src/b.png")));
        QVERIFY(bsdtar({QStringLiteral("-czf"), d.filePath(QStringLiteral("t.tar.gz")), QStringLiteral("docs"), QStringLiteral("b.png")},
                       d.filePath(QStringLiteral("src"))));
        const QString top = archivefs::address(d.filePath(QStringLiteral("t.tar.gz")));
        FolderModel m;
        m.setFolder(top);
        QTRY_VERIFY(!m.loading());
        QCOMPARE(m.error(), QString());
        QCOMPARE(m.count(), 2);
        QVERIFY(!m.writable());
        const QVariantMap docs = m.get(0);
        QCOMPARE(docs.value(QStringLiteral("name")).toString(), QStringLiteral("docs"));
        QCOMPARE(docs.value(QStringLiteral("path")).toString(), top + QStringLiteral("//docs"));
        QVERIFY(docs.value(QStringLiteral("isDir")).toBool());
        QCOMPARE(m.get(1).value(QStringLiteral("mime")).toString(), QStringLiteral("image/png"));

        m.setFolder(top + QStringLiteral("//docs"));
        QTRY_VERIFY(!m.loading());
        QCOMPARE(m.count(), 1);
        QCOMPARE(m.get(0).value(QStringLiteral("path")).toString(), top + QStringLiteral("//docs/a.txt"));

        m.setFolder(top + QStringLiteral("//nothere"));
        QTRY_VERIFY(!m.loading());
        QVERIFY(!m.error().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstArchiveFs)
#include "tst_archivefs.moc"
