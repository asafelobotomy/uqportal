#include "journal.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace uqportal::journal {

using transfer::Step;

namespace {

bool present(const QString &path)
{
    const QFileInfo fi(path);
    return fi.exists() || fi.isSymLink();
}

/// Removes what a step made, if it is still as the step left it; otherwise trashes it.
bool takeAway(const Step &s)
{
    const QFileInfo fi(s.to);
    if (!present(s.to))
        return true;
    if (fi.isSymLink())
        return QFile::remove(s.to);
    if (fi.isDir()) {
        if (QDir(s.to).isEmpty())
            return QDir().rmdir(s.to);
        return transfer::trashItem(s.to);
    }
    const bool untouched = s.kind == Step::Created ? fi.size() == 0
                                                   : fi.size() == s.size && fi.lastModified() == s.modified;
    return untouched ? QFile::remove(s.to) : transfer::trashItem(s.to);
}

} // namespace

bool trash(const QString &path, QList<Step> *steps)
{
    QString inTrash;
    if (!transfer::trashItem(path, &inTrash))
        return false;
    if (steps)
        steps->append({Step::Trashed, path, inTrash, -1, {}});
    return true;
}

bool restore(const QString &inTrash, const QString &original)
{
    if (present(original) || !present(inTrash))
        return false;
    QDir().mkpath(QFileInfo(original).absolutePath());
    if (!transfer::moveItem(inTrash, original))
        return false;
    // <trash>/files/<name> has its record at <trash>/info/<name>.trashinfo.
    const QFileInfo fi(inTrash);
    QFile::remove(fi.absolutePath() + QStringLiteral("/../info/") + fi.fileName() + QStringLiteral(".trashinfo"));
    return true;
}

QString undo(const QList<Step> &steps)
{
    QStringList left;
    for (auto it = steps.crbegin(); it != steps.crend(); ++it) {
        bool ok = false;
        switch (it->kind) {
        case Step::Copied:
        case Step::Created:
            ok = takeAway(*it);
            break;
        case Step::Moved:
            ok = present(it->to) && !present(it->from) && transfer::moveItem(it->to, it->from);
            break;
        case Step::Trashed:
            ok = restore(it->to, it->from);
            break;
        }
        if (!ok)
            left << QFileInfo(it->kind == Step::Trashed || it->kind == Step::Moved ? it->from : it->to).fileName();
    }
    if (left.isEmpty())
        return QString();
    return QStringLiteral("Couldn't undo %1: %2 changed since.")
        .arg(left.size() == 1 ? QStringLiteral("“%1”").arg(left.first()) : QStringLiteral("%1 items").arg(left.size()),
             left.size() == 1 ? QStringLiteral("it has") : QStringLiteral("they have"));
}

} // namespace uqportal::journal
