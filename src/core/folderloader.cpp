#include "folderloader.h"
#include "thumbnails.h"

#include <QDirIterator>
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

void read(QPromise<FolderBatch> &promise, const QString &folder, int firstMs, int firstCount)
{
    promise.start();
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

} // namespace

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
