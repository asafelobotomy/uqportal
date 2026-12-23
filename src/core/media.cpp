#include "media.h"

#include "thumbnails.h"

#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtEndian>

namespace uqportal::media {

namespace {

// A TIFF block (what EXIF is): numbers in its own byte order, every read checked against its end.
struct Tiff {
    QByteArray d;
    bool little = true;
    quint16 u16(qsizetype at) const
    {
        if (at < 0 || at + 2 > d.size())
            return 0;
        const auto *p = reinterpret_cast<const uchar *>(d.constData() + at);
        return little ? qFromLittleEndian<quint16>(p) : qFromBigEndian<quint16>(p);
    }
    quint32 u32(qsizetype at) const
    {
        if (at < 0 || at + 4 > d.size())
            return 0;
        const auto *p = reinterpret_cast<const uchar *>(d.constData() + at);
        return little ? qFromLittleEndian<quint32>(p) : qFromBigEndian<quint32>(p);
    }
    /// The text of entry `at` (type ASCII), or "".
    QString text(qsizetype at) const
    {
        const quint32 n = u32(at + 4);
        if (u16(at + 2) != 2 || n == 0 || n > 200)
            return {};
        const qsizetype from = n <= 4 ? at + 8 : qsizetype(u32(at + 8));
        if (from < 0 || from + qsizetype(n) > d.size())
            return {};
        return QString::fromLatin1(d.constData() + from, qsizetype(n)).section(QChar(u'\0'), 0, 0).trimmed();
    }
    /// The entry with `tag` in the directory at `dir`, or -1.
    qsizetype find(qsizetype dir, quint16 tag) const
    {
        const int n = u16(dir);
        for (int i = 0; i < n && i < 200; ++i)
            if (u16(dir + 2 + 12 * i) == tag)
                return dir + 2 + 12 * i;
        return -1;
    }
};

QString tag(const QJsonObject &o, const char *key)
{
    const QJsonObject tags = o.value(QLatin1String("tags")).toObject();
    for (auto it = tags.begin(); it != tags.end(); ++it)
        if (it.key().compare(QLatin1String(key), Qt::CaseInsensitive) == 0)
            return it.value().toString().trimmed();
    return {};
}

QVariantMap line(const QString &label, const QString &value)
{
    return {{QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
}

QString sizeText(int w, int h) { return QStringLiteral("%1 × %2").arg(w).arg(h); }

} // namespace

QVariantMap exif(const QByteArray &head)
{
    QVariantMap out{{QStringLiteral("camera"), QString()}, {QStringLiteral("taken"), QString()}};
    const qsizetype at = head.indexOf(QByteArrayLiteral("Exif\0\0"));
    if (!head.startsWith(QByteArrayLiteral("\xFF\xD8")) || at < 0)
        return out;
    Tiff t{head.mid(at + 6)};
    if (t.d.startsWith("MM"))
        t.little = false;
    else if (!t.d.startsWith("II"))
        return out;
    const qsizetype ifd0 = t.u32(4);
    const QString make = t.find(ifd0, 0x010F) >= 0 ? t.text(t.find(ifd0, 0x010F)) : QString();
    QString model = t.find(ifd0, 0x0110) >= 0 ? t.text(t.find(ifd0, 0x0110)) : QString();
    // "Canon" + "Canon EOS 80D" is said once.
    if (!make.isEmpty() && !model.startsWith(make.section(QLatin1Char(' '), 0, 0), Qt::CaseInsensitive))
        model = (make + QLatin1Char(' ') + model).trimmed();
    out[QStringLiteral("camera")] = model;
    const qsizetype sub = t.find(ifd0, 0x8769);
    const qsizetype when = sub >= 0 ? t.find(t.u32(sub + 8), 0x9003) : -1;
    QString taken = when >= 0 ? t.text(when) : QString();
    if (taken.isEmpty() && t.find(ifd0, 0x0132) >= 0)
        taken = t.text(t.find(ifd0, 0x0132));
    // "2026:03:09 14:05:33" → "2026-03-09 14:05"
    if (taken.size() >= 16 && taken[4] == QLatin1Char(':') && taken[7] == QLatin1Char(':'))
        out[QStringLiteral("taken")] = taken.left(4) + QLatin1Char('-') + taken.mid(5, 2) + QLatin1Char('-') + taken.mid(8, 8);
    return out;
}

QVariantMap parseProbe(const QByteArray &json)
{
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject format = root.value(QLatin1String("format")).toObject();
    QVariantMap out;
    const double seconds = format.value(QLatin1String("duration")).toString().toDouble();
    if (seconds > 0)
        out[QStringLiteral("seconds")] = seconds;
    for (const char *key : {"title", "artist", "album"}) {
        const QString v = tag(format, key);
        if (!v.isEmpty())
            out[QLatin1String(key)] = v;
    }
    for (const QJsonValue &sv : root.value(QLatin1String("streams")).toArray()) {
        const QJsonObject s = sv.toObject();
        const QString kind = s.value(QLatin1String("codec_type")).toString();
        const QString codec = s.value(QLatin1String("codec_name")).toString();
        // A song's cover is a "video" stream of one picture: not a film.
        const bool cover = s.value(QLatin1String("disposition")).toObject().value(QLatin1String("attached_pic")).toInt() == 1;
        if (kind == QLatin1String("video") && !cover && !out.contains(QStringLiteral("video"))) {
            out[QStringLiteral("video")] = codec;
            out[QStringLiteral("width")] = s.value(QLatin1String("width")).toInt();
            out[QStringLiteral("height")] = s.value(QLatin1String("height")).toInt();
        } else if (kind == QLatin1String("audio") && !out.contains(QStringLiteral("audio"))) {
            out[QStringLiteral("audio")] = codec;
            for (const char *key : {"title", "artist", "album"}) // Ogg keeps its tags on the stream
                if (!out.contains(QLatin1String(key)) && !tag(s, key).isEmpty())
                    out[QLatin1String(key)] = tag(s, key);
        }
    }
    return out;
}

QVariantMap parsePdfInfo(const QString &text)
{
    QVariantMap out;
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        const qsizetype colon = l.indexOf(QLatin1Char(':'));
        const QString key = l.left(colon).trimmed(), value = colon > 0 ? l.mid(colon + 1).trimmed() : QString();
        if (key == QLatin1String("Pages") && value.toInt() > 0)
            out[QStringLiteral("pages")] = value.toInt();
        else if ((key == QLatin1String("Title") || key == QLatin1String("Author")) && !value.isEmpty())
            out[key.toLower()] = value;
    }
    return out;
}

QString lengthText(double seconds)
{
    const int s = int(seconds + 0.5);
    const QString tail = QStringLiteral("%1:%2").arg(s / 60 % 60, s >= 3600 ? 2 : 1, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
    return s >= 3600 ? QString::number(s / 3600) + QLatin1Char(':') + tail : tail;
}

QVariantList facts(const QString &path, const QString &mime)
{
    QVariantList out;
    if (!QFileInfo(path).isFile()) // never a FIFO or a device
        return out;
    QVariantMap raw;
    if (mime.startsWith(QLatin1String("image/"))) {
        QImageReader r(path);
        const QSize size = r.canRead() ? r.size() : QSize();
        if (size.isValid())
            out << line(QStringLiteral("Picture size"), sizeText(size.width(), size.height()));
        QFile f(path);
        const QVariantMap e = f.open(QIODevice::ReadOnly) ? exif(f.read(256 * 1024)) : QVariantMap();
        if (!e.value(QStringLiteral("taken")).toString().isEmpty())
            out << line(QStringLiteral("Taken"), e.value(QStringLiteral("taken")).toString());
        if (!e.value(QStringLiteral("camera")).toString().isEmpty())
            out << line(QStringLiteral("Camera"), e.value(QStringLiteral("camera")).toString());
    } else if (mime.startsWith(QLatin1String("video/")) || mime.startsWith(QLatin1String("audio/"))) {
        const auto json = thumbs::runTool({QStringLiteral("ffprobe"), QStringLiteral("-v"), QStringLiteral("quiet"),
                                           QStringLiteral("-print_format"), QStringLiteral("json"), QStringLiteral("-show_format"),
                                           QStringLiteral("-show_streams"), path}, path);
        const QVariantMap p = json ? parseProbe(*json) : QVariantMap();
        if (p.contains(QStringLiteral("seconds"))) {
            out << line(QStringLiteral("Length"), lengthText(p.value(QStringLiteral("seconds")).toDouble()));
            raw[QStringLiteral("seconds")] = p.value(QStringLiteral("seconds"));
        }
        if (p.value(QStringLiteral("width")).toInt() > 0)
            out << line(QStringLiteral("Picture size"), sizeText(p.value(QStringLiteral("width")).toInt(), p.value(QStringLiteral("height")).toInt()));
        for (const auto &[key, label] : {std::pair{"title", "Title"}, {"artist", "Artist"}, {"album", "Album"}, {"video", "Video"}, {"audio", "Sound"}})
            if (p.contains(QLatin1String(key)))
                out << line(QLatin1String(label), p.value(QLatin1String(key)).toString());
    } else if (mime == QLatin1String("application/pdf")) {
        const auto text = thumbs::runTool({QStringLiteral("pdfinfo"), path}, path);
        const QVariantMap p = text ? parsePdfInfo(QString::fromUtf8(*text)) : QVariantMap();
        if (p.contains(QStringLiteral("pages"))) {
            out << line(QStringLiteral("Pages"), QString::number(p.value(QStringLiteral("pages")).toInt()));
            raw[QStringLiteral("pages")] = p.value(QStringLiteral("pages"));
        }
        for (const auto &[key, label] : {std::pair{"title", "Title"}, {"author", "Author"}})
            if (p.contains(QLatin1String(key)))
                out << line(QLatin1String(label), p.value(QLatin1String(key)).toString());
    }
    if (!raw.isEmpty())
        out << QVariantMap{{QStringLiteral("raw"), raw}};
    return out;
}

QImage pdfPage(const QString &path, int page, int px)
{
    QTemporaryDir tmp;
    if (!tmp.isValid() || page < 1 || !QFileInfo(path).isFile())
        return {};
    const QString n = QString::number(page);
    const auto done = thumbs::runTool({QStringLiteral("pdftoppm"), QStringLiteral("-png"), QStringLiteral("-singlefile"),
                                       QStringLiteral("-f"), n, QStringLiteral("-l"), n, QStringLiteral("-scale-to"),
                                       QString::number(qBound(128, px, 2400)), path, tmp.filePath(QStringLiteral("page"))},
                                      path, tmp.path(), 20000);
    return done ? QImage(tmp.filePath(QStringLiteral("page.png"))) : QImage();
}

} // namespace uqportal::media
