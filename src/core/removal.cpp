#include "removal.h"

#include "trash.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace uqportal::removal {

namespace {

bool stopped(const transfer::Hooks &hooks)
{
    return hooks.cancelled && hooks.cancelled();
}

QString couldnt(const QStringList &failed)
{
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't delete %1.").arg(failed.size() == 1 ? QStringLiteral("“%1”").arg(failed.first())
                                                                          : QStringLiteral("%1 items").arg(failed.size()));
}

} // namespace

bool tree(const QString &path, const transfer::Hooks &hooks)
{
    if (stopped(hooks))
        return false;
    const QFileInfo fi(path);
    if (hooks.progress)
        hooks.progress(0, 0, fi.fileName());
    if (fi.isSymLink() || !fi.isDir())
        return QFile::remove(path);
    bool ok = true;
    const QDir dir(path);
    for (const QString &e : dir.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
        if (stopped(hooks))
            return false;
        ok = tree(dir.filePath(e), hooks) && ok;
    }
    return ok && QDir().rmdir(path);
}

transfer::Result run(What what, const QStringList &paths, const transfer::Hooks &hooks)
{
    transfer::Result r;
    const trash::Remover remove = [&hooks](const QString &p) { return tree(p, hooks); };
    if (what == What::WholeTrash) {
        const int left = trash::emptyAll(remove);
        if (left > 0 && !stopped(hooks))
            r.error = QStringLiteral("Couldn't delete %1 from the trash.").arg(left == 1 ? QStringLiteral("one item")
                                                                                        : QStringLiteral("%1 items").arg(left));
    } else {
        QStringList failed;
        for (const QString &p : paths) {
            if (stopped(hooks))
                break;
            const bool ok = what == What::FromTrash ? trash::erase(p, remove) : tree(p, hooks);
            if (!ok && !stopped(hooks))
                failed << QFileInfo(p).fileName();
        }
        r.error = couldnt(failed);
    }
    r.cancelled = stopped(hooks);
    return r;
}

} // namespace uqportal::removal
