// Opening files from the file manager: in the default app, in another one ("Open with"), or
// through an app's own right-click entry (a service menu). QML's `App.opener`.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace uqportal {

class Opener : public QObject {
    Q_OBJECT
    /// Keys for apps' right-click entries, Dolphin's service menu shortcuts: "file name#id" →
    /// "Ctrl+Alt+K", kept in ~/.config/uqportal/action-keys (`UQPORTAL_ACTION_KEYS` for tests).
    Q_PROPERTY(QVariantMap actionKeys READ actionKeys NOTIFY actionKeysChanged)

public:
    using QObject::QObject;

    /// The apps that open a file of type `mime`, the default first: [{id, name, icon}].
    Q_INVOKABLE QVariantList appsFor(const QString &mime) const;
    /// Every app installed that takes files, by name, for "Other app…": [{id, name, comment, icon}].
    Q_INVOKABLE QVariantList allApps() const;
    /// Whether "Find an app" can look for one: uQ's package manager, bindaru, is installed
    /// (`UQPORTAL_BINDARU` names another program, "" = not installed; for tests).
    Q_INVOKABLE bool canFindApp() const { return !finder().isEmpty(); }
    /// Opens bindaru with a search for apps that open `name` (a file of type `mime`).
    Q_INVOKABLE bool findApp(const QString &mime, const QString &name) const;
    /// What that search is for: the file's ending ("epub"), else the type's last word.
    static QString findWords(const QString &mime, const QString &name);
    /// Opens `paths` (all of type `mime`) in the default app. False when there is none or it
    /// didn't start.
    Q_INVOKABLE bool open(const QStringList &paths, const QString &mime) const;
    /// Opens `paths` in the app `id`.
    Q_INVOKABLE bool openWith(const QString &id, const QStringList &paths) const;
    /// Makes `id` the app that opens `mime` from now on, everywhere on the desktop.
    Q_INVOKABLE bool setDefault(const QString &mime, const QString &id) const;

    /// Apps' right-click entries for a selection; `mimes` and `dirs` describe each selected
    /// item: [{file, id, name, icon, submenu}].
    Q_INVOKABLE QVariantList actionsFor(const QStringList &mimes, const QVariantList &dirs) const;
    /// Every app's right-click entry installed, for giving them keys: [{file, id, name, icon, submenu}].
    Q_INVOKABLE QVariantList allActions() const;
    /// Runs one of them on `paths`.
    Q_INVOKABLE bool runAction(const QString &file, const QString &id, const QStringList &paths) const;

    QVariantMap actionKeys() const;
    /// The key of an entry as actionKeys has it.
    Q_INVOKABLE static QString actionKey(const QString &file, const QString &id);
    /// Gives an entry `keys` ("" takes them off). "" or why not: a key needs Ctrl, Alt or Meta
    /// (or is F1–F12), and one key does one thing.
    Q_INVOKABLE QString setActionKeys(const QString &file, const QString &id, const QString &keys);
    static QString actionKeysFile();
    static QString finder();

    /// Opens a terminal (terminal::find) in `folder`. False when none is installed or it didn't start.
    Q_INVOKABLE bool openTerminal(const QString &folder) const;
    /// Runs a program or script file, in its own folder; with `inTerminal` in a terminal window
    /// that stays until Enter, so what it printed can be read. False when it couldn't start.
    Q_INVOKABLE bool runFile(const QString &path, bool inTerminal) const;

signals:
    void actionKeysChanged();
};

} // namespace uqportal
