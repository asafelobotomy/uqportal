// Thumbnails the freedesktop way (the Thumbnail Managing Standard): read from and written to
// $XDG_CACHE_HOME/thumbnails, the cache Dolphin, Nautilus, Thunar and Qview share, so a picture
// one of them has seen shows at once. Pictures Qt can read are scaled here; other types (videos,
// PDFs, fonts…) go to the thumbnailers installed under share/thumbnailers (ffmpegthumbnailer,
// poppler's, gdk-pixbuf's…). Runs on any thread; nothing here touches a window. Qt Core and Gui.
#pragma once

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

namespace uqportal::thumbs {

/// A `*.thumbnailer` file: the command (`%i` input path, `%u` input URI, `%o` output PNG,
/// `%s` size) and the MIME types it makes thumbnails for.
struct Thumbnailer {
    QString exec;
    QStringList mimes;
};

/// Reads a `*.thumbnailer` file's text ([Thumbnailer Entry] Exec= and MimeType=).
Thumbnailer parseThumbnailer(const QString &text);

/// The folder a thumbnail of `px` pixels lives in: normal (128), large (256), x-large (512) or
/// xx-large (1024), under `cacheRoot`.
QString sizeDir(const QString &cacheRoot, int px);

/// $XDG_CACHE_HOME/thumbnails (or ~/.cache/thumbnails).
QString cacheRoot();

/// The cache file for `path` at `px`: the MD5 of its file:// URI, ".png".
QString cachePath(const QString &cacheRoot, const QString &path, int px);

/// Whether nothing about `path` may be written to the cache at `cache`: it is in a trash, on a
/// plugged-in drive or on an unlocked encrypted one (mounts::leavesNoTrace).
bool leavesNoTrace(const QString &path, const QString &cache);

/// A thumbnailer's command `args` run inside bubblewrap (`bwrap`, its path): the system read-only,
/// the home folder, /run and /tmp hidden, no network, no other processes; only `file` can be
/// read and only `outDir` written. `args` as they are when `bwrap` is "".
QStringList sandboxed(const QStringList &args, const QString &file, const QString &outDir, const QString &bwrap,
                      const QString &home);

/// Runs a helper program (`args`, found in $PATH) on `file` and returns what it printed, or
/// nothing when it isn't installed, fails or takes longer than `timeoutMs`. Sandboxed like a
/// thumbnailer when bubblewrap is there: it can read only `file` and write only `outDir` (a
/// folder of its own when ""). Blocks: not for the window's thread.
std::optional<QByteArray> runTool(QStringList args, const QString &file, const QString &outDir = {}, int timeoutMs = 10000);

/// Whether a thumbnail can be made for this MIME type (Qt reads it, or a thumbnailer does).
bool canThumb(const QString &mime);

/// The thumbnail of `path` (its type `mime`), at most `px` on its longer side: from the cache
/// when it is as new as the file, else made now and cached. A null image when none can be made
/// (failures are remembered, as the standard says, until the file changes). Files on network
/// mounts get only what is cached already. Thumbnailers run sandboxed when bubblewrap is there.
QImage get(const QString &path, const QString &mime, int px);

} // namespace uqportal::thumbs
