// A folder's own icon (its colour, or a symbol): the `Icon=` line of the `.directory` file inside
// it, where Dolphin keeps it too, so both show the same. Only plain icon names are taken, never
// a path to a picture. Qt Core only.
#pragma once

#include <QString>

namespace uqportal::folderlook {

/// Whether `name` is a plain icon name ("folder-red"), not a path or something odd.
bool isIconName(const QString &name);
/// The `Icon=` of a `.directory` file's [Desktop Entry] ("" when none, or not a plain name).
QString iconIn(const QString &text);
/// `text` with that line set to `icon`, or taken out for ""; other lines stay as they are.
QString withIcon(const QString &text, const QString &icon);
/// The icon `folder` asks for ("" for the usual one).
QString iconOf(const QString &folder);
/// Gives `folder` the icon ("" for the usual one again). "" when done, else why not.
QString setIcon(const QString &folder, const QString &icon);
/// Whether a file of this type with these permission bits is a program to run (a script or a
/// binary with the run bit), as far as the menu's Run goes.
bool isProgram(const QString &mime, int perms);

} // namespace uqportal::folderlook
