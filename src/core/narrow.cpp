#include "narrow.h"

#include "folderloader.h"

namespace uqportal::narrow {

namespace {

bool holdsAny(const QString &mime, std::initializer_list<const char *> parts)
{
    for (const char *p : parts)
        if (mime.contains(QLatin1String(p)))
            return true;
    return false;
}

bool isDocument(const QString &mime)
{
    return mime.startsWith(QLatin1String("text/"))
           || holdsAny(mime, {"pdf", "document", "msword", "ms-excel", "ms-powerpoint", "spreadsheet", "presentation", "epub",
                              "rtf", "postscript", "x-mobipocket"});
}

} // namespace

bool isKind(const QString &mime, bool dir, const QString &kind)
{
    if (kind.isEmpty())
        return true;
    if (kind == QLatin1String("folder"))
        return dir;
    if (dir)
        return false;
    if (kind == QLatin1String("picture"))
        return mime.startsWith(QLatin1String("image/"));
    if (kind == QLatin1String("music"))
        return mime.startsWith(QLatin1String("audio/"));
    if (kind == QLatin1String("video"))
        return mime.startsWith(QLatin1String("video/"));
    if (kind == QLatin1String("document"))
        return isDocument(mime);
    if (kind == QLatin1String("archive"))
        return !isDocument(mime)
               && holdsAny(mime, {"zip", "tar", "7z", "rar", "x-xz", "bzip", "zstd", "x-lz", "x-cpio", "x-archive", "x-iso9660"});
    return true;
}

bool passes(const FileItem &it, const Narrow &n, const QDateTime &now)
{
    if (!isKind(it.mime, it.dir, n.kind))
        return false;
    if (!n.when.isEmpty()) {
        const QDateTime from = n.when == QLatin1String("today")   ? QDateTime(now.date(), QTime(0, 0))
                             : n.when == QLatin1String("week")    ? now.addDays(-7)
                             : n.when == QLatin1String("month")   ? now.addDays(-30)
                                                                  : now.addDays(-365);
        if (!it.modified.isValid() || it.modified < from)
            return false;
    }
    if (!n.size.isEmpty()) {
        constexpr qint64 mb = 1024 * 1024;
        if (it.dir)
            return false;
        if (n.size == QLatin1String("small"))
            return it.size < mb;
        if (n.size == QLatin1String("medium"))
            return it.size >= mb && it.size < 100 * mb;
        if (n.size == QLatin1String("large"))
            return it.size >= 100 * mb && it.size < 1024 * mb;
        return it.size >= 1024 * mb;
    }
    return true;
}

} // namespace uqportal::narrow
