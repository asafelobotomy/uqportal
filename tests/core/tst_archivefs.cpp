// The inside of an archive as folders: addresses, listings with the folders the archive only
// implies, hostile paths left out, the folder model showing one, and taking things out of it.
#include "archivefs.h"
#include "foldermodel.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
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

    void unpacksWhatIsPicked()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("src/docs/sub/x.txt")), "hello");
        touch(d.filePath(QStringLiteral("src/run.sh")), "#!/bin/sh\n");
        QFile::setPermissions(d.filePath(QStringLiteral("src/run.sh")), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        touch(d.filePath(QStringLiteral("src/top.txt")), "top");
        QVERIFY(bsdtar({QStringLiteral("--format"), QStringLiteral("zip"), QStringLiteral("-cf"), d.filePath(QStringLiteral("a.zip")),
                        QStringLiteral("top.txt"), QStringLiteral("run.sh"), QStringLiteral("docs")},
                       d.filePath(QStringLiteral("src"))));
        const QString zip = d.filePath(QStringLiteral("a.zip"));
        const QString out = d.filePath(QStringLiteral("out"));
        QDir().mkpath(out);
        touch(out + QStringLiteral("/top.txt"), "mine");

        // A folder deep inside comes out under its own name; a taken name gets a free one.
        transfer::Result r = archivefs::unpack(zip, {QStringLiteral("docs/sub"), QStringLiteral("top.txt")}, out);
        QCOMPARE(r.error, QString());
        QCOMPARE(r.steps.size(), 2);
        QFile x(out + QStringLiteral("/sub/x.txt"));
        QVERIFY(x.open(QIODevice::ReadOnly));
        QCOMPARE(x.readAll(), QByteArray("hello"));
        QFile mine(out + QStringLiteral("/top.txt"));
        QVERIFY(mine.open(QIODevice::ReadOnly));
        QCOMPARE(mine.readAll(), QByteArray("mine"));
        QVERIFY(QFileInfo::exists(out + QStringLiteral("/top (copy).txt")));
        QVERIFY(QDir(out).entryList(QDir::Hidden | QDir::AllEntries | QDir::NoDotAndDotDot).filter(QStringLiteral("uqpart")).isEmpty());

        // The executable bit comes along.
        r = archivefs::unpack(zip, {QStringLiteral("run.sh")}, out);
        QCOMPARE(r.error, QString());
        QVERIFY(QFileInfo(out + QStringLiteral("/run.sh")).isExecutable());

        // All of it into a folder that isn't there yet: it is made, and the things go right in it.
        const QString fresh = d.filePath(QStringLiteral("new/place"));
        r = archivefs::unpack(zip, {}, fresh);
        QCOMPARE(r.error, QString());
        QCOMPARE(r.steps.size(), 1);
        QCOMPARE(r.steps.first().to, fresh);
        QVERIFY(QFileInfo::exists(fresh + QStringLiteral("/docs/sub/x.txt")));
        QVERIFY(QFileInfo::exists(fresh + QStringLiteral("/top.txt")));

        QVERIFY(!archivefs::unpack(zip, {QStringLiteral("nothere")}, out).error.isEmpty());
        QVERIFY(!archivefs::unpack(zip, {QStringLiteral("../x")}, out).error.isEmpty());
    }

    void neverWritesThroughALink()
    {
        QTemporaryDir d;
        const QString src = d.filePath(QStringLiteral("src"));
        QDir().mkpath(src);
        QDir().mkpath(d.filePath(QStringLiteral("outside")));
        // "link" points out of the folder, then "link/evil.txt" would land through it.
        QVERIFY(QFile::link(d.filePath(QStringLiteral("outside")), src + QStringLiteral("/link")));
        touch(d.filePath(QStringLiteral("evil.txt")), "evil");
        QVERIFY(bsdtar({QStringLiteral("-cf"), d.filePath(QStringLiteral("bad.tar")), QStringLiteral("-s"),
                        QStringLiteral(",^evil.txt,link/evil.txt,"), QStringLiteral("-C"), src, QStringLiteral("link"),
                        QStringLiteral("-C"), d.path(), QStringLiteral("evil.txt")},
                       d.path()));
        const QString dest = d.filePath(QStringLiteral("dest"));
        QDir().mkpath(dest);
        const transfer::Result r = archivefs::unpack(d.filePath(QStringLiteral("bad.tar")), {}, dest);
        QVERIFY(!r.error.isEmpty());
        QVERIFY2(!QFileInfo::exists(d.filePath(QStringLiteral("outside/evil.txt"))), "a file was written through a link");
        QCOMPARE(QDir(dest).entryList(QDir::Hidden | QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System), QStringList());
    }

    void passwords()
    {
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("secret.txt")), "hush");
        QVERIFY(bsdtar({QStringLiteral("--format"), QStringLiteral("zip"), QStringLiteral("--options"),
                        QStringLiteral("zip:encryption=aes256"), QStringLiteral("--passphrase"), QStringLiteral("right one"),
                        QStringLiteral("-cf"), QStringLiteral("locked.zip"), QStringLiteral("secret.txt")},
                       d.path()));
        const QString zip = d.filePath(QStringLiteral("locked.zip"));
        const QString out = d.filePath(QStringLiteral("out"));
        bool locked = false;
        QVERIFY(!archivefs::unpack(zip, {}, out, {}, &locked).error.isEmpty());
        QVERIFY(locked);
        QVERIFY(!QFileInfo::exists(out));
        QVERIFY(!archivefs::hasPassword(zip));

        archivefs::setPassword(zip, QStringLiteral("wrong"));
        locked = false;
        QVERIFY(!archivefs::unpack(zip, {}, out, {}, &locked).error.isEmpty());
        QVERIFY(locked);
        QVERIFY(archivefs::hasPassword(zip));

        archivefs::setPassword(zip, QStringLiteral("right one"));
        locked = false;
        const transfer::Result r = archivefs::unpack(zip, {QStringLiteral("secret.txt")}, out, {}, &locked);
        QCOMPARE(r.error, QString());
        QVERIFY(!locked);
        QFile f(out + QStringLiteral("/secret.txt"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("hush"));
    }

    void sevenZipPasswordsSayWhatToDo()
    {
        // libarchive decrypts zip only: a 7z with a password is not "locked" (asking again would
        // never open it); it says to use 7-Zip or Ark instead.
        const QString sevenZip = QStandardPaths::findExecutable(QStringLiteral("7z"));
        if (sevenZip.isEmpty())
            QSKIP("7z isn't installed");
        QTemporaryDir d;
        touch(d.filePath(QStringLiteral("hidden.txt")), "x");
        QProcess p;
        p.setWorkingDirectory(d.path());
        p.start(sevenZip, {QStringLiteral("a"), QStringLiteral("-mhe=on"), QStringLiteral("-pseven"), QStringLiteral("n.7z"), QStringLiteral("hidden.txt")});
        QVERIFY(p.waitForFinished(20000) && p.exitCode() == 0);
        const archivefs::Listing names = archivefs::list(d.filePath(QStringLiteral("n.7z")));
        QVERIFY(!names.locked);
        QVERIFY2(names.error.contains(QStringLiteral("7-Zip or Ark")), qPrintable(names.error));

        p.start(sevenZip, {QStringLiteral("a"), QStringLiteral("-pseven"), QStringLiteral("c.7z"), QStringLiteral("hidden.txt")});
        QVERIFY(p.waitForFinished(20000) && p.exitCode() == 0);
        const QString contents = d.filePath(QStringLiteral("c.7z"));
        archivefs::setPassword(contents, QStringLiteral("seven"));
        bool locked = false;
        const transfer::Result r = archivefs::unpack(contents, {}, d.filePath(QStringLiteral("out")), {}, &locked);
        QVERIFY(!locked);
        QVERIFY2(r.error.contains(QStringLiteral("7-Zip or Ark")), qPrintable(r.error));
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
