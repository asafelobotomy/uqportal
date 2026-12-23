// Jobs' small changes, done at once on the caller's thread: rename, new file and folder, trash,
// restore and delete for good. Each one that can be undone is remembered with how to do it again.
#include "jobs.h"

#include "fileops.h"
#include "journal.h"
#include "places.h"
#include "trash.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>

namespace uqportal {

using transfer::Step;

QString Jobs::countOf(qsizetype n, const QString &one)
{
    return n == 1 ? QStringLiteral("“%1”").arg(one) : QStringLiteral("%1 items").arg(n);
}

QString Jobs::rename(const QString &path, const QString &name)
{
    const QFileInfo fi(path);
    const QString err = FileOps().rename(path, name);
    if (err.isEmpty() && fi.fileName() != name)
        remember(QStringLiteral("Rename of “%1”").arg(fi.fileName()),
                 {{Step::Moved, path, fi.absolutePath() + QLatin1Char('/') + name, -1, {}}},
                 [this, path, name] { return rename(path, name); });
    return err;
}

QString Jobs::renameMany(const QStringList &paths, const QStringList &names)
{
    if (paths.size() != names.size())
        return QStringLiteral("Couldn't rename: the list changed meanwhile.");
    // Every new name must be good and free before anything moves.
    QSet<QString> targets;
    for (int i = 0; i < paths.size(); ++i) {
        const QFileInfo fi(paths.at(i));
        const QString bad = nameProblem(names.at(i));
        if (!bad.isEmpty())
            return bad;
        const QString dest = fi.absolutePath() + QLatin1Char('/') + names.at(i);
        if (targets.contains(dest))
            return QStringLiteral("Two of them would be called “%1”.").arg(names.at(i));
        targets.insert(dest);
        if (dest != fi.absoluteFilePath() && QFileInfo::exists(dest))
            return QStringLiteral("“%1” is already here.").arg(names.at(i));
    }
    QList<Step> steps;
    QString err;
    for (int i = 0; i < paths.size() && err.isEmpty(); ++i) {
        const QFileInfo fi(paths.at(i));
        if (fi.fileName() == names.at(i))
            continue;
        err = FileOps().rename(paths.at(i), names.at(i));
        if (err.isEmpty())
            steps << Step{Step::Moved, paths.at(i), fi.absolutePath() + QLatin1Char('/') + names.at(i), -1, {}};
    }
    if (!steps.isEmpty())
        remember(QStringLiteral("Rename of ") + countOf(steps.size(), QFileInfo(steps.first().from).fileName()), steps,
                 [this, paths, names] { return renameMany(paths, names); });
    return err;
}

QString Jobs::newFile(const QString &folder, const QString &name, const QString &from)
{
    const QString err = FileOps().newFile(folder, name, from);
    if (err.isEmpty())
        remember(QStringLiteral("New file “%1”").arg(name), {{Step::Created, QString(), QDir(folder).filePath(name), -1, {}}},
                 [this, folder, name, from] { return newFile(folder, name, from); });
    return err;
}

QString Jobs::newFileWith(const QString &folder, const QString &name, const QByteArray &data)
{
    if (!QFileInfo(folder).isDir() || !QFileInfo(folder).isWritable())
        return QStringLiteral("You can't put files in this folder.");
    const QString free = transfer::freeName(folder, name);
    const QString path = QDir(folder).filePath(free);
    QFile f(path);
    if (free.isEmpty() || !f.open(QIODevice::WriteOnly | QIODevice::NewOnly) || f.write(data) != data.size()) {
        f.remove();
        return QStringLiteral("Couldn't write “%1” here.").arg(name);
    }
    f.close();
    remember(QStringLiteral("New file “%1”").arg(free), {{Step::Created, QString(), path, -1, {}}},
             [this, folder, name, data] { return newFileWith(folder, name, data); });
    emit made({path}, folder);
    return QString();
}

QString Jobs::newFolder(const QString &folder, const QString &name)
{
    const QString err = Fs().makeFolder(folder, name);
    if (err.isEmpty())
        remember(QStringLiteral("New folder “%1”").arg(name),
                 {{Step::Created, QString(), QDir(folder).filePath(name), -1, {}}},
                 [this, folder, name] { return newFolder(folder, name); });
    return err;
}

QString Jobs::trash(const QStringList &paths)
{
    QList<Step> steps;
    QStringList failed;
    for (const QString &p : paths) {
        if (!journal::trash(p, &steps))
            failed << QFileInfo(p).fileName();
    }
    if (!steps.isEmpty())
        remember(QStringLiteral("Move to trash of ") + countOf(steps.size(), QFileInfo(steps.first().from).fileName()),
                 steps, [this, paths] { return trash(paths); });
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't move %1 to the trash.").arg(countOf(failed.size(), failed.first()));
}

QString Jobs::restore(const QStringList &inTrash)
{
    QStringList taken, lost;
    for (const QString &p : inTrash) {
        const QString original = trash::originalOf(p);
        if (original.isEmpty())
            lost << QFileInfo(p).fileName();
        else if (!journal::restore(p, original))
            taken << QFileInfo(original).fileName();
    }
    if (!taken.isEmpty())
        return QStringLiteral("%1 wasn't put back: something else has its name now. Move that away and try again.")
            .arg(countOf(taken.size(), taken.first()));
    if (!lost.isEmpty())
        return QStringLiteral("The trash no longer knows where %1 came from. Cut it and paste it where you want it.")
            .arg(countOf(lost.size(), lost.first()));
    return QString();
}

QString Jobs::erase(const QStringList &inTrash)
{
    QStringList failed;
    for (const QString &p : inTrash)
        if (!trash::erase(p))
            failed << QFileInfo(p).fileName();
    return failed.isEmpty() ? QString()
                            : QStringLiteral("Couldn't delete %1.").arg(countOf(failed.size(), failed.first()));
}

QString Jobs::emptyTrash()
{
    const int left = trash::emptyAll();
    return left == 0 ? QString() : QStringLiteral("Couldn't delete %1 from the trash.").arg(countOf(left, QStringLiteral("one item")));
}

QString Jobs::removeForGood(const QStringList &paths)
{
    const QString home = QDir::cleanPath(QDir::homePath());
    for (const QString &p : paths) {
        const QString clean = QDir::cleanPath(p);
        if (!QDir::isAbsolutePath(clean) || clean == home || clean.lastIndexOf(QLatin1Char('/')) == 0)
            return QStringLiteral("uQportal doesn't delete “%1” for good.").arg(clean);
    }
    QStringList failed;
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        const bool ok = fi.isDir() && !fi.isSymLink() ? QDir(p).removeRecursively() : QFile::remove(p);
        if (!ok)
            failed << fi.fileName();
    }
    emit undoChanged(); // nothing new to undo, but the folder changed: views of it read it again
    return failed.isEmpty() ? QString()
                            : QStringLiteral("Couldn't delete %1.").arg(countOf(failed.size(), failed.first()));
}

} // namespace uqportal
