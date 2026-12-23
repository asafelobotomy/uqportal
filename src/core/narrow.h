// Narrowing a search or a folder's list by what a thing is, when it last changed and how big it
// is (the row under the search box). Qt Core only.
#pragma once

#include <QDateTime>
#include <QString>

namespace uqportal {

struct FileItem;

namespace narrow {

/// `kind`: "" (anything), "folder", "document", "picture", "music", "video" or "archive".
/// `when`: "" (any time), "today", "week", "month" or "year" (the last 7, 30 or 365 days).
/// `size`: "" (any), "small" (under 1 MB), "medium" (to 100 MB), "large" (to 1 GB) or "huge".
struct Narrow {
    QString kind;
    QString when;
    QString size;
    bool any() const { return !kind.isEmpty() || !when.isEmpty() || !size.isEmpty(); }
    bool operator==(const Narrow &o) const = default;
};

/// Whether a file of this type is of `kind` ("" takes everything).
bool isKind(const QString &mime, bool dir, const QString &kind);
/// Whether `it` passes all three. A folder has no size, so any size choice leaves it out.
bool passes(const FileItem &it, const Narrow &n, const QDateTime &now);

} // namespace narrow
} // namespace uqportal
