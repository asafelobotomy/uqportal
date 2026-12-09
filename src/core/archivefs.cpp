#include "archivefs.h"
#include "archivefs_p.h"
#include "packing.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QScopeGuard>

#include <archive.h>
#include <archive_entry.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace uqportal::archivefs {

namespace detail {

QString cleaned(const QString &path, bool *bad)
{
    QStringList parts;
    for (const QString &p : path.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        if (p == QLatin1String("."))
            continue;
        if (p == QLatin1String("..")) {
            if (bad)
                *bad = true;
            return {};
        }
        parts << p;
    }
    return parts.join(QLatin1Char('/'));
}

QString nameOf(archive_entry *e)
{
    if (const char *u = archive_entry_pathname_utf8(e))
        return QString::fromUtf8(u);
    const char *raw = archive_entry_pathname(e);
    return raw ? QFile::decodeName(raw) : QString();
}

namespace {
// Passwords given for archives, for as long as uQportal runs. Only libarchive gets them.
QMutex passwordLock;
QHash<QString, QByteArray> passwords;
} // namespace

Reader::Reader(const QString &path)
{
    archive_read_support_filter_all(a);
    archive_read_support_format_all(a);
    {
        QMutexLocker lock(&passwordLock);
        const auto it = passwords.constFind(path);
        if (it != passwords.constEnd())
            archive_read_add_passphrase(a, it->constData());
    }
    ok = archive_read_open_filename(a, QFile::encodeName(path).constData(), 64 * 1024) == ARCHIVE_OK;
}

// libarchive decrypts zip files only; a 7z or rar with a password says "encrypted, but
// currently not supported". Asking for the password again would never open those.
bool unsupportedLock(const QString &error)
{
    return error.contains(QLatin1String("ncrypt"), Qt::CaseInsensitive)
        && error.contains(QLatin1String("not supported"), Qt::CaseInsensitive);
}

bool saysLocked(const QString &error)
{
    if (unsupportedLock(error))
        return false;
    return error.contains(QLatin1String("assphrase"), Qt::CaseInsensitive)
        || error.contains(QLatin1String("ncrypt"), Qt::CaseInsensitive);
}

QString quoted(const QString &name) { return QStringLiteral("“%1”").arg(name); }

QString explained(const QString &error)
{
    static const QString kUnsupportedLock = QStringLiteral(
        "it is locked with a password of a kind uQportal can't open (only zip passwords are supported). Open it with 7-Zip or Ark.");
    return unsupportedLock(error) ? kUnsupportedLock : error;
}

} // namespace detail

using namespace detail;

namespace {

struct Cached {
    QString archive;
    QDateTime modified;
    qint64 size = 0;
    Listing listing;
};

QMutex cacheLock;
QList<Cached> cache; // newest first

Listing read(const QString &path, const std::function<bool()> &cancelled)
{
    Listing out;
    Reader r(path);
    if (!r.ok) {
        out.error = explained(r.error());
        out.locked = saysLocked(out.error);
        return out;
    }
    QHash<QString, qsizetype> at;
    const auto put = [&](const Entry &e) {
        const auto it = at.constFind(e.path);
        if (it == at.constEnd()) {
            at.insert(e.path, out.entries.size());
            out.entries << e;
        } else {
            out.entries[*it] = e;
        }
    };
    archive_entry *e = nullptr;
    int got;
    while ((got = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || got == ARCHIVE_WARN) {
        if (cancelled && cancelled())
            return {};
        bool bad = false;
        Entry item;
        item.path = cleaned(nameOf(e), &bad);
        out.climbsOut |= bad;
        if (bad || item.path.isEmpty())
            continue;
        item.dir = archive_entry_filetype(e) == AE_IFDIR;
        item.size = item.dir || !archive_entry_size_is_set(e) ? 0 : archive_entry_size(e);
        if (archive_entry_mtime_is_set(e))
            item.modified = QDateTime::fromSecsSinceEpoch(archive_entry_mtime(e));
        item.encrypted = archive_entry_is_encrypted(e);
        // The folders above it, for archives that only name the files.
        for (qsizetype cut = item.path.indexOf(QLatin1Char('/')); cut > 0; cut = item.path.indexOf(QLatin1Char('/'), cut + 1)) {
            const QString up = item.path.left(cut);
            if (!at.contains(up)) {
                Entry d;
                d.path = up;
                d.dir = true;
                put(d);
            }
        }
        put(item);
    }
    if (got != ARCHIVE_EOF) {
        out.error = explained(r.error());
        out.locked = saysLocked(out.error);
    }
    return out;
}

} // namespace

bool isAddress(const QString &folder) { return folder.startsWith(kScheme); }

void setPassword(const QString &archive, const QString &password)
{
    QMutexLocker lock(&passwordLock);
    passwords.insert(archive, password.toUtf8());
}

bool hasPassword(const QString &archive)
{
    QMutexLocker lock(&passwordLock);
    return passwords.contains(archive);
}

std::optional<Address> parse(const QString &folder)
{
    if (!isAddress(folder))
        return std::nullopt;
    const QString rest = folder.mid(kScheme.size());
    const qsizetype cut = rest.indexOf(QLatin1String("//"));
    Address out;
    out.archive = QDir::cleanPath(cut < 0 ? rest : rest.left(cut));
    if (!out.archive.startsWith(QLatin1Char('/')) || out.archive == QLatin1String("/"))
        return std::nullopt;
    bool bad = false;
    out.inner = cut < 0 ? QString() : cleaned(rest.mid(cut + 2), &bad);
    if (bad)
        return std::nullopt;
    return out;
}

QString address(const QString &archive, const QString &inner)
{
    return kScheme + archive + (inner.isEmpty() ? QString() : QStringLiteral("//") + inner);
}

QString parentOf(const QString &folder)
{
    const std::optional<Address> a = parse(folder);
    if (!a)
        return {};
    if (a->inner.isEmpty())
        return QFileInfo(a->archive).absolutePath();
    const qsizetype cut = a->inner.lastIndexOf(QLatin1Char('/'));
    return address(a->archive, cut < 0 ? QString() : a->inner.left(cut));
}

Listing list(const QString &archive, const std::function<bool()> &cancelled)
{
    const QFileInfo fi(archive);
    if (!fi.isFile()) {
        Listing gone;
        gone.error = QStringLiteral("No such file");
        return gone;
    }
    {
        QMutexLocker lock(&cacheLock);
        for (const Cached &c : std::as_const(cache))
            if (c.archive == archive && c.modified == fi.lastModified() && c.size == fi.size())
                return c.listing;
    }
    Listing got = read(archive, cancelled);
    if (got.error.isEmpty() && !(cancelled && cancelled())) {
        QMutexLocker lock(&cacheLock);
        cache.removeIf([&](const Cached &c) { return c.archive == archive; });
        cache.prepend({archive, fi.lastModified(), fi.size(), got});
        while (cache.size() > 4)
            cache.removeLast();
    }
    return got;
}

QList<Entry> childrenOf(const QList<Entry> &entries, const QString &inner)
{
    const QString prefix = inner.isEmpty() ? QString() : inner + QLatin1Char('/');
    QList<Entry> out;
    for (const Entry &e : entries)
        if (e.path.size() > prefix.size() && e.path.startsWith(prefix) && !e.path.mid(prefix.size()).contains(QLatin1Char('/')))
            out << e;
    return out;
}

} // namespace uqportal::archivefs
