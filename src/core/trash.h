// The trash as a place: what is in the home trash ($XDG_DATA_HOME/Trash, the freedesktop one
// Dolphin, Nautilus and Thunar share) and in the trashes of the other local drives
// (<drive>/.Trash-<uid> and <drive>/.Trash/<uid>), where each thing came from and when, and
// removing things from them for good. Putting things in and back is transfer::trashItem and
// journal::restore. Network drives are left alone: a look at one can hang. Qt Core only.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

namespace uqportal::trash {

/// The place's path in the windows (not a real folder).
inline const QString kPlace = QStringLiteral("trash:");

struct Entry {
    QString inTrash;   // <trash>/files/<name>
    QString original;  // where it was ("" when its record is unreadable)
    QDateTime deleted; // local time
};

/// $XDG_DATA_HOME/Trash (or ~/.local/share/Trash).
QString homeDir();

/// A .trashinfo file's Path (percent-decoded; a relative one is taken from `topDir`) and
/// DeletionDate. `original` is "" when there is no Path.
Entry parseInfo(const QString &text, const QString &topDir = QString());

/// The trashes that exist under the drives mounted at `tops`, for the user `uid`.
QStringList dirsUnder(const QStringList &tops, uint uid);

/// Every trash of this user: the home one first, then those on other local drives.
QStringList dirs();

/// The drive a trash at `dir` belongs to (what its records' relative paths start from); "" for
/// the home trash.
QString topOf(const QString &dir);

/// Everything in the trash at `dir`, in no particular order. A file without a record is listed
/// with no original; a record without a file is left out.
QList<Entry> list(const QString &dir);

/// Everything in every trash (dirs()).
QList<Entry> listAll();

/// Where the thing at `inTrash` came from, or "".
QString originalOf(const QString &inTrash);

/// Deletes one thing from the trash for good, with its record. False when it couldn't be, or
/// when `inTrash` isn't inside a trash's files folder (nothing else is ever deleted here).
/// `remove` deletes the thing itself (removal.h's, which can be stopped); without it, at once.
using Remover = std::function<bool(const QString &path)>;
bool erase(const QString &inTrash, const Remover &remove = {});

/// Deletes everything in the trash at `dir` for good. How many things couldn't be deleted.
int empty(const QString &dir, const Remover &remove = {});

/// Empties every trash (dirs()). How many things couldn't be deleted.
int emptyAll(const Remover &remove = {});

} // namespace uqportal::trash
