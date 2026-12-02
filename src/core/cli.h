// `uqportal` subcommands that need no window: status, enable, disable, config. uQ Settings' page
// and Bindle's module run only these. Each prints one JSON object (status, config) or a sentence.
#pragma once

#include <QStringList>
#include <QTextStream>

namespace uqportal {

/// Whether `args` (without the program name) is a CLI command rather than `service`.
bool isCliCommand(const QStringList &args);

/// Runs the command; the exit code (0 fine, 1 failed, 2 bad usage).
int runCli(const QStringList &args, QTextStream &out, QTextStream &err);

/// The portals.conf uqportal writes: $XDG_CONFIG_HOME/xdg-desktop-portal/<desktop>-portals.conf.
QString userConfFile();

/// The text xdg-desktop-portal would use without the user's file (the first system or user
/// fallback in its search order), or "" when there is none.
QString baseConf();

} // namespace uqportal
