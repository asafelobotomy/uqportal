#include "fileops.h"

#include "config.h"
#include "places.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>

namespace uqportal {

namespace {

QString bookmarksFile()
{
    QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!QDir::isAbsolutePath(cfg))
        cfg = QDir::homePath() + QStringLiteral("/.config");
    return cfg + QStringLiteral("/gtk-3.0/bookmarks");
}

QString readAll(const QString &file)
{
    QFile f(file);
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

} // namespace

QString FileOps::freeName(const QString &folder, const QString &name)
{
    const QDir dir(folder);
    if (!QFileInfo::exists(dir.filePath(name)))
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
        if (!QFileInfo::exists(dir.filePath(candidate)))
            return candidate;
    }
    return QString();
}

bool FileOps::copyTree(const QString &from, const QString &to)
{
    const QFileInfo fi(from);
    if (fi.isSymLink())
        return QFile::link(fi.symLinkTarget(), to);
    if (!fi.isDir())
        return QFile::copy(from, to);
    if (!QDir().mkdir(to))
        return false;
    bool ok = true;
    const QDir src(from);
    for (const QString &e : src.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
        ok = copyTree(src.filePath(e), to + QLatin1Char('/') + e) && ok;
    return ok;
}

QString FileOps::run(const QStringList &paths, const QString &folder, bool move)
{
    if (!QFileInfo(folder).isDir() || !QFileInfo(folder).isWritable())
        return QStringLiteral("You can't put files in this folder.");
    const QString target = QDir(folder).canonicalPath();
    QStringList failed;
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        if (!fi.exists() && !fi.isSymLink()) {
            failed << fi.fileName();
            continue;
        }
        const QString src = fi.canonicalFilePath();
        // A folder can't go inside itself.
        if (fi.isDir() && (target == src || target.startsWith(src + QLatin1Char('/')))) {
            failed << fi.fileName();
            continue;
        }
        // Moving something to where it already is does nothing.
        if (move && fi.absolutePath() == target)
            continue;
        const QString name = freeName(target, fi.fileName());
        const QString dest = target + QLatin1Char('/') + name;
        bool ok = false;
        if (move)
            ok = QFile::rename(p, dest) || (copyTree(p, dest) && (fi.isDir() ? QDir(p).removeRecursively() : QFile::remove(p)));
        else
            ok = copyTree(p, dest);
        if (!ok)
            failed << fi.fileName();
    }
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't %1 %2.").arg(move ? QStringLiteral("move") : QStringLiteral("copy"),
                                                   failed.size() == 1 ? QStringLiteral("“%1”").arg(failed.first())
                                                                      : QStringLiteral("%1 items").arg(failed.size()));
}

bool FileOps::transfer(const QStringList &paths, const QString &folder, bool move)
{
    if (m_busy || paths.isEmpty())
        return false;
    m_busy = true;
    emit busyChanged();
    auto *watch = new QFutureWatcher<QString>(this);
    connect(watch, &QFutureWatcher<QString>::finished, this, [this, watch, folder] {
        m_busy = false;
        emit busyChanged();
        emit finished(watch->result(), folder);
        watch->deleteLater();
    });
    watch->setFuture(QtConcurrent::run([paths, folder, move] { return run(paths, folder, move); }));
    return true;
}

QString FileOps::rename(const QString &path, const QString &name) const
{
    const QString bad = nameProblem(name);
    if (!bad.isEmpty())
        return bad;
    const QFileInfo fi(path);
    if (fi.fileName() == name)
        return QString();
    const QString dest = fi.absolutePath() + QLatin1Char('/') + name;
    if (QFileInfo::exists(dest))
        return QStringLiteral("“%1” is already here.").arg(name);
    if (!QFile::rename(path, dest))
        return QStringLiteral("Couldn't rename “%1”: you may not be allowed to change this folder.").arg(fi.fileName());
    return QString();
}

QString FileOps::newFile(const QString &folder, const QString &name) const
{
    const QString bad = nameProblem(name);
    if (!bad.isEmpty())
        return bad;
    QFile f(QDir(folder).filePath(name));
    if (f.exists())
        return QStringLiteral("“%1” is already here.").arg(name);
    if (!f.open(QIODevice::NewOnly | QIODevice::WriteOnly))
        return QStringLiteral("Couldn't make “%1” here: you may not be allowed to change this folder.").arg(name);
    return QString();
}

QString FileOps::trash(const QStringList &paths) const
{
    QStringList failed;
    for (const QString &p : paths) {
        QString where;
        if (!QFile::moveToTrash(p, &where))
            failed << QFileInfo(p).fileName();
    }
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't move %1 to the trash.")
        .arg(failed.size() == 1 ? QStringLiteral("“%1”").arg(failed.first()) : QStringLiteral("%1 items").arg(failed.size()));
}

bool FileOps::isBookmarked(const QString &folder) const
{
    const QString url = QUrl::fromLocalFile(folder).toString(QUrl::FullyEncoded);
    for (const QString &line : readAll(bookmarksFile()).split(QLatin1Char('\n')))
        if (line.section(QLatin1Char(' '), 0, 0) == url)
            return true;
    return false;
}

QString FileOps::bookmark(const QString &folder)
{
    if (isBookmarked(folder))
        return QString();
    QString text = readAll(bookmarksFile());
    if (!text.isEmpty() && !text.endsWith(QLatin1Char('\n')))
        text += QLatin1Char('\n');
    text += QUrl::fromLocalFile(folder).toString(QUrl::FullyEncoded) + QLatin1Char('\n');
    if (!config::writeAtomically(bookmarksFile(), text.toUtf8()))
        return QStringLiteral("Couldn't write %1.").arg(bookmarksFile());
    emit bookmarksChanged();
    return QString();
}

} // namespace uqportal
