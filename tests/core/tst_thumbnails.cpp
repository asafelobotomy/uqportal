// Thumbnails: the shared freedesktop cache (names, sizes, Thumb::MTime), making them from
// pictures, remembering failures, and reading .thumbnailer files.
#include "thumbnails.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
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
};

QTEST_GUILESS_MAIN(TstThumbnails)
#include "tst_thumbnails.moc"
