// The trash as a place: what is in the home trash ($XDG_DATA_HOME/Trash, the freedesktop one
// Dolphin, Nautilus and Thunar share), where each thing came from and when, and removing things
// from it for good. Putting things in and back is transfer::trashItem and journal::restore.
// Trashes on other drives (.Trash-1000) are not listed yet. Qt Core only.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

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

/// Everything in the trash at `dir`, in no particular order. A file without a record is listed
/// with no original; a record without a file is left out.
QList<Entry> list(const QString &dir = homeDir());

/// Where the thing at `inTrash` came from, or "".
QString originalOf(const QString &inTrash);

/// Deletes one thing from the trash for good, with its record. False when it couldn't be, or
/// when `inTrash` isn't inside a trash's files folder (nothing else is ever deleted here).
bool erase(const QString &inTrash);

/// Deletes everything in the trash at `dir` for good. How many things couldn't be deleted.
int empty(const QString &dir = homeDir());

} // namespace uqportal::trash
