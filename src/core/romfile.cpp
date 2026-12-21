#include "romfile.h"
#include "romart.h"

#include <QFile>
#include <QFileInfo>
#include <QtEndian>

#include <archive.h>
#include <archive_entry.h>

#include <memory>

namespace uqportal {

namespace {

constexpr qint64 kMaxPicture = 16 * 1024 * 1024;

quint32 be32(const QByteArray &b, qsizetype at) { return b.size() >= at + 4 ? qFromBigEndian<quint32>(b.constData() + at) : 0; }
quint32 le32(const QByteArray &b, qsizetype at) { return b.size() >= at + 4 ? qFromLittleEndian<quint32>(b.constData() + at) : 0; }

QByteArray readAt(QFile &f, qint64 at, qint64 size) { return f.seek(at) ? f.read(size) : QByteArray(); }

// romforge/boxart.* in a zip it made.
QImage fromZip(const QString &path)
{
    std::unique_ptr<struct archive, int (*)(struct archive *)> a(archive_read_new(), archive_read_free);
    archive_read_support_format_zip_seekable(a.get());
    if (archive_read_open_filename(a.get(), QFile::encodeName(path).constData(), 64 * 1024) != ARCHIVE_OK)
        return {};
    struct archive_entry *e = nullptr;
    for (int n = 0; n < 256 && archive_read_next_header(a.get(), &e) == ARCHIVE_OK; ++n) {
        const char *raw = archive_entry_pathname_utf8(e);
        if (!raw || !QString::fromUtf8(raw).startsWith(QLatin1String("romforge/boxart."), Qt::CaseInsensitive))
            continue;
        QByteArray data;
        char buf[32 * 1024];
        for (la_ssize_t got = 0; (got = archive_read_data(a.get(), buf, sizeof buf)) > 0;) {
            data.append(buf, got);
            if (data.size() > kMaxPicture)
                return {};
        }
        return QImage::fromData(data);
    }
    return {};
}

QImage fromDs(QFile &f)
{
    const qint64 banner = le32(readAt(f, 0x68, 4), 0);
    if (banner < 0x200)
        return {};
    const QByteArray b = readAt(f, banner, 0x240);
    return b.size() == 0x240 ? romfile::dsIcon(b.mid(0x20, 0x200), b.mid(0x220, 0x20)) : QImage();
}

// ICON0.PNG is the second of a PBP's eight parts.
QImage fromPbp(QFile &f)
{
    const QByteArray head = readAt(f, 0, 0x28);
    if (!head.startsWith(QByteArray("\0PBP", 4)))
        return {};
    const qint64 from = le32(head, 0x0c), to = le32(head, 0x10);
    return to > from && to - from <= kMaxPicture ? QImage::fromData(readAt(f, from, to - from), "PNG") : QImage();
}

} // namespace

QString romfile::systemOfDisc(const QByteArray &head, qint64 size)
{
    // Compressed GameCube and Wii images name their disc's kind.
    if (head.startsWith("RVZ\1") || head.startsWith("WIA\1"))
        return be32(head, 0x48) == 2 ? QStringLiteral("wii") : be32(head, 0x48) == 1 ? QStringLiteral("gc") : QString();
    if (be32(head, 0x18) == 0x5d1c9ea3)
        return QStringLiteral("wii");
    if (be32(head, 0x1c) == 0xc2339f3d)
        return QStringLiteral("gc");
    // Raw (2352-byte) sectors start with 16 bytes that a plain image doesn't have.
    const bool raw = head.startsWith(QByteArray("\0\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\0", 12));
    const QByteArray start = head.mid(raw ? 16 : 0, 32);
    if (start.startsWith("SEGA SEGASATURN"))
        return QStringLiteral("saturn");
    if (start.startsWith("SEGA SEGAKATANA"))
        return QStringLiteral("dreamcast");
    if (start.startsWith("SEGADISCSYSTEM"))
        return QStringLiteral("segacd");
    if (start.startsWith("\1ZZZZZ\1"))
        return QStringLiteral("3do");
    // Sector 16, the ISO 9660 volume: who the disc is for. (Mode 2 raw sectors have 24 bytes in front.)
    const QByteArray volume = raw ? head.mid(16 * 2352 + 24, 2048) : head.mid(0x8000, 2048);
    const QByteArray system = volume.mid(1, 5) == "CD001" ? volume.mid(8, 32).trimmed() : QByteArray();
    if (system == "PSP GAME")
        return QStringLiteral("psp");
    // A PlayStation's and a PlayStation 2's say the same; only the second's can be bigger than a CD.
    if (system == "PLAYSTATION")
        return size > 750LL * 1024 * 1024 && !raw ? QStringLiteral("ps2") : QStringLiteral("psx");
    if (system == "PS3VOLUME" || head.mid(0x800, 12) == "PlayStation3")
        return QStringLiteral("ps3");
    return {};
}

QImage romfile::dsIcon(const QByteArray &tiles, const QByteArray &palette)
{
    if (tiles.size() < 0x200 || palette.size() < 0x20)
        return {};
    QImage img(32, 32, QImage::Format_ARGB32_Premultiplied);
    QRgb colours[16];
    for (int i = 0; i < 16; ++i) {
        const quint16 c = qFromLittleEndian<quint16>(palette.constData() + i * 2);
        colours[i] = i == 0 ? 0 : qRgb((c & 31) * 255 / 31, (c >> 5 & 31) * 255 / 31, (c >> 10 & 31) * 255 / 31);
    }
    bool any = false;
    for (int i = 0; i < 1024; ++i) { // 16 tiles of 8 by 8, two pixels in a byte, the left one low
        const int tile = i / 64, x = tile % 4 * 8 + i % 8, y = tile / 4 * 8 + i / 8 % 8;
        const quint8 two = quint8(tiles[i / 2]);
        const int c = i % 2 ? two >> 4 : two & 15;
        any = any || c;
        img.setPixel(x, y, colours[c]);
    }
    return any ? img : QImage();
}

QImage romfile::picture(const QString &path)
{
    const QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();
    if (!fi.isFile())
        return {};
    if (ext == QLatin1String("zip"))
        return fromZip(path);
    if (ext != QLatin1String("nds") && ext != QLatin1String("dsi") && ext != QLatin1String("pbp"))
        return {};
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return ext == QLatin1String("pbp") ? fromPbp(f) : fromDs(f);
}

QString romart::systemOfDisc(const QString &path)
{
    static const QStringList discs = {QStringLiteral("iso"), QStringLiteral("img"), QStringLiteral("bin"), QStringLiteral("rvz"), QStringLiteral("wia")};
    const QFileInfo fi(path);
    if (!fi.isFile() || !discs.contains(fi.suffix().toLower()))
        return {};
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? romfile::systemOfDisc(f.read(64 * 1024), fi.size()) : QString();
}

} // namespace uqportal
