// A desktop entry's Exec line turned into commands to run: the quoting and the field codes
// (%f %F %u %U %i %c %k %%) of the Desktop Entry specification. Used for apps ("Open with") and
// for apps' right-click entries (service menus). Qt Core only.
#pragma once

#include <QHash>
#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace uqportal::execline {

struct Context {
    QString name;        // %c
    QString icon;        // %i becomes "--icon <icon>"
    QString desktopFile; // %k
};

/// `exec` split into arguments the way KDE and a shell do: single quotes keep everything up to
/// the next one as written, double quotes group with a backslash escaping " ` $ and \, and a
/// backslash outside quotes takes the next character as written. Empty when a quote is left open.
QStringList split(const QString &exec);

/// The commands that open `paths` (absolute local paths): one with all of them for %F or %U,
/// one per path for %f or %u, and one without files when the line takes none. Empty when the
/// line is broken or names no program.
QList<QStringList> commands(const QString &exec, const QStringList &paths, const Context &ctx = {});

/// `args` (one command, split) with each %x in `codes` replaced; %% is a % and other codes are
/// dropped. Inside the script of `sh -c "…"` a value is quoted for the shell where it lands, so
/// a file name is never read as shell code. For thumbnailers' %i %o %u %s.
QStringList fillCodes(const QStringList &args, const QHash<QChar, QString> &codes);

/// Starts each command on its own (it outlives uqportal), in `workDir`; `inTerminal` runs them
/// in a terminal window (terminal::find). `extra` is added to their environment (an activation
/// token). False when any couldn't be started.
bool start(const QList<QStringList> &commands, bool inTerminal, const QString &workDir,
           const QHash<QString, QString> &extra = {});

/// Starts `argv` on its own in `workDir` with environment(extra). False when it couldn't start.
bool detach(const QStringList &argv, const QString &workDir, const QHash<QString, QString> &extra = {});

/// Leaves the variable `name` out of every app started from here: one uqportal set only for
/// itself (the service's QT_NO_XDG_DESKTOP_PORTAL), which would switch portals off in them.
void keepToSelf(const QString &name);

/// This process's environment without the keepToSelf() names, with `extra` added.
QProcessEnvironment environment(const QHash<QString, QString> &extra = {});

} // namespace uqportal::execline
