// Desktop entries (the .desktop files under $XDG_DATA_HOME and $XDG_DATA_DIRS /applications) for
// the Open with dialog: an app id such as "org.kde.dolphin" → its name, icon and description.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <optional>

namespace uqportal::apps {

struct Entry {
    QString id; // without ".desktop"
    QString name;
    QString genericName;
    QString comment;
    QString icon;
    QStringList mimeTypes;
    bool hidden = false;  // NoDisplay or Hidden: not for a list of apps to choose from
    bool removed = false; // Hidden: as good as uninstalled, never used
    QString exec;         // the Exec line, with its %f, %U… field codes
    bool terminal = false; // runs in a terminal window
};

/// Reads the [Desktop Entry] group of `text`. Localised keys follow `locale` ("de_DE" tries
/// Name[de_DE], then Name[de], then Name). Nothing when it isn't an Application with a Name.
std::optional<Entry> parse(const QString &id, const QString &text, const QString &locale);

/// The applications folders, most important first.
QStringList dirs();

/// The file of app `id`: <dir>/<id>.desktop, or with each "-" a subfolder (the spec's rule).
QString fileFor(const QString &id, const QStringList &searchDirs = dirs());

/// The entry for `id`; when there is no file, a plain entry named after the id.
Entry lookup(const QString &id, const QStringList &searchDirs = dirs());

/// For QML: {id, name, comment, icon}.
QVariantMap toMap(const Entry &e);

/// `entries` whose name, id, generic name or comment contain `query` (any case), best first: a
/// name that starts with it, then a name that holds it, then the rest.
QList<Entry> search(const QList<Entry> &entries, const QString &query);

} // namespace uqportal::apps
