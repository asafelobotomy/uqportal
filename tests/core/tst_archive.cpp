// Archives: unpack into the folder, pack into a new one, nothing overwritten, nothing left
// half-done, hostile archives kept inside, and all of it taken back by undo.
#include "archive.h"
#include "journal.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;
using transfer::Step;

namespace {
void touch(const QString &path, const QByteArray &data = "x")
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}
QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<unreadable>");
}
/// Every name in `dir`, hidden ones too: a part folder left behind would show here.
QStringList names(const QString &dir)
{
    return QDir(dir).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
}
bool bsdtar(const QStringList &args, const QString &in)
{
    QProcess p;
    p.setWorkingDirectory(in);
    p.start(QStringLiteral("bsdtar"), args);
    return p.waitForFinished(20000) && p.exitCode() == 0;
}
} // namespace

class TstArchive : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // The trash (undo of an unpacked folder) wants a data home that exists.
        QVERIFY(home.isValid());
        qputenv("XDG_DATA_HOME", (home.path() + QStringLiteral("/data")).toUtf8());
        QDir().mkpath(home.path() + QStringLiteral("/data"));
    }

    void namesThatAreArchives()
    {
        QVERIFY(archive::handles(QStringLiteral("/a/b.zip")));
        QVERIFY(archive::handles(QStringLiteral("/a/B.TAR.GZ")));
        QVERIFY(archive::handles(QStringLiteral("x.7z")));
        QVERIFY(!archive::handles(QStringLiteral("notes.txt")));
        QVERIFY(!archive::handles(QStringLiteral(".zip"))); // a dot file, not an archive
        QCOMPARE(archive::stem(QStringLiteral("photos.tar.gz")), QStringLiteral("photos"));
        QCOMPARE(archive::stem(QStringLiteral("v1.2.zip")), QStringLiteral("v1.2"));
        QCOMPARE(archive::stem(QStringLiteral("notes.txt")), QStringLiteral("notes.txt"));
    }

    void packThenUnpack_data()
    {
        QTest::addColumn<QString>("ext");
        for (const QString &f : archive::formats())
            QTest::newRow(qPrintable(f)) << f;
    }
    void packThenUnpack()
    {
        QFETCH(QString, ext);
        QTemporaryDir t;
        const QString d = t.path();
        touch(d + QStringLiteral("/a.txt"), "alpha");
        touch(d + QStringLiteral("/sub/b.txt"), "beta");
        touch(d + QStringLiteral("/-dash.txt"), "dash");
        const QString name = QStringLiteral("pack.") + ext;
        qint64 seen = 0;
        transfer::Hooks h;
        h.progress = [&seen](qint64 done, qint64, const QString &) { seen = done; };
        const auto packed = archive::pack({d + QStringLiteral("/a.txt"), d + QStringLiteral("/sub"), d + QStringLiteral("/-dash.txt")},
                                          d, name, h);
        QCOMPARE(packed.error, QString());
        QCOMPARE(packed.steps.size(), 1);
        QCOMPARE(packed.steps.first().to, d + QLatin1Char('/') + name);
        QVERIFY(seen >= 3);
        QCOMPARE(names(d), QStringList({QStringLiteral("-dash.txt"), QStringLiteral("a.txt"), name, QStringLiteral("sub")}));

        // Several things at the top: they come out together in a folder named after the archive.
        const auto out = archive::extract(d + QLatin1Char('/') + name, d);
        QCOMPARE(out.error, QString());
        QCOMPARE(out.steps.size(), 1);
        const QString got = d + QStringLiteral("/pack");
        QCOMPARE(out.steps.first().to, got);
        QCOMPARE(slurp(got + QStringLiteral("/a.txt")), QByteArray("alpha"));
        QCOMPARE(slurp(got + QStringLiteral("/sub/b.txt")), QByteArray("beta"));
        QCOMPARE(slurp(got + QStringLiteral("/-dash.txt")), QByteArray("dash"));
        QVERIFY(!names(d).join(QLatin1Char(' ')).contains(QStringLiteral("uqpart")));

        // Undo: the unpacked folder goes to the trash, the untouched archive just goes.
        QCOMPARE(journal::undo(out.steps), QString());
        QVERIFY(!QFileInfo::exists(got));
        QCOMPARE(journal::undo(packed.steps), QString());
        QVERIFY(!QFileInfo::exists(d + QLatin1Char('/') + name));
    }

    void oneThingAtTheTopComesOutAsItself()
    {
        QTemporaryDir t;
        const QString d = t.path();
        touch(d + QStringLiteral("/album/one.txt"), "1");
        QCOMPARE(archive::pack({d + QStringLiteral("/album")}, d, QStringLiteral("album.zip")).error, QString());
        // "album" is still here, so what comes out gets a free name and nothing is merged.
        const auto out = archive::extract(d + QStringLiteral("/album.zip"), d);
        QCOMPARE(out.error, QString());
        QCOMPARE(out.steps.first().to, d + QStringLiteral("/album (copy)"));
        QCOMPARE(slurp(d + QStringLiteral("/album (copy)/one.txt")), QByteArray("1"));
        QCOMPARE(names(d + QStringLiteral("/album")), QStringList({QStringLiteral("one.txt")}));
        // And an archive name that is taken isn't written over.
        const auto again = archive::pack({d + QStringLiteral("/album")}, d, QStringLiteral("album.zip"));
        QCOMPARE(again.steps.first().to, d + QStringLiteral("/album (copy).zip"));
    }

    void hostilePathsStayInside()
    {
        QTemporaryDir t;
        const QString d = t.path();
        QDir().mkpath(d + QStringLiteral("/in/deep"));
        touch(d + QStringLiteral("/in/escape.txt"), "out");
        // An archive that names "../escaped.txt" and an absolute path.
        QVERIFY(bsdtar({QStringLiteral("-cPf"), d + QStringLiteral("/bad.tar"), QStringLiteral("-s"),
                        QStringLiteral(",^escape,../../escaped,"), QStringLiteral("escape.txt")},
                       d + QStringLiteral("/in")));
        QDir().mkpath(d + QStringLiteral("/dest"));
        const auto out = archive::extract(d + QStringLiteral("/bad.tar"), d + QStringLiteral("/dest"));
        QVERIFY2(!QFileInfo::exists(d + QStringLiteral("/escaped.txt")), "a .. path got out of the folder");
        QVERIFY(!out.error.isEmpty());
        QCOMPARE(names(d + QStringLiteral("/dest")), QStringList());
    }

    void damagedAndLockedSayWhy()
    {
        QTemporaryDir t;
        const QString d = t.path();
        touch(d + QStringLiteral("/junk.zip"), "this is not a zip file at all");
        const auto junk = archive::extract(d + QStringLiteral("/junk.zip"), d);
        QVERIFY2(junk.error.contains(QStringLiteral("damaged")), qPrintable(junk.error));
        QCOMPARE(names(d), QStringList({QStringLiteral("junk.zip")}));

        touch(d + QStringLiteral("/secret.txt"), "hush");
        QVERIFY(bsdtar({QStringLiteral("-cf"), QStringLiteral("locked.zip"), QStringLiteral("--format"), QStringLiteral("zip"),
                        QStringLiteral("--options"), QStringLiteral("zip:encryption=aes256"), QStringLiteral("--passphrase"),
                        QStringLiteral("pw"), QStringLiteral("secret.txt")},
                       d));
        QFile::remove(d + QStringLiteral("/secret.txt"));
        const auto locked = archive::extract(d + QStringLiteral("/locked.zip"), d);
        QVERIFY2(locked.error.contains(QStringLiteral("password")), qPrintable(locked.error));
        QCOMPARE(names(d), QStringList({QStringLiteral("junk.zip"), QStringLiteral("locked.zip")}));
    }

    void cancelLeavesNothing()
    {
        QTemporaryDir t;
        const QString d = t.path();
        for (int i = 0; i < 300; ++i)
            touch(d + QStringLiteral("/many/f%1.txt").arg(i), QByteArray(2000, 'x'));
        QCOMPARE(archive::pack({d + QStringLiteral("/many")}, d, QStringLiteral("many.tar.gz")).error, QString());
        QDir(d + QStringLiteral("/many")).removeRecursively();
        transfer::Hooks h;
        h.cancelled = [] { return true; };
        const auto out = archive::extract(d + QStringLiteral("/many.tar.gz"), d, h);
        QVERIFY(out.cancelled);
        QCOMPARE(out.error, QString());
        QCOMPARE(names(d), QStringList({QStringLiteral("many.tar.gz")}));
        const auto packed = archive::pack({d + QStringLiteral("/many.tar.gz")}, d, QStringLiteral("again.zip"), h);
        QVERIFY(packed.cancelled);
        QCOMPARE(names(d), QStringList({QStringLiteral("many.tar.gz")}));
    }

private:
    QTemporaryDir home;
};

QTEST_GUILESS_MAIN(TstArchive)
#include "tst_archive.moc"
