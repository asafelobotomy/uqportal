// What a file chooser request asks for, read from the portal's options vardict, and the results
// vardict sent back. Pure: no window, no bus. The D-Bus shapes are the ones in
// org.freedesktop.impl.portal.FileChooser (xdg-desktop-portal's data/ folder).
#pragma once

#include <QDBusArgument>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace uqportal {

// (us): 0 = a glob such as "*.png", 1 = a MIME type such as "image/png".
struct DBusRule {
    uint type = 0;
    QString pattern;
};
// (sa(us)): a named filter.
struct DBusFilter {
    QString name;
    QList<DBusRule> rules;
};
// (ss): an option of a choice, or a choice's answer.
struct DBusPair {
    QString first;
    QString second;
};
// (ssa(ss)s): a choice the app offers next to the files (a combo box, or a check box when it has
// no options: then the answer is "true" or "false").
struct DBusChoice {
    QString id;
    QString label;
    QList<DBusPair> options;
    QString initial;
};
using DBusFilters = QList<DBusFilter>;
using DBusPairs = QList<DBusPair>;
using DBusChoices = QList<DBusChoice>;

/// Registers the types above with QtDBus. Call once before the first message.
void registerDBusTypes();

/// A filter as the dialog shows it: its name and the globs it matches (MIME types resolved).
struct Filter {
    QString name;
    QStringList globs;
    DBusFilter wire; // sent back as current_filter
};

struct Request {
    enum Kind { Open, Save, SaveMany };
    Kind kind = Open;
    QString appId;
    QString parentWindow;
    QString title;
    QString acceptLabel;
    bool modal = true;
    bool multiple = false;
    bool directory = false;
    QList<Filter> filters;
    int currentFilter = -1; // index in filters, -1 = none
    DBusChoices choices;
    QString currentName;   // Save: the name to suggest
    QString currentFolder; // the folder to start in (empty: the dialog picks)
    QString currentFile;   // Save: the file being saved over, if any
    QStringList files;     // SaveMany: the names that will be written into the chosen folder
};

/// Reads the options of OpenFile (Open), SaveFile (Save) or SaveFiles (SaveMany). Unknown or
/// wrongly typed keys are ignored, as xdg-desktop-portal's own backends do.
Request parseRequest(Request::Kind kind, const QString &appId, const QString &parentWindow,
                     const QString &title, const QVariantMap &options);

/// The globs a MIME type matches ("image/png" → "*.png"; "image/*" → every image type's).
QStringList globsForMime(const QString &mime);

/// The results vardict: uris (file:// URIs of `paths`), choices, current_filter when one is set,
/// and writable (always true: the portal hands out read-write access).
QVariantMap results(const Request &req, const QStringList &paths, const DBusPairs &choices,
                    int filterIndex);

/// SaveMany: the paths the app will write, one per requested name, inside `folder`.
QStringList saveManyPaths(const QString &folder, const QStringList &names);

/// The `choices` option (a(ssa(ss)s)); empty when it is missing or of another type.
DBusChoices choicesIn(const QVariant &v);

/// The choices as QML reads them: [{id, label, options: [{id, label}], initial}].
QVariantList choiceMaps(const DBusChoices &choices);

/// The window's answers to the choices, [[id, value], …], as the results' a(ss).
DBusPairs choicePairs(const QVariantList &answers);

/// The a{sv} in `v` (a QDBusArgument off the bus, or a QVariantMap in tests), entry by entry,
/// with each byte string (ay) copied into a QByteArray of its own.
QVariantMap vardict(const QVariant &v);

/// Strips the trailing NUL of a portal byte string (ay) and decodes it as a local path.
QString fromByteString(const QVariant &v);

} // namespace uqportal

Q_DECLARE_METATYPE(uqportal::DBusRule)
Q_DECLARE_METATYPE(uqportal::DBusFilter)
Q_DECLARE_METATYPE(uqportal::DBusPair)
Q_DECLARE_METATYPE(uqportal::DBusChoice)

QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusRule &r);
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusRule &r);
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusFilter &f);
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusFilter &f);
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusPair &p);
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusPair &p);
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusChoice &c);
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusChoice &c);
