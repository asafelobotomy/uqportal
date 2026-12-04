// uqportal's settings ($XDG_CONFIG_HOME/uqportal/config, `key = value` lines) and the folder each
// app last used ($XDG_STATE_HOME/uqportal/last-folders). Every key has a default; a bad value
// in the file is read as the default, and `set` refuses one with a plain sentence.
#pragma once

#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace uqportal::config {

struct Key {
    QString name;
    QString fallback;
    QStringList allowed; // the values set() takes
    QString help;
};

/// Every setting, in the order `uqportal config` prints them.
const QList<Key> &keys();

/// $UQPORTAL_CONFIG, else $XDG_CONFIG_HOME/uqportal/config, else ~/.config/uqportal/config.
QString path();

/// Every key with its value (from the file, or the default).
QVariantMap load(const QString &file = path());

/// The values in `text` over the defaults.
QVariantMap parse(const QString &text);

/// `text` with `key` set to `value` (or removed when `value` is empty); error is set and `text`
/// returned unchanged when the key or value isn't one uqportal knows.
QString withValue(const QString &text, const QString &key, const QString &value, QString *error);

/// Writes `key = value` (empty value: back to the default) all at once. False with `error` set.
bool set(const QString &key, const QString &value, QString *error, const QString &file = path());

/// The folder the dialog opens in for `appId`: the request's own folder when it names one, else
/// (start_in = last) the folder this app used last if it still exists, else home.
QString startFolder(const QString &appId, const QString &requested, const QVariantMap &cfg);

/// Remembers `folder` as `appId`'s last folder.
void rememberFolder(const QString &appId, const QString &folder);

/// The file picker's size when it was last closed ("980x620" in $XDG_STATE_HOME/uqportal/window),
/// within 640x420 and 4000x3000; 980x620 when none is saved.
/// `which` names another window with its own size: "files" is the file manager (1120x700).
QSize windowSize(const QString &which = {});
/// Remembers the file picker's size for the next one (any app's), as GTK's and KDE's pickers do.
void rememberWindowSize(const QSize &size, const QString &which = {});

/// Writes `data` to `file` through a temporary file and a rename, creating the folder.
bool writeAtomically(const QString &file, const QByteArray &data);

} // namespace uqportal::config
