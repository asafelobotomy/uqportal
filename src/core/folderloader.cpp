#include "folderloader.h"
#include "mounts.h"
#include "recent.h"
#include "trash.h"
#include "thumbnails.h"

#include <QDirIterator>
#include <QFile>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QPromise>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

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

void read(QPromise<FolderBatch> &promise, const QString &folder, int firstMs, int firstCount)
{
    promise.start();
    if (folder == recent::kPlace)
        return readRecent(promise);
    if (folder == trash::kPlace)
        return readTrash(promise);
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
    QDirIterator it(folder, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    while (it.hasNext()) {
        if (promise.isCanceled())
            return;
        it.next();
        batch.items << readItem(it.fileInfo(), ++seen > kMaxSniffed);
        if (first && (batch.items.size() >= firstCount || clock.elapsed() >= firstMs)) {
            promise.addResult(std::exchange(batch, {}));
            first = false;
        }
    }
    batch.done = true;
    batch.writable = info.isWritable();
    promise.addResult(batch);
}

void search(QPromise<FolderBatch> &promise, const QString &folder, const QString &text, bool hidden, int depth,
            int limit)
{
    promise.start();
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

QFuture<FolderBatch> searchBelow(const QString &folder, const QString &text, bool hidden, int depth, int limit)
{
    return QtConcurrent::run(loadPool(), search, folder, text, hidden, depth, limit);
}

FileItem readItem(const QFileInfo &fi, bool cheap)
{
    static thread_local QMimeDatabase db;
    FileItem it;
    it.name = fi.fileName();
    it.path = fi.absoluteFilePath();
    it.dir = fi.isDir();
    it.size = it.dir ? 0 : fi.size();
    it.modified = fi.lastModified();
    it.hidden = it.name.startsWith(QLatin1Char('.'));
    if (it.dir) {
        it.icon = QStringLiteral("folder");
        it.mime = QStringLiteral("inode/directory");
    } else {
        const QMimeType t = db.mimeTypeForFile(fi, cheap ? QMimeDatabase::MatchExtension : QMimeDatabase::MatchDefault);
        it.mime = t.name();
        it.icon = t.iconName();
        it.thumb = thumbs::canThumb(it.mime);
    }
    return it;
}

QFuture<FolderBatch> loadFolder(const QString &folder, int firstMs, int firstCount)
{
    return QtConcurrent::run(loadPool(), read, folder, firstMs, firstCount);
}

} // namespace uqportal
