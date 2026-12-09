// Archives: unpacking one into the folder it is in (archivefs.h does it, in this process), and
// packing files into a new one, which bsdtar does (libarchive, which every Arch system has for
// pacman): zip, 7z and tar.gz/xz/zst. Like a copy (transfer.h), nothing is overwritten and
// nothing half-done is left: what comes out only gets its name once it is whole.
// Runs on the calling thread; Jobs (jobs.h) runs it away from the window. Qt Core only.
#pragma once

#include "transfer.h"

namespace uqportal::archive {

/// Whether `path` is named like an archive that can be unpacked ("x.zip", "x.tar.gz", …).
bool handles(const QString &path);

/// The endings pack() can write, the usual one first: "zip", "tar.gz", "tar.zst", "tar.xz", "7z".
QStringList formats();

/// `name` without its archive ending: "photos.tar.gz" is "photos".
QString stem(const QString &name);

/// Unpacks `archive` into `folder`. An archive with one thing at its top gives that thing; one
/// with several gives a folder named after the archive. Either gets a free name ("x (copy)").
/// The one step made is in the result, so it can be undone. `locked`: as archivefs::unpack.
transfer::Result extract(const QString &archive, const QString &folder, const transfer::Hooks &hooks = {},
                         bool *locked = nullptr);

/// Packs `paths` into a new archive `name` in `folder`; the kind is taken from the name's
/// ending (formats()). The name is made free first.
transfer::Result pack(const QStringList &paths, const QString &folder, const QString &name,
                      const transfer::Hooks &hooks = {});

} // namespace uqportal::archive
