// The small file changes that need no job: rename, new file, and the bookmarks the side list
// reads. Copy, move, trash and undo are in jobs.h. Qt Core only. Every refusal is a sentence.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include <functional>

namespace uqportal {

class FileOps : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// Renames `path` to `name` in its folder. "" on success, else why not.
    Q_INVOKABLE QString rename(const QString &path, const QString &name) const;
    /// Makes a file `name` in `folder`: empty, or a copy of the template file `from`. "" on
    /// success, else why not.
    Q_INVOKABLE QString newFile(const QString &folder, const QString &name, const QString &from = QString()) const;
    /// The files in the user's Templates folder, by name: [{name, path}]. A new file can start
    /// as a copy of one. Nothing when that folder is missing or is the home folder itself.
    Q_INVOKABLE QVariantList templates() const;
    static QVariantList templatesIn(const QString &dir);
    /// Adds `folder` to the GTK bookmarks file the side list reads. "" on success.
    Q_INVOKABLE QString bookmark(const QString &folder);
    /// Whether `folder` is in the bookmarks file.
    Q_INVOKABLE bool isBookmarked(const QString &folder) const;
    /// Takes `folder` out of the bookmarks. "" on success.
    Q_INVOKABLE QString unbookmark(const QString &folder);
    /// The name the side list shows for the bookmark `folder` ("" goes back to its folder's name).
    Q_INVOKABLE QString renameBookmark(const QString &folder, const QString &label);
    /// Moves the bookmark `folder` `by` places up (negative) or down in the side list.
    Q_INVOKABLE QString moveBookmark(const QString &folder, int by);

signals:
    /// The bookmarks changed, so the side list reads them again.
    void bookmarksChanged();

private:
    /// Rewrites the bookmarks file with `edit` applied to its lines, `at` being `folder`'s.
    QString editBookmarks(const QString &folder, const std::function<void(QStringList &, qsizetype)> &edit);
};

} // namespace uqportal
