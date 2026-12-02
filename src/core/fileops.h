// The file manager jobs the dialog offers on its right-click menu and keys: copy or move into a
// folder (in the background, names kept apart as "x (copy).txt"), rename, new file, new folder
// (places.h), move to the trash, and bookmarks. Qt Core only. Every refusal is a sentence.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace uqportal {

class FileOps : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    using QObject::QObject;
    bool busy() const { return m_busy; }

    /// Copies (or, with `move`, moves) `paths` into `folder` off the GUI thread; `finished` says
    /// how it went. False when a job already runs.
    Q_INVOKABLE bool transfer(const QStringList &paths, const QString &folder, bool move);

    /// Renames `path` to `name` in its folder. "" on success, else why not.
    Q_INVOKABLE QString rename(const QString &path, const QString &name) const;
    /// Makes an empty file `name` in `folder`. "" on success, else why not.
    Q_INVOKABLE QString newFile(const QString &folder, const QString &name) const;
    /// Moves `paths` to the trash (freedesktop trash, as Dolphin and Nautilus use). "" on
    /// success, else which could not be moved.
    Q_INVOKABLE QString trash(const QStringList &paths) const;
    /// Adds `folder` to the GTK bookmarks file the side list reads. "" on success.
    Q_INVOKABLE QString bookmark(const QString &folder);
    /// Whether `folder` is in the bookmarks file.
    Q_INVOKABLE bool isBookmarked(const QString &folder) const;

    /// A name for `name` that doesn't exist in `folder` yet: itself, else "x (copy).txt",
    /// "x (copy 2).txt", …
    static QString freeName(const QString &folder, const QString &name);
    /// Copies `from` (a file or a whole folder) to `to`. False when anything failed.
    static bool copyTree(const QString &from, const QString &to);
    /// The job itself, on the calling thread: "" or what failed. For tests and transfer().
    static QString run(const QStringList &paths, const QString &folder, bool move);

signals:
    void busyChanged();
    /// A folder was added to the bookmarks, so the side list reads them again.
    void bookmarksChanged();
    /// `error` is "" when everything was copied or moved.
    void finished(const QString &error, const QString &folder);

private:
    bool m_busy = false;
};

} // namespace uqportal
