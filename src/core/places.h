// The dialog's side list (home, the XDG user folders, the user's GTK bookmarks, mounted drives)
// and the small file jobs the dialog asks for (typed-path completion, New folder). Qt Core only.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace uqportal {

/// A name that can be saved: "" when fine, else a sentence (empty, a slash, "." or "..").
QString nameProblem(const QString &name);

class Fs : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString home READ home CONSTANT)

public:
    using QObject::QObject;
    QString home() const;

    /// [{name, path, icon, section}] with section "places", "bookmarks" or "drives".
    Q_INVOKABLE QVariantList places() const;

    /// "~/Doc" → "/home/u/Doc"; a relative path is taken from `base`; "" stays "".
    Q_INVOKABLE QString resolve(const QString &typed, const QString &base) const;

    /// The folders (with a trailing "/") and, unless `dirsOnly`, files whose path starts with
    /// `typed` (resolved against `base`), sorted, at most 50. Hidden ones only when the typed
    /// name starts with ".".
    Q_INVOKABLE QStringList complete(const QString &typed, const QString &base, bool dirsOnly) const;

    Q_INVOKABLE bool isDir(const QString &path) const;
    /// Whether `path` is on a network or automounted filesystem (mounts::isSlow).
    Q_INVOKABLE bool isSlow(const QString &path) const;
    /// One look at `path`: "folder", "file", "" (nothing there) or "waiting" (a network path
    /// that didn't answer within 0.6 s).
    Q_INVOKABLE QString kind(const QString &path) const;
    Q_INVOKABLE bool exists(const QString &path) const;
    Q_INVOKABLE bool isWritableDir(const QString &path) const;
    Q_INVOKABLE QString parentOf(const QString &path) const;

    /// Makes `name` in `parent`. "" on success, else a sentence saying why not.
    Q_INVOKABLE QString makeFolder(const QString &parent, const QString &name) const;

    /// uqportal::nameProblem, for QML.
    Q_INVOKABLE QString nameProblem(const QString &name) const { return uqportal::nameProblem(name); }

    /// The start of a text file for the preview (at most 4 KB and 40 lines), or "" when it isn't
    /// text.
    Q_INVOKABLE QString textPreview(const QString &path, int bytes = 4096, int lines = 40) const;

    /// What the hover preview adds to a row's own facts: {items} for a folder (how many things
    /// it holds, counted up to 1000; -1 when unknown), {width, height} for a picture (read from
    /// its header). Nothing for a network folder, which may not answer.
    Q_INVOKABLE QVariantMap hoverFacts(const QString &path, bool isDir) const;

    /// What a file of this type is called ("PNG image"), for the Type column.
    Q_INVOKABLE QString typeName(const QString &mime) const;
    /// Whether both are on the same drive (a drag between them moves; across drives it copies).
    Q_INVOKABLE bool sameDrive(const QString &a, const QString &b) const;
    /// The bytes free on the drive `path` is on; -1 for a network folder or when unknown.
    Q_INVOKABLE double freeBytes(const QString &path) const;
    /// How full the drive at `path` is, for the side list's bar: {total, free} in bytes, or {}
    /// for a network folder or when unknown.
    Q_INVOKABLE QVariantMap capacity(const QString &path) const;

    /// The places the person hid from the side list (paths, or drive ids), kept one a line in
    /// ~/.config/uqportal/hidden-places (`UQPORTAL_HIDDEN_PLACES` for tests).
    Q_INVOKABLE QStringList hiddenPlaces() const;
    /// Notes a folder for Recent locations (recentfolders.h); nothing for a list or an archive.
    Q_INVOKABLE void noteFolder(const QString &path);
    /// Forgets Recent locations; "" or why it couldn't.
    Q_INVOKABLE QString forgetRecentFolders();
    /// Hides `key` from the side list, or shows it again. "" when saved, else why not.
    Q_INVOKABLE QString setPlaceHidden(const QString &key, bool hidden);

signals:
    void hiddenPlacesChanged();
    /// Recent locations was emptied: a view of it reads it again.
    void recentFoldersForgotten();

public:

    /// The bookmarks in GTK's bookmarks file text ("file:///path Label" lines): [{name, path}].
    static QVariantList parseBookmarks(const QString &text);
};

} // namespace uqportal
