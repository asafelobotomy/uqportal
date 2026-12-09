// Thumbnails: the shared freedesktop cache (names, sizes, Thumb::MTime), making them from
// pictures, remembering failures, and reading .thumbnailer files.
#include "thumbnails.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstThumbnails : public QObject {
    Q_OBJECT
    QTemporaryDir cache, files;

private slots:
    void initTestCase() { qputenv("XDG_CACHE_HOME", cache.path().toUtf8()); }

    void names()
    {
        QCOMPARE(thumbs::sizeDir("/c", 96), QString("/c/normal"));
        QCOMPARE(thumbs::sizeDir("/c", 256), QString("/c/large"));
        QCOMPARE(thumbs::sizeDir("/c", 400), QString("/c/x-large"));
        // The standard's own example: MD5 of the URI, spaces percent-encoded.
        const QByteArray md5 = QCryptographicHash::hash("file:///home/u/my%20photo.png", QCryptographicHash::Md5).toHex();
        QCOMPARE(thumbs::cachePath("/c", "/home/u/my photo.png", 128), QString("/c/normal/") + md5 + ".png");
        QCOMPARE(thumbs::cacheRoot(), cache.path() + "/thumbnails");
    }

    void parseFile()
    {
        const auto t = thumbs::parseThumbnailer("[Thumbnailer Entry]\nTryExec=ffmpegthumbnailer\n"
                                                "Exec=ffmpegthumbnailer -i %i -o %o -s %s -f\n"
                                                "MimeType=video/mp4;video/webm;\n[Other]\nExec=nope\n");
        QCOMPARE(t.exec, QString("ffmpegthumbnailer -i %i -o %o -s %s -f"));
        QCOMPARE(t.mimes, QStringList({"video/mp4", "video/webm"}));
    }

    void fromPicture()
    {
        const QString pic = files.path() + "/wide photo.png";
        QImage img(600, 300, QImage::Format_RGB32);
        img.fill(Qt::red);
        QVERIFY(img.save(pic));
        QVERIFY(thumbs::canThumb("image/png"));
        const QImage t = thumbs::get(pic, "image/png", 128);
        QCOMPARE(t.size(), QSize(128, 64));
        const QString cached = thumbs::cachePath(thumbs::cacheRoot(), pic, 128);
        const QImage r(cached);
        QCOMPARE(r.text("Thumb::MTime"), QString::number(QFileInfo(pic).lastModified().toSecsSinceEpoch()));
        QVERIFY(r.text("Thumb::URI").startsWith("file://"));
        QCOMPARE(QFile::permissions(cached) & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());

        // The cache is used: paint it blue and ask again.
        QImage blue = r;
        blue.fill(Qt::blue);
        blue.setText("Thumb::MTime", QString::number(QFileInfo(pic).lastModified().toSecsSinceEpoch()));
        QVERIFY(blue.save(cached));
        QCOMPARE(thumbs::get(pic, "image/png", 128).pixelColor(1, 1), QColor(Qt::blue));
        // Smaller asks are scaled from it.
        QCOMPARE(thumbs::get(pic, "image/png", 64).size(), QSize(64, 32));
        // The large tier is its own file.
        QCOMPARE(thumbs::get(pic, "image/png", 256).size(), QSize(256, 128));
        QVERIFY(QFile::exists(thumbs::cachePath(thumbs::cacheRoot(), pic, 256)));
    }

    void failureRemembered()
    {
        const QString bad = files.path() + "/broken.png";
        QFile f(bad);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not a png");
        f.close();
        QVERIFY(thumbs::get(bad, "image/png", 128).isNull());
        QVERIFY(QDir(thumbs::cacheRoot() + "/fail/uqportal-1.0").entryList(QDir::Files).size() == 1);
        QVERIFY(thumbs::get(bad, "image/png", 128).isNull());
    }

    void notOfThumbnails()
    {
        const QString inCache = thumbs::cacheRoot() + "/normal/x.png";
        QVERIFY(thumbs::get(inCache, "image/png", 128).isNull());
        QVERIFY(thumbs::get(files.path(), "inode/directory", 128).isNull());
        QVERIFY(!thumbs::canThumb("application/x-nothing-reads-this"));
    }

    void nothingWrittenForTheTrash()
    {
        // A picture in the trash is shown but not cached.
        qputenv("XDG_DATA_HOME", files.filePath("data").toUtf8());
        const QString trashed = files.filePath("data/Trash/files/secret.png");
        QVERIFY(QDir().mkpath(QFileInfo(trashed).absolutePath()));
        QImage img(300, 200, QImage::Format_RGB32);
        img.fill(Qt::red);
        QVERIFY(img.save(trashed));
        QVERIFY(thumbs::leavesNoTrace(trashed, thumbs::cacheRoot()));
        QVERIFY(!thumbs::get(trashed, "image/png", 128).isNull());
        QVERIFY(!QFile::exists(thumbs::cachePath(thumbs::cacheRoot(), trashed, 128)));
        QVERIFY(!thumbs::leavesNoTrace(files.filePath("pic.png"), thumbs::cacheRoot()));
    }

    void sandboxArgs()
    {
        const QStringList cmd = {"thumb", "-i", "/home/u/a b.mp4"};
        QCOMPARE(thumbs::sandboxed(cmd, "/home/u/a b.mp4", "/tmp/x", "", "/home/u"), cmd);
        const QStringList b = thumbs::sandboxed(cmd, "/home/u/a b.mp4", "/tmp/x", "/usr/bin/bwrap", "/home/u");
        QCOMPARE(b.first(), QString("/usr/bin/bwrap"));
        QCOMPARE(b.mid(b.indexOf("--") + 1), cmd);
        // The home folder is hidden before the file is let back in, and only the output is writable.
        QVERIFY(b.indexOf("/home/u") < b.indexOf("/home/u/a b.mp4"));
        QCOMPARE(b.count("--bind"), 1);
        QVERIFY(b.contains("--unshare-all"));
    }

    void sandboxHidesTheRest()
    {
        const QString bwrap = QStandardPaths::findExecutable("bwrap");
        if (bwrap.isEmpty())
            QSKIP("no bubblewrap here");
        QTemporaryDir home, out;
        const QString file = home.filePath("video.mp4"), other = home.filePath("other.txt");
        for (const QString &f : {file, other}) {
            QFile w(f);
            QVERIFY(w.open(QIODevice::WriteOnly));
            w.write("data");
        }
        const QString script = QString("cat '%1' > '%2/t' && ! cat '%3' 2>/dev/null && touch '%4/x'")
                                   .arg(file, out.path(), other, home.path());
        QStringList args = thumbs::sandboxed({"sh", "-c", script}, file, out.path(), bwrap, home.path());
        QProcess p;
        p.start(args.takeFirst(), args);
        QVERIFY(p.waitForFinished(10000));
        if (p.exitCode() != 0 && !QFile::exists(out.filePath("t")))
            QSKIP("bubblewrap can't run here");
        QCOMPARE(p.exitCode(), 0);
        QVERIFY(QFile::exists(out.filePath("t")));
        QVERIFY(!QFile::exists(home.filePath("x"))); // written to a throwaway home, not the real one
    }
};

QTEST_GUILESS_MAIN(TstThumbnails)
#include "tst_thumbnails.moc"
