// Look and know: what pictures, films, songs and PDFs say about themselves, a folder's own
// icon, which files Run applies to, and the menu_hide setting.
#include "config.h"
#include "folderloader.h"
#include "folderlook.h"
#include "media.h"
#include "opener.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using namespace uqportal;

namespace {
// A JPEG start with an EXIF block: Make, Model, and DateTimeOriginal in the Exif directory.
QByteArray jpegWithExif(bool little)
{
    const auto u16 = [&](quint16 v) { QByteArray b(2, 0); little ? qToLittleEndian(v, b.data()) : qToBigEndian(v, b.data()); return b; };
    const auto u32 = [&](quint32 v) { QByteArray b(4, 0); little ? qToLittleEndian(v, b.data()) : qToBigEndian(v, b.data()); return b; };
    const QByteArray make("Canon\0", 6), model("Canon EOS 80D\0", 14), when("2026:03:09 14:05:33\0", 20);
    // Header 8, IFD0: 2 + 3*12 + 4 = 42 → data from 50; Exif IFD after the strings.
    const quint32 makeAt = 50, modelAt = makeAt + 6, exifAt = modelAt + 14, whenAt = exifAt + 2 + 12 + 4;
    QByteArray t = (little ? QByteArray("II") : QByteArray("MM")) + u16(42) + u32(8);
    t += u16(3);
    t += u16(0x010F) + u16(2) + u32(6) + u32(makeAt);
    t += u16(0x0110) + u16(2) + u32(14) + u32(modelAt);
    t += u16(0x8769) + u16(4) + u32(1) + u32(exifAt);
    t += u32(0) + make + model;
    t += u16(1) + u16(0x9003) + u16(2) + u32(20) + u32(whenAt) + u32(0) + when;
    return QByteArray("\xFF\xD8\xFF\xE1\x00\x00", 6) + QByteArray("Exif\0\0", 6) + t;
}
void write(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}
} // namespace

class TstLooking : public QObject {
    Q_OBJECT
private slots:
    void exifSaysWhenAndWithWhat()
    {
        for (const bool little : {true, false}) {
            const QVariantMap e = media::exif(jpegWithExif(little));
            QCOMPARE(e.value("camera").toString(), QString("Canon EOS 80D"));
            QCOMPARE(e.value("taken").toString(), QString("2026-03-09 14:05"));
        }
        // Not a JPEG, cut short, or pointing outside itself: no facts, no crash.
        QCOMPARE(media::exif("PNG nothing").value("taken").toString(), QString());
        QByteArray cut = jpegWithExif(true);
        for (int n = cut.size(); n > 0; n -= 3)
            media::exif(cut.left(n));
        QByteArray wild = jpegWithExif(true);
        wild.replace(16, 4, QByteArray("\xF0\xFF\xFF\x7F", 4));
        QCOMPARE(media::exif(wild).value("camera").toString(), QString());
    }

    void probeAndPdfInfo()
    {
        const QVariantMap v = media::parseProbe(R"({"streams":[
            {"codec_type":"video","codec_name":"h264","width":1920,"height":1080,"disposition":{"attached_pic":0}},
            {"codec_type":"audio","codec_name":"aac"}],
            "format":{"duration":"187.4","tags":{"TITLE":"Holiday"}}})");
        QCOMPARE(v.value("video").toString(), QString("h264"));
        QCOMPARE(v.value("width").toInt(), 1920);
        QCOMPARE(v.value("audio").toString(), QString("aac"));
        QCOMPARE(v.value("title").toString(), QString("Holiday"));
        QCOMPARE(media::lengthText(v.value("seconds").toDouble()), QString("3:07"));
        // A song with a cover is not a film; Ogg's tags sit on the stream.
        const QVariantMap s = media::parseProbe(R"({"streams":[
            {"codec_type":"video","codec_name":"mjpeg","width":500,"height":500,"disposition":{"attached_pic":1}},
            {"codec_type":"audio","codec_name":"vorbis","tags":{"artist":"Someone","album":"Songs"}}],
            "format":{"duration":"3765"}})");
        QVERIFY(!s.contains("video"));
        QCOMPARE(s.value("artist").toString(), QString("Someone"));
        QCOMPARE(media::lengthText(3765), QString("1:02:45"));
        QVERIFY(media::parseProbe("not json").isEmpty());
        const QVariantMap p = media::parsePdfInfo("Title:          Annual report\nAuthor:         A. Writer\nPages:          12\nEncrypted: no\n");
        QCOMPARE(p.value("pages").toInt(), 12);
        QCOMPARE(p.value("title").toString(), QString("Annual report"));
        QCOMPARE(p.value("author").toString(), QString("A. Writer"));
    }

    void pictureFacts()
    {
        QTemporaryDir d;
        QImage(64, 48, QImage::Format_RGB32).save(d.filePath("p.png"));
        const QVariantList f = media::facts(d.filePath("p.png"), "image/png");
        QCOMPARE(f.size(), 1);
        QCOMPARE(f.first().toMap().value("value").toString(), QString("64 × 48"));
        QVERIFY(media::facts(d.filePath("missing.png"), "image/png").isEmpty());
        QVERIFY(media::facts(d.filePath("p.png"), "text/plain").isEmpty());
    }

    void foldersKeepTheirLook()
    {
        QCOMPARE(folderlook::iconIn("[Desktop Entry]\nIcon=folder-red\n"), QString("folder-red"));
        QCOMPARE(folderlook::iconIn("[Other]\nIcon=folder-red\n"), QString());
        // Never a path to a picture, whatever the file says.
        QCOMPARE(folderlook::iconIn("[Desktop Entry]\nIcon=/home/x/secret.png\n"), QString());
        QCOMPARE(folderlook::withIcon("", "folder-blue"), QString("[Desktop Entry]\nIcon=folder-blue\n"));
        QCOMPARE(folderlook::withIcon("[Desktop Entry]\nIcon=folder-red\n[Dolphin]\nViewMode=1\n", "folder-blue"),
                 QString("[Desktop Entry]\nIcon=folder-blue\n[Dolphin]\nViewMode=1\n"));
        QCOMPARE(folderlook::withIcon("[Dolphin]\nViewMode=1\n", "folder-blue"), QString("[Dolphin]\nViewMode=1\n[Desktop Entry]\nIcon=folder-blue\n"));
        QCOMPARE(folderlook::withIcon("[Desktop Entry]\nIcon=folder-red\n[Dolphin]\nViewMode=1\n", ""),
                 QString("[Desktop Entry]\n[Dolphin]\nViewMode=1\n"));
        QCOMPARE(folderlook::withIcon("[Desktop Entry]\nIcon=folder-red\n", ""), QString());

        QTemporaryDir d;
        QDir(d.path()).mkdir("Trips");
        const QString trips = d.filePath("Trips");
        QCOMPARE(folderlook::setIcon(trips, "folder-green"), QString());
        QCOMPARE(folderlook::iconOf(trips), QString("folder-green"));
        // The list shows it (where it counts what folders hold), and counts the file itself.
        QCOMPARE(readItem(QFileInfo(trips), false, true).icon, QString("folder-green"));
        QCOMPARE(readItem(QFileInfo(trips), false, false).icon, QString("folder"));
        QVERIFY(!folderlook::setIcon(trips, "../../etc/passwd").isEmpty());
        QCOMPARE(folderlook::setIcon(trips, ""), QString());
        QVERIFY(!QFile::exists(trips + "/.directory"));
    }

    void whatRuns()
    {
        const int run = 0x1000 | 0x4000; // owner may read and run
        QVERIFY(folderlook::isProgram("application/x-shellscript", run));
        QVERIFY(folderlook::isProgram("application/x-executable", run));
        QVERIFY(folderlook::isProgram("text/x-python", run));
        QVERIFY(!folderlook::isProgram("application/x-shellscript", 0x4000));
        // On a FAT drive everything has the run bit: a picture still isn't a program.
        QVERIFY(!folderlook::isProgram("image/jpeg", run));

        QTemporaryDir d;
        write(d.filePath("hello.sh"), "#!/bin/sh\ntouch \"$(dirname \"$0\")/ran\"\n");
        Opener opener;
        QVERIFY(!opener.runFile(d.filePath("hello.sh"), false)); // no run bit yet
        QFile::setPermissions(d.filePath("hello.sh"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(opener.runFile(d.filePath("hello.sh"), false));
        QTRY_VERIFY(QFile::exists(d.filePath("ran")));
        QVERIFY(!opener.runFile(d.path(), false));
    }

    void menuHideIsAListOfNames()
    {
        QString err;
        QCOMPARE(config::withValue("", "menu_hide", "star,copy_path", &err), QString("menu_hide = star,copy_path\n"));
        QVERIFY(err.isEmpty());
        config::withValue("", "menu_hide", "star; rm -rf", &err);
        QVERIFY(err.contains("list of names"));
        QCOMPARE(config::parse("menu_hide = star,invert\n").value("menu_hide").toString(), QString("star,invert"));
        QCOMPARE(config::parse("menu_hide = Not Names!\n").value("menu_hide").toString(), QString());
        // The other settings still take only their own values.
        err.clear();
        config::withValue("", "sort", "sideways", &err);
        QVERIFY(!err.isEmpty());
    }
};

QTEST_MAIN(TstLooking)
#include "tst_looking.moc"
