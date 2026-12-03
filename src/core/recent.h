// Recently used files: the freedesktop bookmark file ($XDG_DATA_HOME/recently-used.xbel) that GTK
// and KDE apps write when they open or save a file, shown as the "Recent" place. Qt Core only.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

namespace uqportal::recent {

/// The place's path in the dialog (not a real folder).
inline const QString kPlace = QStringLiteral("recent:");

struct Entry {
    QString path;   // a local file
    QDateTime used; // the latest of added, modified and visited
};

/// The local files in xbel text, newest use first, each once.
QList<Entry> parse(const QString &xbel);

/// $XDG_DATA_HOME/recently-used.xbel (or ~/.local/share/recently-used.xbel).
QString xbelPath();

} // namespace uqportal::recent
