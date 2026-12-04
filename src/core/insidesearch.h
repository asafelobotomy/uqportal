// Searching inside files: the text files in a folder and below it whose contents hold the
// searched words. Plain reading, no index: it looks only when asked ("Search inside files too"),
// away from the window's thread, and within a budget so a big home folder can't keep the disk
// busy for long. Used by FolderModel. Qt Core and Concurrent only.
#pragma once

#include "folderloader.h"

#include <QByteArray>
#include <QFuture>
#include <QString>

namespace uqportal::inside {

/// Files bigger than this are not read.
constexpr qint64 kMaxFile = 4 * 1024 * 1024;
/// A search stops after reading this much, or this many files.
constexpr qint64 kMaxRead = 512LL * 1024 * 1024;
constexpr int kMaxFiles = 20000;

/// The first line of `data` holding `text` (any case), trimmed, from the find on when it is
/// further into the line and cut to about 120 letters, or "" when there is none or the data
/// isn't text (it has a zero byte).
QString matchLine(const QByteArray &data, const QString &text);

/// Whether a folder of this name is skipped: other programs' stores, not the person's writing.
bool skipFolder(const QString &name);

/// Looks in `folder` and below it for files holding `text`, breadth first, at most `depth`
/// folders down and `limit` finds, in batches every ~150 ms. Each find carries `line` (the line
/// found) and, below the folder, `where`. Hidden files and folders only with `hidden`; symlinked
/// folders and network mounts are not entered.
QFuture<FolderBatch> search(const QString &folder, const QString &text, bool hidden, int depth = 8, int limit = 200);

} // namespace uqportal::inside
