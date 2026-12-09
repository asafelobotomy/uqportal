// What a `uqportal …` command line asks for: the portal service, a subcommand without a window
// (cli.h), or the file manager: with the folders and files to show, or waiting for "Show in
// folder" on the bus. Qt Core only.
#pragma once

#include <QString>
#include <QStringList>

namespace uqportal::launch {

enum class Kind {
    Files,   // the file manager: `uqportal`, `uqportal ~/Music`, `uqportal open file:///tmp`,
             // `uqportal --archive x.zip` (what is in it, archivefs.h)
    Service, // `uqportal service`
    Daemon,  // `uqportal --daemon`: D-Bus started it for FileManager1; no window until asked
    Cli,     // status, enable, disable, config, --help, --version
    Unknown, // a word that is neither a command nor a path
};

struct Launch {
    Kind kind = Kind::Files;
    QStringList paths; // Files: absolute paths (archive addresses after --archive), in the order given
    bool select = false; // Files: `--select`, show each path picked in the folder it is in
};

/// "file:///a%20b" → "/a b", "~/x" → home + "/x", "x" → cwd + "/x"; cleaned ("/a/../b" → "/b").
/// An archive address ("archive:/a/b.zip//x") stays one.
QString toPath(const QString &arg, const QString &cwd, const QString &home);

/// Whether `arg` reads as a place rather than a command: a file:// URI, or it starts with "/",
/// "~" or ".", or it has a "/" in it.
bool looksLikePath(const QString &arg);

/// `args` is the command line without the program name. A bare word counts as a path when
/// something by that name is in `cwd`.
Launch parse(const QStringList &args, const QString &cwd, const QString &home);

/// Whether a window could open: the Wayland socket that WAYLAND_DISPLAY names (relative to
/// XDG_RUNTIME_DIR, or absolute) takes a connection, or DISPLAY is set for X11. At the end of a
/// session the variables outlive the compositor, and Qt aborts in QGuiApplication when its socket
/// is gone, so a window-less check comes first. Neither set: whether "wayland-0" answers, as
/// libwayland falls back to it.
bool displayReachable(const QString &wayland, const QString &runtimeDir, const QString &x11);

} // namespace uqportal::launch
