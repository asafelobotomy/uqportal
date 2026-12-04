#include "insidesearch.h"
#include "mounts.h"

#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QPromise>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

namespace uqportal::inside {

namespace {

// One search at a time reads the disk; the next one waits for the cancelled one to stop.
QThreadPool *pool()
{
    static QThreadPool *p = [] {
        auto *made = new QThreadPool;
        made->setMaxThreadCount(2);
        return made;
    }();
    return p;
}

void run(QPromise<FolderBatch> &promise, const QString &folder, const QString &text, bool hidden, int depth, int limit)
{
    promise.start();
    QFile mi(QStringLiteral("/proc/self/mountinfo"));
    const QList<mounts::Mount> table =
        mi.open(QIODevice::ReadOnly) ? mounts::parse(QString::fromUtf8(mi.readAll())) : QList<mounts::Mount>();
    const QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | (hidden ? QDir::Hidden : QDir::Filters());
    QList<std::pair<QString, int>> queue{{folder, 0}};
    FolderBatch batch;
    int found = 0;
    int files = 0;
    qint64 read = 0;
    QElapsedTimer clock;
    clock.start();
    for (qsizetype q = 0; q < queue.size() && found < limit && files < kMaxFiles && read < kMaxRead; ++q) {
        const auto [dir, level] = queue[q];
        QDirIterator it(dir, filters);
        while (it.hasNext() && found < limit && files < kMaxFiles && read < kMaxRead) {
            if (promise.isCanceled())
                return;
            it.next();
            const QFileInfo fi = it.fileInfo();
            if (fi.isDir()) {
                if (!fi.isSymLink() && level + 1 < depth && !skipFolder(fi.fileName())
                    && !mounts::isSlowType(mounts::typeOf(fi.absoluteFilePath(), table)))
                    queue.append({fi.absoluteFilePath(), level + 1});
                continue;
            }
            if (!fi.isFile() || fi.size() == 0 || fi.size() > kMaxFile)
                continue;
            QFile f(fi.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly))
                continue;
            ++files;
            const QByteArray data = f.readAll();
            read += data.size();
            const QString line = matchLine(data, text);
            if (line.isEmpty())
                continue;
            FileItem item = readItem(fi, true);
            item.line = line;
            if (level > 0)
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

QString matchLine(const QByteArray &data, const QString &text)
{
    if (text.isEmpty() || data.left(8192).contains('\0'))
        return {};
    const QString all = QString::fromUtf8(data);
    const qsizetype at = all.indexOf(text, 0, Qt::CaseInsensitive);
    if (at < 0)
        return {};
    qsizetype from = all.lastIndexOf(QLatin1Char('\n'), at) + 1;
    qsizetype to = all.indexOf(QLatin1Char('\n'), at);
    if (to < 0)
        to = all.size();
    // The row has little room: a find further into the line starts the text, and a long line is cut.
    const bool cutFront = at - from > 12;
    if (cutFront)
        from = at;
    const bool cutBack = to - from > 120;
    if (cutBack)
        to = from + 120;
    QString line = all.mid(from, to - from).simplified();
    if (cutFront)
        line.prepend(QStringLiteral("…"));
    if (cutBack)
        line.append(QStringLiteral("…"));
    return line;
}

bool skipFolder(const QString &name)
{
    static const QStringList heavy = {QStringLiteral("node_modules"), QStringLiteral(".git"), QStringLiteral(".cache"),
                                      QStringLiteral("target"),       QStringLiteral(".cargo"),
                                      QStringLiteral(".local"),       QStringLiteral("__pycache__")};
    return heavy.contains(name);
}

QFuture<FolderBatch> search(const QString &folder, const QString &text, bool hidden, int depth, int limit)
{
    return QtConcurrent::run(pool(), run, folder, text, hidden, depth, limit);
}

} // namespace uqportal::inside
