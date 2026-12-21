// The "Recent locations" place (Dolphin's): the folders opened lately in the file manager or the
// picker, newest first, kept in $XDG_STATE_HOME/uqportal/recent-folders (UQPORTAL_RECENT_FOLDERS
// names another file, for tests). One "<ms since the epoch>\t<path>" line per folder. Nothing
// is kept with show_recent off. Qt Core only.
#pragma once

#include <QList>
#include <QString>

namespace uqportal::recentfolders {

inline const QString kPlace = QStringLiteral("recent:folders");

/// How many folders are kept.
constexpr int kKeep = 50;

struct Visit {
    QString path;
    qint64 when = 0; // ms since the epoch
};

/// The file the visits are kept in.
QString statePath();
/// The visits in `text`, newest first as written; bad lines are left out.
QList<Visit> parse(const QString &text);
QString format(const QList<Visit> &visits);
/// `visits` with `path` first (moved there when it was already in), at most `keep` of them.
QList<Visit> noted(QList<Visit> visits, const QString &path, qint64 when, int keep = kKeep);

/// The kept visits.
QList<Visit> read();
/// Notes `path` as opened now; false when it couldn't be written. Writes nothing when it is
/// already the newest.
bool note(const QString &path);
/// Forgets them all.
bool clear();

} // namespace uqportal::recentfolders
