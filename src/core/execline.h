// A desktop entry's Exec line turned into commands to run: the quoting and the field codes
// (%f %F %u %U %i %c %k %%) of the Desktop Entry specification. Used for apps ("Open with") and
// for apps' right-click entries (service menus). Qt Core only.
#pragma once

#include <QList>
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

/// Starts each command on its own (it outlives uqportal), in `workDir`; `inTerminal` runs them
/// in a terminal window (terminal::find). False when any couldn't be started.
bool start(const QList<QStringList> &commands, bool inTerminal, const QString &workDir);

} // namespace uqportal::execline
