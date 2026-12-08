#include "archivefs.h"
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

namespace {

/// `path` as "a/b/c": no "./", no leading or trailing slash. Empty for a path with ".." in it.
QString cleaned(const QString &path, bool *bad = nullptr)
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

/// An archive open for reading, every kind libarchive knows.
struct Reader {
    ::archive *a = archive_read_new();
    bool ok = false;
    explicit Reader(const QString &path)
    {
        archive_read_support_filter_all(a);
        archive_read_support_format_all(a);
        ok = archive_read_open_filename(a, QFile::encodeName(path).constData(), 64 * 1024) == ARCHIVE_OK;
    }
    ~Reader() { archive_read_free(a); }
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;
    QString error() const { return QString::fromLocal8Bit(archive_error_string(a)); }
};

bool saysLocked(const QString &error)
{
    return error.contains(QLatin1String("assphrase"), Qt::CaseInsensitive)
        || error.contains(QLatin1String("ncrypt"), Qt::CaseInsensitive);
}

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
        out.error = r.error();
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
        out.error = r.error();
        out.locked = saysLocked(out.error);
    }
    return out;
}

QString quoted(const QString &name) { return QStringLiteral("“%1”").arg(name); }

/// A hidden name in `folder` that is free, for what is unpacked before it gets its own.
QString partFor(const QString &folder, const QString &name)
{
    const QString base = QDir(folder).filePath(QStringLiteral(".") + name + QStringLiteral(".uqpart"));
    QString part = base;
    for (int n = 2; (QFileInfo::exists(part) || QFileInfo(part).isSymLink()) && n < 1000; ++n)
        part = base + QString::number(n);
    return part;
}

/// Removes a folder being unpacked, read-only folders in it included.
void discard(const QString &dir)
{
    QDirIterator it(dir, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext())
        QFile::setPermissions(it.next(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QDir(dir).removeRecursively();
}

/// Whether `rel` can be written below `root`: no folder on the way is a link (an earlier entry
/// could have made one that points out of it).
bool staysInside(const QString &root, const QString &rel)
{
    QString at = root;
    const QStringList parts = rel.split(QLatin1Char('/'));
    for (qsizetype i = 0; i + 1 < parts.size(); ++i) {
        at += QLatin1Char('/') + parts[i];
        const QFileInfo fi(at);
        if (fi.isSymLink() || (fi.exists() && !fi.isDir()))
            return false;
    }
    return true;
}

void setTime(const QString &path, qint64 secs)
{
    const timespec when[2] = {{secs, 0}, {secs, 0}};
    ::utimensat(AT_FDCWD, QFile::encodeName(path).constData(), when, AT_SYMLINK_NOFOLLOW);
}

/// Where `path` goes below the part folder: itself for the whole archive, else below the
/// name of the picked thing it is in (or "" when it isn't in one).
QString placeOf(const QString &path, const QStringList &picked)
{
    if (picked.isEmpty())
        return path;
    for (const QString &p : picked) {
        if (path == p || path.startsWith(p + QLatin1Char('/')))
            return p.mid(p.lastIndexOf(QLatin1Char('/')) + 1) + path.mid(p.size());
    }
    return {};
}

} // namespace

bool isAddress(const QString &folder) { return folder.startsWith(kScheme); }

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

transfer::Result unpack(const QString &archive, const QStringList &picked, const QString &folder,
                        const transfer::Hooks &hooks, bool *locked)
{
    using transfer::Step;
    transfer::Result out;
    const QString name = QFileInfo(archive).fileName();
    const auto failed = [&](const QString &why) {
        out.error = why;
        return out;
    };
    const Listing listing = list(archive, hooks.cancelled);
    if (hooks.cancelled && hooks.cancelled()) {
        out.cancelled = true;
        return out;
    }
    if (listing.locked) {
        if (locked)
            *locked = true;
        return failed(QStringLiteral("%1 is locked with a password.").arg(quoted(name)));
    }
    if (listing.entries.isEmpty())
        return failed(listing.error.isEmpty() ? QStringLiteral("%1 is empty.").arg(quoted(name))
                                              : QStringLiteral("%1 isn't an archive uQportal can read, or it is damaged.").arg(quoted(name)));
    if (listing.climbsOut && picked.isEmpty())
        return failed(QStringLiteral("%1 names things outside the folder it would be unpacked into, so nothing was taken out of it.")
                          .arg(quoted(name)));
    QStringList wanted;
    for (const QString &p : picked) {
        bool bad = false;
        const QString c = cleaned(p, &bad);
        if (!bad && !c.isEmpty())
            wanted << c;
    }
    if (!picked.isEmpty() && wanted.isEmpty())
        return failed(QStringLiteral("Nothing to take out of %1.").arg(quoted(name)));
    qint64 total = 0;
    for (const Entry &e : listing.entries)
        if (!e.dir && !placeOf(e.path, wanted).isEmpty())
            total += e.size;

    const bool madeFolder = !QFileInfo::exists(folder);
    if (madeFolder && !QDir().mkpath(folder))
        return failed(QStringLiteral("Couldn't make the folder “%1”.").arg(folder));
    if (!QFileInfo(folder).isDir() || !QFileInfo(folder).isWritable())
        return failed(QStringLiteral("Nothing can be unpacked here: this folder can't be changed."));
    const QString stemmed = picked.isEmpty() ? uqportal::archive::stem(name) : name;
    const QString part = partFor(folder, stemmed);
    const auto giveUp = [&](const QString &why) {
        discard(part);
        if (madeFolder)
            QDir().rmdir(folder);
        return failed(why);
    };
    if (!QDir().mkdir(part))
        return giveUp(QStringLiteral("Couldn't unpack %1: this folder can't be written to.").arg(quoted(name)));

    Reader r(archive);
    if (!r.ok)
        return giveUp(QStringLiteral("%1 isn't an archive uQportal can read, or it is damaged.").arg(quoted(name)));
    QList<std::pair<QString, archive_entry *>> dirs; // permissions and times once all is in them
    const auto cleanup = qScopeGuard([&] {
        for (auto &d : dirs)
            archive_entry_free(d.second);
    });
    qint64 done = 0;
    int took = 0;
    archive_entry *e = nullptr;
    int step;
    QByteArray buf(256 * 1024, Qt::Uninitialized);
    while ((step = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || step == ARCHIVE_WARN) {
        if (hooks.cancelled && hooks.cancelled()) {
            out.cancelled = true;
            return giveUp(QString());
        }
        bool bad = false;
        const QString path = cleaned(nameOf(e), &bad);
        const QString rel = bad || path.isEmpty() ? QString() : placeOf(path, wanted);
        if (rel.isEmpty())
            continue;
        const QString to = part + QLatin1Char('/') + rel;
        if (!staysInside(part, rel))
            return giveUp(QStringLiteral("%1 names a file inside a link, so nothing was taken out of it.").arg(quoted(name)));
        QDir().mkpath(QFileInfo(to).absolutePath());
        const QFileInfo there(to);
        if (there.isSymLink() || (there.exists() && !there.isDir()))
            QFile::remove(to); // a later entry of the same name wins, as in tar
        const mode_t perm = archive_entry_perm(e) & 0777;
        const int type = archive_entry_filetype(e);
        if (const char *hard = archive_entry_hardlink(e)) {
            bool badLink = false;
            const QString target = placeOf(cleaned(QFile::decodeName(hard), &badLink), wanted);
            if (!badLink && !target.isEmpty() && staysInside(part, target))
                ::link(QFile::encodeName(part + QLatin1Char('/') + target).constData(), QFile::encodeName(to).constData());
            ++took;
            continue;
        }
        if (type == AE_IFDIR) {
            QDir().mkpath(to);
            dirs.append({to, archive_entry_clone(e)});
            ++took;
            continue;
        }
        if (type == AE_IFLNK) {
            const char *target = archive_entry_symlink(e);
            if (target)
                ::symlink(target, QFile::encodeName(to).constData());
            ++took;
            continue;
        }
        if (type != AE_IFREG)
            continue; // devices and pipes aren't made
        const int fd = ::open(QFile::encodeName(to).constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (fd < 0)
            return giveUp(QStringLiteral("Couldn't unpack %1: “%2” couldn't be written.").arg(quoted(name), rel));
        bool ok = true;
        int full = 0;
        for (;;) {
            const la_ssize_t n = archive_read_data(r.a, buf.data(), size_t(buf.size()));
            if (n == 0)
                break;
            if (n < 0 || ::write(fd, buf.constData(), size_t(n)) != n) {
                full = n < 0 ? 0 : errno;
                ok = false;
                break;
            }
            done += n;
            if (hooks.progress)
                hooks.progress(qMin(done, total), total, name);
            if (hooks.cancelled && hooks.cancelled()) {
                ::close(fd);
                out.cancelled = true;
                return giveUp(QString());
            }
        }
        ::fchmod(fd, perm | S_IRUSR | S_IWUSR);
        ::close(fd);
        if (!ok) {
            const QString why = r.error();
            if (saysLocked(why)) {
                if (locked)
                    *locked = true;
                return giveUp(QStringLiteral("%1 is locked with a password.").arg(quoted(name)));
            }
            if (full == ENOSPC)
                return giveUp(QStringLiteral("There isn't enough room here for %1.").arg(quoted(name)));
            return giveUp(QStringLiteral("Couldn't unpack %1: %2").arg(quoted(name), why.isEmpty() ? QStringLiteral("it is damaged.") : why));
        }
        if (archive_entry_mtime_is_set(e))
            setTime(to, archive_entry_mtime(e));
        ++took;
    }
    if (step != ARCHIVE_EOF) {
        const QString why = r.error();
        if (saysLocked(why) && locked)
            *locked = true;
        return giveUp(saysLocked(why) ? QStringLiteral("%1 is locked with a password.").arg(quoted(name))
                                      : QStringLiteral("Couldn't unpack %1: %2").arg(quoted(name), why));
    }
    for (auto it = dirs.crbegin(); it != dirs.crend(); ++it) {
        if (archive_entry_mtime_is_set(it->second))
            setTime(it->first, archive_entry_mtime(it->second));
        ::chmod(QFile::encodeName(it->first).constData(), (archive_entry_perm(it->second) & 0777) | S_IRWXU);
    }
    if (took == 0)
        return giveUp(picked.isEmpty() ? QStringLiteral("%1 is empty.").arg(quoted(name))
                                       : QStringLiteral("What was picked isn't in %1 any more.").arg(quoted(name)));

    // The whole archive: one thing at its top comes out as itself, several stay together in a
    // folder named after it. What was picked comes out thing by thing.
    const QDir inPart(part);
    const QStringList tops = inPart.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    const QString unnamed = QStringLiteral("Couldn't unpack %1: its contents couldn't be given a name here.").arg(quoted(name));
    QList<std::pair<QString, QString>> made; // where each is now, and its name in the part folder
    if (picked.isEmpty() && tops.size() > 1 && !madeFolder) {
        const QString to = QDir(folder).filePath(transfer::freeName(folder, stemmed));
        if (!QFile::rename(part, to))
            return giveUp(unnamed);
        made.append({to, QString()});
    } else {
        for (const QString &t : tops) {
            const QString to = QDir(folder).filePath(transfer::freeName(folder, t));
            if (!QFile::rename(inPart.filePath(t), to)) {
                for (const auto &m : std::as_const(made))
                    QFile::rename(m.first, inPart.filePath(m.second));
                return giveUp(unnamed);
            }
            made.append({to, t});
        }
        QDir().rmdir(part);
    }
    if (madeFolder)
        out.steps << Step{Step::Created, QString(), folder, -1, {}};
    else
        for (const auto &m : std::as_const(made))
            out.steps << Step{Step::Created, QString(), m.first, -1, {}};
    return out;
}

} // namespace uqportal::archivefs
