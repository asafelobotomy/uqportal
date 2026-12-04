// The small file changes that need no job: rename, new file, and the bookmarks the side list
// reads. Copy, move, trash and undo are in jobs.h. Qt Core only. Every refusal is a sentence.
#pragma once

#include <QObject>
#include <QString>

namespace uqportal {

class FileOps : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// Renames `path` to `name` in its folder. "" on success, else why not.
    Q_INVOKABLE QString rename(const QString &path, const QString &name) const;
    /// Makes an empty file `name` in `folder`. "" on success, else why not.
    Q_INVOKABLE QString newFile(const QString &folder, const QString &name) const;
    /// Adds `folder` to the GTK bookmarks file the side list reads. "" on success.
    Q_INVOKABLE QString bookmark(const QString &folder);
    /// Whether `folder` is in the bookmarks file.
    Q_INVOKABLE bool isBookmarked(const QString &folder) const;

signals:
    /// A folder was added to the bookmarks, so the side list reads them again.
    void bookmarksChanged();
};

} // namespace uqportal
