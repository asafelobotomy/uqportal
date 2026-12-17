// The "Changed today" and "Changed yesterday" places: the files in the home folder whose
// contents changed on that day, found by a walk below home (no index), newest first. Qt Core only.
#pragma once

#include <QDateTime>
#include <QString>
#include <utility>

namespace uqportal::changed {

inline const QString kToday = QStringLiteral("changed:today");
inline const QString kYesterday = QStringLiteral("changed:yesterday");

inline bool isPlace(const QString &path) { return path == kToday || path == kYesterday; }

/// The day the place lists, from its midnight to the next ([from, to)), for the time `now`.
inline std::pair<QDateTime, QDateTime> window(const QString &place, const QDateTime &now)
{
    const QDateTime midnight(now.date(), QTime(0, 0));
    if (place == kYesterday)
        return {midnight.addDays(-1), midnight};
    return {midnight, midnight.addDays(1)};
}

} // namespace uqportal::changed
