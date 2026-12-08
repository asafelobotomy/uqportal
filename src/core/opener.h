// Opening files from the file manager: in the default app, in another one ("Open with"), or
// through an app's own right-click entry (a service menu). QML's `App.opener`.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

namespace uqportal {

class Opener : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// The apps that open a file of type `mime`, the default first: [{id, name, icon}].
    Q_INVOKABLE QVariantList appsFor(const QString &mime) const;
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
    /// Runs one of them on `paths`.
    Q_INVOKABLE bool runAction(const QString &file, const QString &id, const QStringList &paths) const;

    /// Opens a terminal (terminal::find) in `folder`. False when none is installed or it didn't start.
    Q_INVOKABLE bool openTerminal(const QString &folder) const;
};

} // namespace uqportal
