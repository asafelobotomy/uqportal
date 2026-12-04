// The text of a .desktop file (an app's entry, a service menu) as groups of keys. Qt Core only.
#pragma once

#include <QHash>
#include <QString>

namespace uqportal::desktopfile {

using Keys = QHash<QString, QString>;

/// Every "[Group]" with its "Key=value" lines, values unescaped (\n, \t, \s, \\). Comments and
/// blank lines are skipped; a key given twice keeps its first value.
QHash<QString, Keys> groups(const QString &text);

/// `key` in the user's language: "de_DE" tries Name[de_DE], then Name[de], then Name.
QString localised(const Keys &keys, const QString &key, const QString &locale);

/// "a;b;c;" → {a, b, c}.
QStringList list(const QString &value);

} // namespace uqportal::desktopfile
