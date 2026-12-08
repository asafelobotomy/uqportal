#include "opener.h"

#include "execline.h"
#include "mimeapps.h"
#include "servicemenus.h"
#include "terminal.h"

#include <QFileInfo>
#include <QProcess>

namespace uqportal {

namespace {

QString folderOf(const QStringList &paths)
{
    return paths.isEmpty() ? QString() : QFileInfo(paths.first()).absolutePath();
}

bool run(const apps::Entry &e, const QStringList &paths)
{
    const QString file = apps::fileFor(e.id);
    return execline::start(execline::commands(e.exec, paths, {e.name, e.icon, file}), e.terminal, folderOf(paths));
}

} // namespace

QVariantList Opener::appsFor(const QString &mime) const
{
    QVariantList out;
    for (const apps::Entry &e : mimeapps::appsFor(mime))
        out << apps::toMap(e);
    return out;
}

bool Opener::open(const QStringList &paths, const QString &mime) const
{
    const QList<apps::Entry> list = mimeapps::appsFor(mime);
    return !list.isEmpty() && !paths.isEmpty() && run(list.first(), paths);
}

bool Opener::openWith(const QString &id, const QStringList &paths) const
{
    for (const apps::Entry &e : mimeapps::installed())
        if (e.id == id)
            return !e.removed && !paths.isEmpty() && run(e, paths);
    return false;
}

bool Opener::setDefault(const QString &mime, const QString &id) const { return mimeapps::setDefault(mime, id); }

QVariantList Opener::actionsFor(const QStringList &mimes, const QVariantList &dirs) const
{
    QList<QStringList> chains;
    QList<bool> areDirs;
    for (int i = 0; i < mimes.size(); ++i) {
        chains << mimeapps::chain(mimes.at(i));
        areDirs << dirs.value(i).toBool();
    }
    QVariantList out;
    for (const servicemenus::Action &a : servicemenus::forSelection(servicemenus::installed(), chains, areDirs))
        out << QVariantMap{{QStringLiteral("file"), a.file}, {QStringLiteral("id"), a.id},
                           {QStringLiteral("name"), a.name}, {QStringLiteral("icon"), a.icon},
                           {QStringLiteral("submenu"), a.submenu}};
    return out;
}

bool Opener::runAction(const QString &file, const QString &id, const QStringList &paths) const
{
    for (const servicemenus::Menu &m : servicemenus::installed())
        for (const servicemenus::Action &a : m.actions)
            if (a.file == file && a.id == id)
                return execline::start(execline::commands(a.exec, paths, {a.name, a.icon, a.file}), a.terminal, folderOf(paths));
    return false;
}

bool Opener::openTerminal(const QString &folder) const
{
    const auto t = terminal::find();
    if (!t || folder.isEmpty())
        return false;
    QStringList argv = terminal::openingIn(*t, folder);
    const QString program = argv.takeFirst();
    return QProcess::startDetached(program, argv, folder);
}

} // namespace uqportal
