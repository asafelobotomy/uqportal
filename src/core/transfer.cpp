#include "transfer.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>

#include <cerrno>
#include <unistd.h>

namespace uqportal::transfer {

namespace {

constexpr qint64 kBlock = 1024 * 1024;
constexpr qint64 kKernelPiece = 16 * kBlock;

bool isCancelled(const Hooks &h)
{
    return h.cancelled && h.cancelled();
}

enum class Kernel { Done, Failed, NotHere };

/// The kernel's own copy (copy_file_range): within one Btrfs or XFS disk the copy shares the
/// data (instant, no space taken until either changes), elsewhere the bytes still don't pass
/// through uqportal. In 16 MiB pieces so Cancel and progress stay live. NotHere when the kernel
/// or filesystem can't (another disk, FUSE, an old kernel) before anything was written: the
/// caller copies the usual way then.
Kernel kernelCopy(int from, int to, qint64 size, const Hooks &hooks, qint64 *done, qint64 total, const QString &name)
{
    if (size <= 0) // a file that says it's empty may not be (/proc): read it
        return Kernel::NotHere;
    qint64 copied = 0;
    for (;;) {
        if (isCancelled(hooks))
            return Kernel::Failed;
        const ssize_t n = ::copy_file_range(from, nullptr, to, nullptr, size_t(kKernelPiece), 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 || (n == 0 && copied == 0))
            return copied == 0 && (n == 0 || errno == EXDEV || errno == ENOSYS || errno == EINVAL || errno == EOPNOTSUPP
                                   || errno == EPERM || errno == EBADF)
                ? Kernel::NotHere
                : Kernel::Failed;
        if (n == 0)
            return Kernel::Done;
        copied += n;
        if (done)
            *done += n;
        if (hooks.progress && done)
            hooks.progress(*done, total, name);
    }
}

bool present(const QString &path)
{
    const QFileInfo fi(path);
    return fi.exists() || fi.isSymLink();
}

/// ".name.uqpart" beside `to`, or with a number when an earlier run left one behind.
QString partName(const QString &to)
{
    const QFileInfo fi(to);
    const QString base = fi.absolutePath() + QStringLiteral("/.") + fi.fileName() + QStringLiteral(".uqpart");
    QString part = base;
    for (int n = 2; present(part) && n < 1000; ++n)
        part = base + QString::number(n);
    return part;
}

void discard(const QString &path)
{
    const QFileInfo fi(path);
    if (fi.isDir() && !fi.isSymLink())
        QDir(path).removeRecursively();
    else
        QFile::remove(path);
}

bool copyFile(const QString &from, const QString &to, const Hooks &hooks, qint64 *done, qint64 total)
{
    QFile in(from), out(to);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return false;
    const QString name = QFileInfo(from).fileName();
    QByteArray block;
    block.resize(kBlock);
    // For the test rig only: a pause per block, so a small file copies slowly enough to watch.
    static const int slowMs = qEnvironmentVariableIntValue("UQPORTAL_SLOW_COPY_MS");
    const Kernel k = slowMs > 0 ? Kernel::NotHere : kernelCopy(in.handle(), out.handle(), in.size(), hooks, done, total, name);
    if (k == Kernel::Failed)
        return false;
    while (k == Kernel::NotHere) {
        if (isCancelled(hooks))
            return false;
        if (slowMs > 0)
            QThread::msleep(slowMs);
        const qint64 n = in.read(block.data(), kBlock);
        if (n < 0)
            return false;
        if (n == 0)
            break;
        if (out.write(block.constData(), n) != n) // a full disk ends here
            return false;
        if (done)
            *done += n;
        if (hooks.progress && done)
            hooks.progress(*done, total, name);
    }
    if (!out.flush())
        return false;
    out.setPermissions(in.permissions());
    out.setFileTime(in.fileTime(QFileDevice::FileModificationTime), QFileDevice::FileModificationTime);
    out.close();
    return out.error() == QFileDevice::NoError;
}

/// Copies `from` straight to `to` (no part name: the caller's part folder covers it).
bool copyInto(const QString &from, const QString &to, const Hooks &hooks, qint64 *done, qint64 total)
{
    const QFileInfo fi(from);
    if (fi.isSymLink())
        return QFile::link(fi.symLinkTarget(), to);
    if (!fi.isDir())
        return copyFile(from, to, hooks, done, total);
    if (!QDir().mkdir(to))
        return false;
    const QDir src(from);
    for (const QString &e : src.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)) {
        if (isCancelled(hooks) || !copyInto(src.filePath(e), to + QLatin1Char('/') + e, hooks, done, total))
            return false;
    }
    QFile::setPermissions(to, fi.permissions());
    return true;
}

QString failure(const QStringList &failed, bool move)
{
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't %1 %2.").arg(move ? QStringLiteral("move") : QStringLiteral("copy"),
                                                   failed.size() == 1 ? QStringLiteral("“%1”").arg(failed.first())
                                                                      : QStringLiteral("%1 items").arg(failed.size()));
}

Conflict describe(const QFileInfo &src, const QString &dest, int left)
{
    const QFileInfo dst(dest);
    Conflict c;
    c.name = src.fileName();
    c.source = src.absoluteFilePath();
    c.target = dest;
    c.dir = dst.isDir();
    c.sourceSize = src.isDir() ? -1 : src.size();
    c.targetSize = dst.isDir() ? -1 : dst.size();
    c.sourceTime = src.lastModified();
    c.targetTime = dst.lastModified();
    c.left = left;
    return c;
}

} // namespace

bool trashItem(const QString &path, QString *inTrash)
{
    // Qt makes the Trash folder but not ~/.local/share above it (a brand-new account).
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation));
    return QFile::moveToTrash(path, inTrash);
}

Result link(const QStringList &paths, const QString &folder)
{
    Result r;
    QStringList failed;
    for (const QString &p : paths) {
        const QString name = QFileInfo(p).fileName();
        const QDir dir(folder);
        const QString free = freeName(folder, present(dir.filePath(name)) ? QStringLiteral("Link to ") + name : name);
        const QString to = dir.filePath(free);
        if (!free.isEmpty() && QFile::link(p, to))
            r.steps.append({Step::Copied, p, to, -1, {}});
        else
            failed << name;
    }
    if (!failed.isEmpty())
        r.error = QStringLiteral("Couldn't make a link to %1 in %2.").arg(failed.join(QStringLiteral(", ")), folder);
    return r;
}

QString freeName(const QString &folder, const QString &name)
{
    const QDir dir(folder);
    if (!present(dir.filePath(name)))
        return name;
    // "archive.tar.gz" keeps ".tar.gz"; a dot file keeps its whole name as the stem.
    const QFileInfo fi(name);
    QString stem = name, ext;
    const QString complete = fi.completeSuffix();
    if (!complete.isEmpty() && !name.startsWith(QLatin1Char('.')) && QFileInfo(dir.filePath(name)).isFile()) {
        stem = name.left(name.size() - complete.size() - 1);
        ext = QLatin1Char('.') + complete;
    }
    for (int n = 1; n < 10000; ++n) {
        const QString candidate = stem + (n == 1 ? QStringLiteral(" (copy)") : QStringLiteral(" (copy %1)").arg(n)) + ext;
        if (!present(dir.filePath(candidate)))
            return candidate;
    }
    return QString();
}

qint64 sizeOf(const QString &path)
{
    const QFileInfo fi(path);
    if (fi.isSymLink())
        return 0;
    if (!fi.isDir())
        return fi.size();
    qint64 sum = 0;
    QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::System | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        sum += it.fileInfo().size();
    }
    return sum;
}

bool copyItem(const QString &from, const QString &to, const Hooks &hooks, qint64 *done, qint64 total)
{
    if (present(to))
        return false;
    const QString part = partName(to);
    if (!copyInto(from, part, hooks, done, total) || !QFile::rename(part, to)) {
        discard(part);
        return false;
    }
    return true;
}

bool moveItem(const QString &from, const QString &to, const Hooks &hooks, qint64 *done, qint64 total)
{
    if (present(to))
        return false;
    if (QFile::rename(from, to)) {
        if (done)
            *done += sizeOf(to);
        return true;
    }
    // Another drive: the original goes only once the copy is whole.
    if (!copyItem(from, to, hooks, done, total))
        return false;
    discard(from);
    return true;
}

Result copyAs(const QString &path, const QString &folder, const QString &name, const Hooks &hooks)
{
    Result r;
    if (!QFileInfo(folder).isDir() || !QFileInfo(folder).isWritable()) {
        r.error = QStringLiteral("You can't put files in this folder.");
        return r;
    }
    const QString target = QDir(folder).canonicalPath();
    const QString dest = target + QLatin1Char('/') + freeName(target, name);
    qint64 done = 0;
    if (copyItem(path, dest, hooks, &done, sizeOf(path))) {
        const QFileInfo made(dest);
        r.steps.append({Step::Copied, path, dest, made.isFile() ? made.size() : -1, made.lastModified()});
    } else if (isCancelled(hooks)) {
        r.cancelled = true;
    } else {
        r.error = failure({QFileInfo(path).fileName()}, false);
    }
    return r;
}

Result run(const QStringList &paths, const QString &folder, bool move, const Hooks &hooks)
{
    Result r;
    if (!QFileInfo(folder).isDir() || !QFileInfo(folder).isWritable()) {
        r.error = QStringLiteral("You can't put files in this folder.");
        return r;
    }
    const QString target = QDir(folder).canonicalPath();
    qint64 total = 0, done = 0;
    for (const QString &p : paths)
        total += sizeOf(p);
    QStringList failed;
    Choice standing;
    bool haveStanding = false;
    for (int i = 0; i < paths.size(); ++i) {
        if (isCancelled(hooks)) {
            r.cancelled = true;
            break;
        }
        const QString &p = paths.at(i);
        const QFileInfo fi(p);
        if (!present(p)) {
            failed << fi.fileName();
            continue;
        }
        const QString src = fi.isSymLink() ? fi.absoluteFilePath() : fi.canonicalFilePath();
        // A folder can't go inside itself.
        if (fi.isDir() && !fi.isSymLink() && (target == src || target.startsWith(src + QLatin1Char('/')))) {
            failed << fi.fileName();
            continue;
        }
        const bool sameFolder = QDir(fi.absolutePath()).canonicalPath() == target;
        // Moving something to where it already is does nothing.
        if (move && sameFolder)
            continue;
        QString name = fi.fileName();
        QString dest = target + QLatin1Char('/') + name;
        if (present(dest)) {
            // A copy made beside its original is a duplicate: nothing to ask.
            Choice c;
            if (!sameFolder && haveStanding)
                c = standing;
            else if (!sameFolder && hooks.ask)
                c = hooks.ask(describe(fi, dest, int(paths.size()) - i - 1));
            if (c.all) {
                standing = c;
                haveStanding = true;
            }
            if (c.action == Action::Cancel) {
                r.cancelled = true;
                break;
            }
            if (c.action == Action::Skip) {
                ++r.skipped;
                continue;
            }
            if (c.action == Action::Replace) {
                QString inTrash;
                // Replacing a folder with something from inside it would trash the source too.
                if (src.startsWith(dest + QLatin1Char('/')) || !trashItem(dest, &inTrash)) {
                    failed << name;
                    continue;
                }
                r.steps.append({Step::Trashed, dest, inTrash, -1, {}});
            } else {
                name = freeName(target, name);
                dest = target + QLatin1Char('/') + name;
            }
        }
        if (hooks.progress)
            hooks.progress(done, total, fi.fileName());
        const bool ok = move ? moveItem(p, dest, hooks, &done, total) : copyItem(p, dest, hooks, &done, total);
        if (!ok) {
            if (isCancelled(hooks)) {
                r.cancelled = true;
                break;
            }
            failed << fi.fileName();
            continue;
        }
        const QFileInfo made(dest);
        r.steps.append({move ? Step::Moved : Step::Copied, p, dest, made.isFile() ? made.size() : -1,
                        made.lastModified()});
    }
    r.error = failure(failed, move);
    return r;
}

} // namespace uqportal::transfer
