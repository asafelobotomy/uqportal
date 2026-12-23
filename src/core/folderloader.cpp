#include "folderloader.h"
#include "archivefs.h"
#include "changed.h"
#include "mounts.h"
#include "recent.h"
#include "recentfolders.h"
#include "folderlook.h"
#include "keeps.h"
#include "romart.h"
#include "trash.h"
#include "thumbnails.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QMutex>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QPromise>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <pwd.h>

namespace uqportal {

namespace {

// Folders this big are listed in full anyway, but without a look at each file's contents.
constexpr int kMaxSniffed = 20000;

// Loads get their own pool: a read stuck on a dead network mount holds one thread, and the
// next folder the person opens still loads on another.
QThreadPool *loadPool()
{
    static QThreadPool *pool = [] {
        auto *p = new QThreadPool;
        p->setMaxThreadCount(8);
        return p;
    }();
    return pool;
}

// The Recent place: the newest 300 files apps opened or saved that are still there. Files on
// network mounts are left out (looking at them could hang the list).
void readRecent(QPromise<FolderBatch> &promise)
{
    FolderBatch batch;
    QFile f(recent::xbelPath());
    const QList<recent::Entry> all =
        f.size() < 16 * 1024 * 1024 && f.open(QIODevice::ReadOnly) ? recent::parse(QString::fromUtf8(f.readAll())) : QList<recent::Entry>();
    for (const recent::Entry &e : all) {
        if (promise.isCanceled())
            return;
        if (batch.items.size() >= 300)
            break;
        if (mounts::isSlow(e.path))
            continue;
        const QFileInfo fi(e.path);
        if (!fi.isFile())
            continue;
        FileItem it = readItem(fi, false);
        it.used = e.used.toMSecsSinceEpoch();
        batch.items << it;
    }
    batch.done = true;
    promise.addResult(batch);
}

// Recent locations: the folders opened lately that are still there, newest first, each with
// the folder it is in. Folders on network mounts are listed without a look (it could hang).
void readRecentFolders(QPromise<FolderBatch> &promise)
{
    FolderBatch batch;
    const QString home = QDir::homePath();
    for (const recentfolders::Visit &v : recentfolders::read()) {
        if (promise.isCanceled())
            return;
        FileItem it;
        if (mounts::isSlow(v.path)) {
            it.name = QFileInfo(v.path).fileName();
            it.path = v.path;
            it.dir = true;
            it.icon = QStringLiteral("folder-remote");
            it.mime = QStringLiteral("inode/directory");
        } else {
            const QFileInfo fi(v.path);
            if (!fi.isDir())
                continue;
            it = readItem(fi, false);
        }
        if (it.name.isEmpty())
            it.name = v.path; // "/"
        it.hidden = false;
        it.used = v.when;
        const QString parent = QFileInfo(v.path).absolutePath();
        it.where = parent == home ? QStringLiteral("~")
                 : parent.startsWith(home + QLatin1Char('/')) ? QStringLiteral("~/") + parent.mid(home.size() + 1)
                                                               : parent;
        batch.items << it;
    }
    batch.done = true;
    promise.addResult(batch);
}

// Changed today/yesterday: files below home changed on that day, newest first, breadth first
// so the folders near home come in first. Hidden folders, symlinked folders and network mounts
// are not entered; at most 500 finds, 12 folders down and 20000 folders looked in.
void readChanged(QPromise<FolderBatch> &promise, const QString &place)
{
    const auto [from, to] = changed::window(place, QDateTime::currentDateTime());
    const QString home = QDir::homePath();
    QList<std::pair<QString, int>> queue{{home, 0}};
    FolderBatch batch;
    int found = 0;
    QElapsedTimer clock;
    clock.start();
    for (qsizetype q = 0; q < queue.size() && q < 20000 && found < 500; ++q) {
        const auto [dir, level] = queue[q];
        QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot);
        while (it.hasNext() && found < 500) {
            if (promise.isCanceled())
                return;
            it.next();
            const QFileInfo fi = it.fileInfo();
            if (fi.isDir()) {
                if (!fi.isSymLink() && level + 1 < 12 && !mounts::isSlow(fi.absoluteFilePath()))
                    queue.append({fi.absoluteFilePath(), level + 1});
                continue;
            }
            const QDateTime m = fi.lastModified();
            if (!fi.isFile() || m < from || m >= to)
                continue;
            FileItem item = readItem(fi, true);
            item.used = m.toMSecsSinceEpoch();
            item.where = dir == home ? QStringLiteral("~") : QStringLiteral("~/") + dir.mid(home.size() + 1);
            batch.items << item;
            ++found;
            if (clock.elapsed() >= 150) {
                promise.addResult(std::exchange(batch, {}));
                clock.restart();
            }
        }
    }
    batch.done = true;
    promise.addResult(batch);
}

// The Trash place: each thing under its own name, with where it was (`where`) and when it was
// deleted (`used`); `path` is where it lies in the trash, so previews and thumbnails work.
void readTrash(QPromise<FolderBatch> &promise)
{
    FolderBatch batch;
    for (const trash::Entry &e : trash::listAll()) {
        if (promise.isCanceled())
            return;
        FileItem it = readItem(QFileInfo(e.inTrash), false);
        if (!e.original.isEmpty()) {
            const QFileInfo orig(e.original);
            it.name = orig.fileName();
            it.where = orig.absolutePath();
        }
        it.hidden = false;
        it.used = e.deleted.isValid() ? e.deleted.toMSecsSinceEpoch() : it.modified.toMSecsSinceEpoch();
        batch.items << it;
    }
    batch.done = true;
    promise.addResult(batch);
}

// A folder inside an archive (archivefs.h). Its names and dates are what the archive says;
// nothing in it can be made or changed.
void readArchive(QPromise<FolderBatch> &promise, const QString &folder)
{
    static thread_local QMimeDatabase db;
    FolderBatch batch;
    batch.done = true;
    const std::optional<archivefs::Address> at = archivefs::parse(folder);
    const archivefs::Listing listing =
        at ? archivefs::list(at->archive, [&] { return promise.isCanceled(); }) : archivefs::Listing{};
    if (promise.isCanceled())
        return;
    const QString name = at ? QStringLiteral("“%1”").arg(QFileInfo(at->archive).fileName()) : QString();
    if (!at)
        batch.error = QStringLiteral("This isn't a folder in an archive.");
    else if (!QFileInfo(at->archive).isFile())
        batch.error = QStringLiteral("This archive doesn't exist any more.");
    else if (listing.locked)
        batch.error = archivefs::hasPassword(at->archive) ? QStringLiteral("That password didn't open %1.").arg(name)
                                                          : QStringLiteral("%1 is locked with a password.").arg(name);
    else if (!listing.error.isEmpty() && listing.entries.isEmpty())
        batch.error = QStringLiteral("%1 isn't an archive uQportal can read, or it is damaged.").arg(name);
    const QList<archivefs::Entry> here = at ? archivefs::childrenOf(listing.entries, at->inner) : QList<archivefs::Entry>();
    if (batch.error.isEmpty() && !at->inner.isEmpty() && here.isEmpty()
        && std::none_of(listing.entries.cbegin(), listing.entries.cend(),
                        [&](const archivefs::Entry &e) { return e.dir && e.path == at->inner; }))
        batch.error = QStringLiteral("This folder isn't in %1.").arg(name);
    batch.locked = listing.locked;
    if (!batch.error.isEmpty()) {
        promise.addResult(batch);
        return;
    }
    for (const archivefs::Entry &e : here) {
        FileItem it;
        it.name = e.path.mid(e.path.lastIndexOf(QLatin1Char('/')) + 1);
        it.path = archivefs::address(at->archive, e.path);
        it.dir = e.dir;
        it.size = e.size;
        it.modified = e.modified;
        it.hidden = it.name.startsWith(QLatin1Char('.'));
        if (e.dir) {
            it.icon = QStringLiteral("folder");
            it.mime = QStringLiteral("inode/directory");
        } else {
            const QMimeType t = db.mimeTypeForFile(it.name, QMimeDatabase::MatchExtension);
            it.mime = t.name();
            it.icon = t.iconName();
        }
        batch.items << it;
    }
    promise.addResult(batch);
}

void read(QPromise<FolderBatch> &promise, const QString &folder, int firstMs, int firstCount)
{
    promise.start();
    if (folder == recent::kPlace)
        return readRecent(promise);
    if (folder == trash::kPlace)
        return readTrash(promise);
    if (folder == recentfolders::kPlace)
        return readRecentFolders(promise);
    if (changed::isPlace(folder))
        return readChanged(promise, folder);
    if (folder == starred::kPlace) {
        FolderBatch all;
        all.items = starred::items();
        all.done = true;
        promise.addResult(all);
        return;
    }
    if (archivefs::isAddress(folder))
        return readArchive(promise, folder);
    const QFileInfo info(folder);
    FolderBatch batch;
    if (!info.isDir())
        batch.error = QStringLiteral("This folder doesn't exist any more.");
    else if (!info.isReadable())
        batch.error = QStringLiteral("You aren't allowed to look inside this folder.");
    if (!batch.error.isEmpty()) {
        batch.done = true;
        promise.addResult(batch);
        return;
    }
    QElapsedTimer clock;
    clock.start();
    bool first = true;
    int seen = 0;
    romart::Covers covers(folder);
    // Folders say how many things they hold, unless this is a network drive or one is mounted
    // on the folder itself (each look there is a round trip, and a dead one never answers).
    const QStringList slow = mounts::slowPoints();
    const bool countHere = !mounts::isSlow(folder);
    QDirIterator it(folder, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    while (it.hasNext()) {
        if (promise.isCanceled())
            return;
        it.next();
        const QFileInfo fi = it.fileInfo();
        const bool sniff = ++seen <= kMaxSniffed;
        batch.items << readItem(fi, !sniff, countHere && sniff && fi.isDir() && !slow.contains(fi.absoluteFilePath()));
        const FileItem &item = batch.items.constLast();
        covers.add(item.name, item.path, item.dir, item.game, item.modified);
        if (first && (batch.items.size() >= firstCount || clock.elapsed() >= firstMs)) {
            promise.addResult(std::exchange(batch, {}));
            first = false;
        }
    }
    if (!mounts::isSlow(folder))
        batch.art = covers.covers(&batch.artDirs);
    batch.done = true;
    batch.writable = info.isWritable();
    promise.addResult(batch);
}

void search(QPromise<FolderBatch> &promise, const QString &folder, const QString &text, bool hidden, int depth,
            int limit, const narrow::Narrow &only)
{
    promise.start();
    const QDateTime now = QDateTime::currentDateTime();
    QFile mi(QStringLiteral("/proc/self/mountinfo"));
    const QList<mounts::Mount> table =
        mi.open(QIODevice::ReadOnly) ? mounts::parse(QString::fromUtf8(mi.readAll())) : QList<mounts::Mount>();
    const QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | (hidden ? QDir::Hidden : QDir::Filters());
    QList<std::pair<QString, int>> queue{{folder, 0}};
    FolderBatch batch;
    int found = 0;
    QElapsedTimer clock;
    clock.start();
    for (qsizetype q = 0; q < queue.size() && found < limit; ++q) {
        const auto [dir, level] = queue[q];
        QDirIterator it(dir, filters);
        while (it.hasNext() && found < limit) {
            if (promise.isCanceled())
                return;
            it.next();
            const QFileInfo fi = it.fileInfo();
            const bool enter = fi.isDir() && !fi.isSymLink() && level + 1 < depth
                               && !mounts::isSlowType(mounts::typeOf(fi.absoluteFilePath(), table));
            if (enter)
                queue.append({fi.absoluteFilePath(), level + 1});
            if (level == 0 || !fi.fileName().contains(text, Qt::CaseInsensitive))
                continue;
            FileItem item = readItem(fi, true);
            if (only.any() && !narrow::passes(item, only, now))
                continue;
            item.where = dir.mid(folder.size() + (folder.endsWith(QLatin1Char('/')) ? 0 : 1));
            batch.items << item;
            ++found;
            if (clock.elapsed() >= 150) {
                promise.addResult(std::exchange(batch, {}));
                clock.restart();
            }
        }
    }
    batch.done = true;
    promise.addResult(batch);
}

} // namespace

QFuture<FolderBatch> searchBelow(const QString &folder, const QString &text, bool hidden, int depth, int limit,
                                 const narrow::Narrow &only)
{
    return QtConcurrent::run(loadPool(), search, folder, text, hidden, depth, limit, only);
}

QString ownerName(uint id)
{
    static QHash<uint, QString> names;
    static QMutex lock;
    QMutexLocker hold(&lock);
    if (const auto n = names.constFind(id); n != names.constEnd())
        return *n;
    struct passwd pw;
    struct passwd *found = nullptr;
    char buf[1024];
    const QString name = getpwuid_r(id, &pw, buf, sizeof buf, &found) == 0 && found ? QString::fromLocal8Bit(pw.pw_name) : QString::number(id);
    names.insert(id, name);
    return name;
}

QString permsText(int perms)
{
    const QFile::Permissions p(perms);
    const auto bit = [&](QFile::Permission f, char c) { return p.testFlag(f) ? QLatin1Char(c) : QLatin1Char('-'); };
    return QString() + bit(QFile::ReadOwner, 'r') + bit(QFile::WriteOwner, 'w') + bit(QFile::ExeOwner, 'x')
           + bit(QFile::ReadGroup, 'r') + bit(QFile::WriteGroup, 'w') + bit(QFile::ExeGroup, 'x')
           + bit(QFile::ReadOther, 'r') + bit(QFile::WriteOther, 'w') + bit(QFile::ExeOther, 'x');
}

/// The names in `folder`, up to `cap` (a folder of a million files is not read to its end).
static int countIn(const QString &folder, int cap = 10000)
{
    QDirIterator it(folder, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    int n = 0;
    while (n < cap && it.hasNext()) {
        it.next();
        ++n;
    }
    return n;
}

FileItem readItem(const QFileInfo &fi, bool cheap, bool counting)
{
    static thread_local QMimeDatabase db;
    FileItem it;
    it.name = fi.fileName();
    it.path = fi.absoluteFilePath();
    it.dir = fi.isDir();
    it.size = it.dir ? 0 : fi.size();
    it.modified = fi.lastModified();
    it.created = fi.birthTime();
    it.ownerId = fi.ownerId();
    it.perms = int(fi.permissions());
    it.hidden = it.name.startsWith(QLatin1Char('.'));
    it.link = fi.isSymLink();
    if (it.link) {
        it.target = fi.readSymLink();
        it.broken = !fi.exists();
    }
    if (it.dir) {
        it.icon = QStringLiteral("folder");
        it.mime = QStringLiteral("inode/directory");
        // How many things it holds, for the Size column: a look at its names only, and not
        // on a network drive, where each look is a round trip.
        if (counting) {
            it.count = countIn(it.path);
            if (const QString own = folderlook::iconOf(it.path); !own.isEmpty())
                it.icon = own; // the colour or symbol it was given (folderlook.h)
        }
    } else {
        const QMimeType t = db.mimeTypeForFile(fi, cheap ? QMimeDatabase::MatchExtension : QMimeDatabase::MatchDefault);
        it.mime = t.name();
        it.icon = t.iconName();
        it.game = romart::isGame(it.path, it.icon);
        it.thumb = it.game || thumbs::canThumb(it.mime);
    }
    return it;
}

void setCovers(QList<FileItem> &items, const QHash<QString, QString> &art)
{
    if (art.isEmpty())
        return;
    for (FileItem &it : items)
        if (it.game)
            it.art = art.value(it.path);
}

QFuture<FolderBatch> loadFolder(const QString &folder, int firstMs, int firstCount)
{
    return QtConcurrent::run(loadPool(), read, folder, firstMs, firstCount);
}

} // namespace uqportal
