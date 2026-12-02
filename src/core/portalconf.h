// Which portal backend xdg-desktop-portal uses for each interface: its <desktop>-portals.conf
// (man portals.conf). uQ's session is XDG_CURRENT_DESKTOP=Hyprland, so `uqportal enable` writes
// ~/.config/xdg-desktop-portal/hyprland-portals.conf, which wins over the system's copy. The text
// work is pure here; the file and the restart are in cli.cpp.
#pragma once

#include <QString>
#include <QStringList>

namespace uqportal::conf {

/// The interfaces uqportal provides.
inline const QStringList interfaces = {
    QStringLiteral("org.freedesktop.impl.portal.FileChooser"),
    QStringLiteral("org.freedesktop.impl.portal.AppChooser"),
};

/// The first line of a file uqportal created; only such a file is deleted again on disable.
inline const QString header = QStringLiteral("# Written by uqportal enable. `uqportal disable` takes it away.");

/// The first desktop name in `xdgCurrentDesktop` ("uQ:Hyprland" → "uq"), lower case; "hyprland"
/// when it is empty.
QString desktopName(const QString &xdgCurrentDesktop);

/// The folders xdg-desktop-portal reads portals.conf from, in its order, for a user config folder.
QStringList searchDirs(const QString &configHome);

/// `existing` (the user's file, empty when there is none) with every uqportal interface set to
/// "uq" in [preferred]. When `existing` is empty the result starts from `base` (the file that
/// would be used otherwise) and gets the header line.
QString enable(const QString &existing, const QString &base);

/// `text` without uqportal's lines. Empty when the file was uqportal's own and holds nothing the
/// user added: the caller then deletes it.
QString disable(const QString &text, const QString &base);

/// Whether `text` sends every uqportal interface to the uq backend.
bool isEnabled(const QString &text);

} // namespace uqportal::conf
