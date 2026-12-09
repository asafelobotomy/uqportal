#include "thumbnails.h"
#include "execline.h"
#include "mounts.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

namespace uqportal::thumbs {

namespace {

constexpr qint64 kMaxPictureBytes = 64 * 1024 * 1024;
const char *const kFailDir = "fail/uqportal-1.0";

// Every thumbnailer installed, read once (they change only with packages).
const QList<Thumbnailer> &thumbnailers()
{
    static const QList<Thumbnailer> all = [] {
        QList<Thumbnailer> out;
        QStringList dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("thumbnailers"),
                                                     QStandardPaths::LocateDirectory);
        for (const QString &d : dirs) {
            QDirIterator it(d, {QStringLiteral("*.thumbnailer")}, QDir::Files);
            while (it.hasNext()) {
                QFile f(it.next());
                if (f.open(QIODevice::ReadOnly)) {
                    const Thumbnailer t = parseThumbnailer(QString::fromUtf8(f.readAll()));
                    if (!t.exec.isEmpty() && !t.mimes.isEmpty())
                        out << t;
                }
            }
        }
        return out;
    }();
    return all;
}

const Thumbnailer *thumbnailerFor(const QString &mime)
{
    for (const Thumbnailer &t : thumbnailers())
        if (t.mimes.contains(mime))
            return &t;
    return nullptr;
}

bool qtReads(const QString &mime)
{
    static const QList<QByteArray> types = QImageReader::supportedMimeTypes();
    return types.contains(mime.toLatin1());
}

QString uriOf(const QString &path) { return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()); }

QString md5Name(const QString &path)
{
    return QString::fromLatin1(QCryptographicHash::hash(uriOf(path).toUtf8(), QCryptographicHash::Md5).toHex())
           + QStringLiteral(".png");
}

// The cached image when its Thumb::MTime is the file's, else null.
QImage readCached(const QString &file, qint64 mtime)
{
    // Read whole: QImageReader::text() splits keys at ":" and never finds "Thumb::MTime".
    QImage img(file, "png");
    if (img.text(QStringLiteral("Thumb::MTime")) != QString::number(mtime))
        return {};
    return img;
}

void writeCached(QImage img, const QString &file, const QString &path, qint64 mtime, qint64 size)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile::setPermissions(QFileInfo(file).absolutePath(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    img.setText(QStringLiteral("Thumb::URI"), uriOf(path));
    img.setText(QStringLiteral("Thumb::MTime"), QString::number(mtime));
    img.setText(QStringLiteral("Thumb::Size"), QString::number(size));
    img.setText(QStringLiteral("Software"), QStringLiteral("uqportal"));
    QSaveFile out(file);
    if (out.open(QIODevice::WriteOnly) && img.save(&out, "png"))
        out.commit();
    QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner);
}

QImage fromQt(const QString &path, int px)
{
    QImageReader r(path);
    r.setAutoTransform(true);
    const QSize full = r.size();
    if (full.isValid() && (full.width() > px || full.height() > px))
        r.setScaledSize(full.scaled(px, px, Qt::KeepAspectRatio));
    QImage img = r.read();
    if (!img.isNull() && (img.width() > px || img.height() > px))
        img = img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}

QImage fromThumbnailer(const Thumbnailer &t, const QString &path, int px)
{
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return {};
    const QString outFile = tmp.filePath(QStringLiteral("t.png"));
    QStringList args = execline::fillCodes(QProcess::splitCommand(t.exec),
                                           {{QLatin1Char('i'), path}, {QLatin1Char('u'), uriOf(path)},
                                            {QLatin1Char('o'), outFile}, {QLatin1Char('s'), QString::number(px)}});
    if (args.isEmpty())
        return {};
    QProcess p;
    p.setProcessEnvironment(execline::environment());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(args.takeFirst(), args);
    if (!p.waitForFinished(10000)) {
        p.kill();
        p.waitForFinished(1000);
        return {};
    }
    return p.exitCode() == 0 ? fromQt(outFile, px) : QImage();
}

} // namespace

Thumbnailer parseThumbnailer(const QString &text)
{
    Thumbnailer t;
    bool inEntry = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('[')))
            inEntry = line == QLatin1String("[Thumbnailer Entry]");
        else if (inEntry && line.startsWith(QLatin1String("Exec=")))
            t.exec = line.mid(5).trimmed();
        else if (inEntry && line.startsWith(QLatin1String("MimeType=")))
            t.mimes = line.mid(9).split(QLatin1Char(';'), Qt::SkipEmptyParts);
    }
    return t;
}

QString sizeDir(const QString &root, int px)
{
    const char *name = px <= 128 ? "normal" : px <= 256 ? "large" : px <= 512 ? "x-large" : "xx-large";
    return root + QLatin1Char('/') + QLatin1String(name);
}

QString cacheRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/thumbnails");
}

QString cachePath(const QString &root, const QString &path, int px)
{
    return sizeDir(root, px) + QLatin1Char('/') + md5Name(path);
}

bool canThumb(const QString &mime)
{
    return qtReads(mime) || thumbnailerFor(mime) != nullptr;
}

QImage get(const QString &path, const QString &mime, int px)
{
    const QFileInfo fi(path);
    // The standard: thumbnails are never made of thumbnails.
    const QString root = cacheRoot();
    if (path.startsWith(root + QLatin1Char('/')) || !fi.isFile())
        return {};
    const int tier = px <= 128 ? 128 : px <= 256 ? 256 : px <= 512 ? 512 : 1024;
    const qint64 mtime = fi.lastModified().toSecsSinceEpoch();
    const QString cached = cachePath(root, path, tier);
    QImage img = readCached(cached, mtime);
    if (img.isNull() && tier == 128) // a bigger one will do
        img = readCached(cachePath(root, path, 256), mtime);
    if (!img.isNull())
        return img.width() > px || img.height() > px ? img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation) : img;
    const QString failed = root + QLatin1Char('/') + QLatin1String(kFailDir) + QLatin1Char('/') + md5Name(path);
    if (QFile::exists(failed) && !readCached(failed, mtime).isNull())
        return {};
    if (mounts::isSlow(path))
        return {};
    if (qtReads(mime))
        img = fi.size() <= kMaxPictureBytes ? fromQt(path, tier) : QImage();
    else if (const Thumbnailer *t = thumbnailerFor(mime))
        img = fromThumbnailer(*t, path, tier);
    if (img.isNull()) {
        QImage mark(1, 1, QImage::Format_ARGB32);
        mark.fill(Qt::transparent);
        writeCached(mark, failed, path, mtime, fi.size());
        return {};
    }
    writeCached(img, cached, path, mtime, fi.size());
    return img.width() > px || img.height() > px ? img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation) : img;
}

} // namespace uqportal::thumbs
