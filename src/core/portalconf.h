// Which portal backend xdg-desktop-portal uses for each interface: its <desktop>-portals.conf
// (man portals.conf). `uqportal enable` writes ~/.config/xdg-desktop-portal/<desktop>-portals.conf,
// which wins over the system's copy; on uQ (uQ:Hyprland) uQ's own uq-portals.conf routes it already. The text
// work is pure here; the file and the restart are in cli.cpp.
#pragma once

#include <QString>
#include <QStringList>

namespace uqportal::conf {

/// The interfaces uqportal provides; `enable` routes them all to it.
inline const QStringList interfaces = {
    QStringLiteral("org.freedesktop.impl.portal.FileChooser"),
    QStringLiteral("org.freedesktop.impl.portal.AppChooser"),
    QStringLiteral("org.freedesktop.impl.portal.Access"),
    QStringLiteral("org.freedesktop.impl.portal.Email"),
    QStringLiteral("org.freedesktop.impl.portal.Account"),
    QStringLiteral("org.freedesktop.impl.portal.DynamicLauncher"),
    QStringLiteral("org.freedesktop.impl.portal.Print"),
};

/// The interfaces whose routing means "uqportal is in use": the ones every `enable` has written.
/// One added later is routed by the next `enable` and listed by `notRouted` until then, so an
/// older install doesn't read as off.
inline const QStringList core = {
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

/// Whether `base` (the desktop's own routing, such as uQ's /usr/share/xdg-desktop-portal/uq-portals.conf)
/// already sends every uqportal interface to the uq backend. Then a user file only hides the
/// desktop's later routing: `enableOnDesktop` and `disableOnDesktop` are used instead.
bool desktopRoutes(const QString &base);

/// `enable` when the desktop routes everything already: empty (no user file, or delete ours) when
/// `existing` is empty or uqportal's own file holding nothing beyond `base`; else `enable(existing)`.
QString enableOnDesktop(const QString &existing, const QString &base);

/// `disable` when the desktop routes everything: a user file (`existing`, or ours made from `base`)
/// without uqportal's lines, so the desktop's `default=` backends answer instead. Never empty.
QString disableOnDesktop(const QString &existing, const QString &base);

/// Whether `text` sends every `core` interface to the uq backend.
bool isEnabled(const QString &text);

/// The interfaces in `interfaces` that `text` doesn't send to the uq backend, short names
/// ("Access"), in `interfaces`' order.
QStringList notRouted(const QString &text);

} // namespace uqportal::conf
