// The inside of an archive, read like a folder: "archive:/home/me/photos.zip" is its top and
// "archive:/home/me/photos.zip//2025/May" a folder in it. libarchive reads it in this process,
// so zip, 7z, rar, tar and its compressed kinds, cab and iso all list and unpack the same way.
// Nothing in an archive is changed here. Runs on the calling thread (FolderModel and Jobs call
// it away from the window's). Qt Core only.
#pragma once

#include "transfer.h"

#include <QDateTime>
#include <QList>
#include <QString>

#include <functional>
#include <optional>

namespace uqportal::archivefs {

inline constexpr QLatin1StringView kScheme("archive:");

/// Where an address points: the archive file, and the folder in it ("" for its top).
struct Address {
    QString archive;
    QString inner;
};

/// Whether `folder` is an address inside an archive.
bool isAddress(const QString &folder);
/// The archive and folder in it that `folder` names; none when it is no archive address or
/// the archive's path isn't absolute.
std::optional<Address> parse(const QString &folder);
/// The address of `inner` (a folder in the archive, "" for the top) in `archive`.
QString address(const QString &archive, const QString &inner = {});
/// The folder one up from an archive address: the archive's own folder from its top.
QString parentOf(const QString &folder);

/// One thing in an archive. `path` is relative to its top, without "./" or a trailing slash.
struct Entry {
    QString path;
    bool dir = false;
    qint64 size = 0;
    QDateTime modified;
    bool encrypted = false;
};

/// What an archive holds. Folders that only show in the paths of what is in them are added.
/// Entries with ".." in their path are left out (`climbsOut`). `locked` when it can't even be
/// listed without its password.
struct Listing {
    QList<Entry> entries;
    QString error;
    bool locked = false;
    bool climbsOut = false;
};

/// The password for `archive`, used from now on to list and unpack it. Kept in memory only, and
/// only handed to libarchive: never to another program, never written anywhere.
void setPassword(const QString &archive, const QString &password);
/// Whether a password was given for `archive` (a "locked" after one means it was wrong).
bool hasPassword(const QString &archive);

/// Reads what `archive` holds. The last few listings are kept while the file stays the same,
/// so going from folder to folder in it doesn't read it again.
Listing list(const QString &archive, const std::function<bool()> &cancelled = {});

/// What is right in `inner` ("" for the top), with each `path` still relative to the top.
QList<Entry> childrenOf(const QList<Entry> &entries, const QString &inner);

/// Takes things out of `archive` into `folder`, which is made when it isn't there. `picked`
/// (paths from its top, files or folders) each come out under their own name; none picked is
/// the whole archive, where one thing at its top comes out as itself and several in a folder
/// named after the archive (or right in `folder` when it was made for them). Names that are taken get free ones ("x (copy)"). It all goes into a
/// hidden folder first, so a failure or Cancel leaves nothing; nothing is written outside it,
/// through a link in it, or as a device. The steps can be undone. `locked` is set when a
/// password is needed.
transfer::Result unpack(const QString &archive, const QStringList &picked, const QString &folder,
                        const transfer::Hooks &hooks = {}, bool *locked = nullptr);

} // namespace uqportal::archivefs
