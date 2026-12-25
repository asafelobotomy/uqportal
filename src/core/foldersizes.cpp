#include "foldersizes.h"

#include "mounts.h"

#include <QDateTime>
#include <QFile>
#include <QVariantMap>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace uqportal {

namespace foldersizes {

// The disk serves everyone else first (ioprio_set: this thread, the idle class).
static void beIdle()
{
    static thread_local bool done = false;
    if (!done)
        syscall(SYS_ioprio_set, 1, 0, 3 << 13);
    done = true;
}

Sum measure(const QString &folder, int levels, const QSet<QString> &skip, const std::atomic_bool &stop)
{
    Sum sum;
    dev_t drive = 0;
    // Folders on a list of our own: their depth is known, and no stack grows with it.
    QList<std::pair<QByteArray, int>> todo{{QFile::encodeName(folder), 1}};
    while (!todo.isEmpty()) {
        const auto [path, level] = todo.takeLast();
        const int fd = open(path.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        struct stat st;
        if (fd < 0 || fstat(fd, &st) != 0) {
            if (fd >= 0)
                close(fd);
            sum.whole = false;
            continue;
        }
        if (level == 1)
            drive = st.st_dev;
        DIR *dir = st.st_dev == drive ? fdopendir(fd) : nullptr;
        if (!dir) { // another drive or a snapshot: not part of what this folder holds
            close(fd);
            continue;
        }
        const QByteArray base = path == "/" ? path : path + '/';
        while (const dirent *e = readdir(dir)) {
            if (stop.load(std::memory_order_relaxed)) {
                closedir(dir);
                return {0, false};
            }
            if (qstrcmp(e->d_name, ".") == 0 || qstrcmp(e->d_name, "..") == 0 || e->d_type == DT_LNK)
                continue;
            // A network drive's own folder isn't even looked at: that alone can hang.
            if ((e->d_type == DT_DIR || e->d_type == DT_UNKNOWN) && !skip.isEmpty()
                && skip.contains(QFile::decodeName(base + e->d_name)))
                continue;
            bool isDir = e->d_type == DT_DIR;
            if (!isDir) {
                struct stat f;
                if (fstatat(fd, e->d_name, &f, AT_SYMLINK_NOFOLLOW) != 0)
                    continue;
                isDir = S_ISDIR(f.st_mode);
                if (S_ISREG(f.st_mode))
                    sum.bytes += f.st_size;
            }
            if (isDir && (levels == 0 || level < levels))
                todo.append({base + e->d_name, level + 1});
            else if (isDir)
                sum.whole = false;
        }
        closedir(dir);
    }
    return sum;
}

int levelsOf(const QString &setting)
{
    if (setting == QLatin1String("all"))
        return 0;
    bool ok = false;
    const int n = setting.toInt(&ok);
    return ok && n > 0 ? n : -1;
}

} // namespace foldersizes

FolderSizes::FolderSizes(QObject *parent) : QObject(parent), m_stop(std::make_shared<std::atomic_bool>(false))
{
    m_pool.setMaxThreadCount(2);
    m_pool.setThreadPriority(QThread::IdlePriority);
    m_tell.setSingleShot(true);
    m_tell.setInterval(150);
    connect(&m_tell, &QTimer::timeout, this, [this] {
        ++m_revision;
        emit changed();
    });
}

FolderSizes::~FolderSizes()
{
    m_stop->store(true);
    m_pool.waitForDone();
}

void FolderSizes::setSetting(const QString &value)
{
    const int levels = foldersizes::levelsOf(value);
    if (levels == m_levels)
        return;
    m_levels = levels;
    m_known.clear();
    dropWork();
    m_tell.start(0);
}

void FolderSizes::dropWork()
{
    m_stop->store(true);
    m_stop = std::make_shared<std::atomic_bool>(false);
    m_queue.clear();
    m_asked.clear();
    m_running = 0;
}

void FolderSizes::moved()
{
    // Coming back to a folder after a while counts it again; going to and fro doesn't.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_roundAt > 60000) {
        ++m_round;
        m_roundAt = now;
    }
    if (m_asked.isEmpty())
        return;
    dropWork();
    m_tell.start(); // rows still on show (the other side, another window) ask again
}

void FolderSizes::outdate()
{
    ++m_round;
    m_roundAt = QDateTime::currentMSecsSinceEpoch();
    dropWork();
    m_tell.start();
}

qint64 FolderSizes::bytesOf(const QString &folder)
{
    if (!on() || !folder.startsWith(QLatin1Char('/')))
        return -1;
    const auto known = m_known.constFind(folder);
    const bool have = known != m_known.constEnd();
    if ((!have || known->round != m_round) && !m_asked.contains(folder)) {
        m_asked.insert(folder);
        m_queue << folder;
        // Not from inside the binding that asked.
        QMetaObject::invokeMethod(this, &FolderSizes::next, Qt::QueuedConnection);
    }
    // Nothing found and not all of it seen: a folder closed to us, not an empty one.
    return have && (known->sum.whole || known->sum.bytes > 0) ? known->sum.bytes : -1;
}

QVariantMap FolderSizes::of(const QString &folder)
{
    const qint64 bytes = bytesOf(folder);
    return {{QStringLiteral("known"), bytes >= 0},
            {QStringLiteral("bytes"), double(bytes)},
            {QStringLiteral("whole"), bytes >= 0 && m_known.value(folder).sum.whole}};
}

void FolderSizes::next()
{
    while (m_running < m_pool.maxThreadCount() && !m_queue.isEmpty()) {
        const QString folder = m_queue.takeFirst();
        ++m_running;
        m_pool.start([this, folder, stop = m_stop, levels = m_levels, round = m_round] {
            foldersizes::beIdle();
            const QStringList slow = mounts::slowPoints();
            foldersizes::Sum sum{0, false};
            if (!mounts::isSlow(folder))
                sum = foldersizes::measure(folder, levels, QSet<QString>(slow.begin(), slow.end()), *stop);
            // `this` outlives the pool's threads (~FolderSizes waits for them).
            QMetaObject::invokeMethod(this, [this, folder, round, sum, stop] {
                if (!stop->load())
                    done(folder, round, sum);
            }, Qt::QueuedConnection);
        });
    }
}

void FolderSizes::done(const QString &folder, int round, foldersizes::Sum sum)
{
    --m_running;
    m_asked.remove(folder);
    if (m_known.size() > 20000)
        m_known.clear();
    m_known.insert(folder, {sum, round});
    if (!m_tell.isActive())
        m_tell.start();
    next();
    if (m_asked.isEmpty())
        emit settled();
}

} // namespace uqportal
