#include "opener.h"

#include "execline.h"
#include "mimeapps.h"
#include "servicemenus.h"
#include "terminal.h"

#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>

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

QVariantList Opener::allActions() const
{
    QVariantList out;
    for (const servicemenus::Menu &m : servicemenus::installed())
        for (const servicemenus::Action &a : m.actions)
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

QString Opener::actionKeysFile()
{
    const QString o = qEnvironmentVariable("UQPORTAL_ACTION_KEYS");
    if (!o.isEmpty())
        return o;
    const QString c = qEnvironmentVariable("XDG_CONFIG_HOME");
    return (QDir::isAbsolutePath(c) ? c : QDir::homePath() + QStringLiteral("/.config")) + QStringLiteral("/uqportal/action-keys");
}

QVariantMap Opener::actionKeys() const
{
    QFile f(actionKeysFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024)
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

QString Opener::actionKey(const QString &file, const QString &id) { return QFileInfo(file).fileName() + QLatin1Char('#') + id; }

QString Opener::setActionKeys(const QString &file, const QString &id, const QString &keys)
{
    QVariantMap all = actionKeys();
    const QString key = actionKey(file, id);
    const QKeySequence seq(keys.trimmed(), QKeySequence::PortableText);
    if (keys.trimmed().isEmpty()) {
        all.remove(key);
    } else {
        const QKeyCombination one = seq.isEmpty() ? QKeyCombination() : seq[0];
        const bool fkey = one.key() >= Qt::Key_F1 && one.key() <= Qt::Key_F12;
        if (seq.count() != 1 || one.key() == Qt::Key_unknown
            || (!fkey && !(one.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))))
            return QStringLiteral("“%1” can't be a shortcut: use Ctrl, Alt or Meta with a key (Ctrl+Alt+K), or F1 to F12.").arg(keys);
        const QString text = seq.toString(QKeySequence::PortableText);
        for (auto it = all.cbegin(); it != all.cend(); ++it)
            if (it.key() != key && it.value().toString() == text)
                return QStringLiteral("%1 already runs another action.").arg(text);
        all.insert(key, text);
    }
    if (!config::writeAtomically(actionKeysFile(), QJsonDocument(QJsonObject::fromVariantMap(all)).toJson()))
        return QStringLiteral("Couldn't save the shortcut in %1.").arg(actionKeysFile());
    emit actionKeysChanged();
    return {};
}

bool Opener::openTerminal(const QString &folder) const
{
    const auto t = terminal::find();
    if (!t || folder.isEmpty())
        return false;
    return execline::detach(terminal::openingIn(*t, folder), folder);
}

bool Opener::runFile(const QString &path, bool inTerminal) const
{
    const QFileInfo fi(path);
    if (!fi.isFile() || !fi.isExecutable())
        return false;
    const QString dir = fi.absolutePath();
    if (!inTerminal)
        return execline::detach({fi.absoluteFilePath()}, dir);
    const auto t = terminal::find();
    // The path is an argument ($0), never part of the shell's text.
    static const QString script = QStringLiteral("\"$0\"; printf '\\nFinished (%s). Press Enter to close.' \"$?\"; read _");
    return t && execline::detach(terminal::running(*t, {QStringLiteral("sh"), QStringLiteral("-c"), script, fi.absoluteFilePath()}), dir);
}

} // namespace uqportal
