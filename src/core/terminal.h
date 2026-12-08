// The terminal that runs Terminal=true entries and "Open terminal here": $TERMINAL, else the
// first usable entry of xdg-terminals.list (the xdg-terminal-exec proposal, which uQ Settings
// writes), else the first of kyko, kitty, foot, konsole, alacritty, xterm found in $PATH.
// Qt Core only.
#pragma once

#include <QString>
#include <QStringList>
#include <optional>

namespace uqportal::terminal {

struct Terminal {
    QStringList argv;                    // the program and its own arguments
    QString execArg = QStringLiteral("-e"); // X-TerminalArgExec: put before a command ("" for none)
    QString dirArg;                      // X-TerminalArgDir: names the folder to start in ("" for none)
};

struct Env {
    QString path;          // $PATH
    QString terminal;      // $TERMINAL: a program name or path
    QStringList listFiles; // the xdg-terminals.list files, most important first
    QStringList appDirs;   // where desktop entries are looked up
};

/// The list files in `dirs` (config folders, then <data folder>/xdg-terminal-exec) for `desktops`
/// ($XDG_CURRENT_DESKTOP, lowercased): each folder's `<desktop>-xdg-terminals.list` before its
/// `xdg-terminals.list`.
QStringList listFiles(const QStringList &dirs, const QStringList &desktops);

/// The environment of this process.
Env env();

/// The terminal to use; nothing when none is installed.
std::optional<Terminal> find(const Env &e = env());

/// The command line that runs `command` in `t`.
QStringList running(const Terminal &t, const QStringList &command);

/// The command line that opens a shell in `t` in folder `dir` (it is also the working folder).
QStringList openingIn(const Terminal &t, const QString &dir);

} // namespace uqportal::terminal
