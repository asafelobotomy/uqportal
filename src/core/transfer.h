// Copying and moving files into a folder, the way a file manager must: nothing is ever
// overwritten without a choice, a copy is written under a hidden part name and only takes its
// real name once it is whole, a replaced file goes to the trash (so it can come back), and every
// change is noted as a Step so it can be undone (journal.h). Runs on the calling thread; Jobs
// (jobs.h) runs it away from the window. Qt Core only.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

namespace uqportal::transfer {

/// One change that was made, enough to take it back.
struct Step {
    enum Kind {
        Copied,  // `to` is a new copy of `from`
        Moved,   // `from` is now `to` (a rename is a move too)
        Trashed, // `from` went to the trash, where it is `to`
        Created, // `to` is a new empty file or folder
    };
    Kind kind = Copied;
    QString from;
    QString to;
    qint64 size = -1;   // Copied: the copy's size when it was made (a file)
    QDateTime modified; // Copied: and when it was last changed
};

/// Merge is for a folder meeting a folder: what is in the one coming goes into the one there,
/// each thing like a paste of its own. For anything else it means KeepBoth.
enum class Action { Replace, KeepBoth, Skip, Cancel, Merge };

/// A name that is already in the folder.
struct Conflict {
    QString name;
    QString source;
    QString target;
    bool dir = false;
    bool merge = false; // both are folders: they can be merged
    qint64 sourceSize = 0, targetSize = 0;
    QDateTime sourceTime, targetTime;
    int left = 0; // how many more items come after this one
};

struct Choice {
    Action action = Action::KeepBoth;
    bool all = false; // the same for every later clash in this job
};

struct Hooks {
    /// Asked for each name clash; without it both are kept ("x (copy).txt").
    std::function<Choice(const Conflict &)> ask;
    /// Bytes written so far, of how many, and the item being worked on.
    std::function<void(qint64 done, qint64 total, const QString &name)> progress;
    /// Looked at between items and between blocks of a file.
    std::function<bool()> cancelled;
};

struct Result {
    QString error; // "" when everything asked for was done (skipping is not an error)
    QList<Step> steps;
    bool cancelled = false;
    int skipped = 0;
};

/// Copies (or, with `move`, moves) `paths` into `folder`.
Result run(const QStringList &paths, const QString &folder, bool move, const Hooks &hooks = {});

/// Copies `path` into `folder` as `name` (or "name (copy)" … when that is taken).
Result copyAs(const QString &path, const QString &folder, const QString &name, const Hooks &hooks = {});

/// A symbolic link in `folder` to each of `paths` (absolute), named as it is, or "Link to x" when
/// that name is taken (then "Link to x (copy)" …). Each made link is a Copied step.
Result link(const QStringList &paths, const QString &folder);

/// A name for `name` that doesn't exist in `folder` yet: itself, else "x (copy).txt",
/// "x (copy 2).txt", …
QString freeName(const QString &folder, const QString &name);

/// Copies `from` (a file, a link or a whole folder) to `to`, which must not exist: written as
/// a hidden ".name.uqpart" beside it first. False when it failed or was cancelled, and then
/// nothing is left behind. `done` counts the bytes written.
bool copyItem(const QString &from, const QString &to, const Hooks &hooks, qint64 *done, qint64 total);

/// Moves `from` to `to` (which must not exist): a rename, or across drives a whole copy and
/// only then the removal of the original.
bool moveItem(const QString &from, const QString &to, const Hooks &hooks = {}, qint64 *done = nullptr,
              qint64 total = 0);

/// Moves `path` to the trash (the freedesktop one Dolphin and Nautilus use); `inTrash` gets
/// where it is now. False when it couldn't be moved.
bool trashItem(const QString &path, QString *inTrash = nullptr);

/// The bytes in a file, or in everything below a folder (links are not followed).
qint64 sizeOf(const QString &path);

} // namespace uqportal::transfer
