// What a copy keeps besides a file's bytes, and the two things a plain read-and-write copy gets
// wrong: special files (a pipe would hold the copy for ever once opened) and a move to another
// drive that removes the original while the copy is still only in memory.
#pragma once

#include <QString>

namespace uqportal::transfer {

/// A named pipe, a socket or a device: something with no bytes to read as a file.
bool isSpecial(const QString &path);

/// Makes at `to` the same kind of special file as `from` (same permissions), without opening
/// either. False when the kind can't be made here (a device, without being the administrator).
bool copySpecial(const QString &from, const QString &to);

/// Gives `to` the changed-date and the extended attributes (tags, comments, the "downloaded
/// from" note) of `from`. For a folder, call it after its contents are written, or writing them
/// moves the date again. Never follows a link. What the target drive can't hold is left out.
void keepMeta(const QString &from, const QString &to);

/// Waits until everything written to the drive holding `path` is really on it. False when the
/// drive reports that it could not be written (pulled out, full, failing).
bool flushDrive(const QString &path);

} // namespace uqportal::transfer
