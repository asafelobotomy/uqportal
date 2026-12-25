// Reads a folder's entries away from the window's thread, in batches: the first rows show at
// once and a big folder or a slow network mount never freezes the dialog. Used by FolderModel;
// nothing here touches a window, so uQ Files can use it as it is. Qt Core and Concurrent only.
#pragma once

#include <QDateTime>
#include <QFileInfo>
#include <QFuture>
#include <QHash>
#include <QList>
#include <QString>

#include "narrow.h"

namespace uqportal {

struct FileItem {
    QString name;
    QString path;
    bool dir = false;
    qint64 size = 0;
    QDateTime modified;
    QString icon;
    QString mime;
    bool hidden = false;
    bool thumb = false; // a thumbnail can be made of it (thumbs::canThumb), or a game's picture
    bool game = false;  // its picture is a cartridge, card or disc (romart.h)
    QString art;        // a game's cover (romart::Covers), known once the folder is read
    qint64 used = 0;    // Recent: when an app last used it (ms since the epoch)
    QString where;      // a search's find below the folder: its folder, relative ("Reports/2025")
    QString line;       // a search's find inside the file: the line found
    QString group;      // its heading when the list is grouped (groups.h)
    QDateTime created;  // when it was made, where the filesystem knows (else invalid)
    uint ownerId = 0;
    int perms = 0;      // QFile::Permissions bits
    bool link = false;  // a symbolic link
    bool broken = false; // … to something that isn't there
    QString target;     // … and what it says it points to, as written
    qint64 total = -1;  // a folder: what it holds in bytes, where a sort by size asked (foldersizes.h)
    int count = -1;     // a folder: how many things are in it (hidden ones too); -1 when not looked
    int depth = 0;      // how many folders opened in place it sits in (FolderModel::setOpen)
};

/// Part of a folder: `items` follow the ones in earlier batches. The last one has `done` set and
/// carries `error` ("" when the folder could be read).
struct FolderBatch {
    QList<FileItem> items;
    bool done = false;
    QString error;
    bool writable = false; // whether files can be made in the folder (set on the last batch)
    QHash<QString, QString> art; // games with a cover: path → FileItem::art (set on the last batch)
    QStringList artDirs;         // the other folders covers were looked for in, to watch as well
    bool locked = false;   // an archive that can't be listed without its password (archivefs.h)
};

/// Gives the games among `items` their covers (FolderBatch::art).
void setCovers(QList<FileItem> &items, const QHash<QString, QString> &art);

/// Starts reading `folder` (or recent::kPlace, the recently used files) on a thread of its own pool. The first batch comes after `firstMs` or
/// `firstCount` entries (whichever is first), the rest in one more. Cancelling the future stops
/// the read between entries.
QFuture<FolderBatch> loadFolder(const QString &folder, int firstMs = 120, int firstCount = 400);

/// Looks below `folder` (not in it: the list has those) for names holding `text`, any case,
/// breadth first, at most `depth` folders down and `limit` finds, in batches every ~150 ms.
/// Hidden folders only with `hidden`; symlinked folders and network mounts are not entered.
/// With `only`, just the finds that pass it (an empty `text` then takes every name).
QFuture<FolderBatch> searchBelow(const QString &folder, const QString &text, bool hidden, int depth = 8,
                                 int limit = 500, const narrow::Narrow &only = {});

/// The name of the user with this id ("" when unknown), looked up once per id.
QString ownerName(uint id);
/// Permissions as `ls -l` shows them after the type letter: "rwxr-xr-x".
QString permsText(int perms);

/// One entry, the way the list shows it. `cheap` looks at the name only for the file type (for
/// very big folders), else at the contents too when the name doesn't tell.
/// With `counting` a folder is opened to count what it holds (FileItem::count).
FileItem readItem(const QFileInfo &fi, bool cheap, bool counting = false);

} // namespace uqportal
