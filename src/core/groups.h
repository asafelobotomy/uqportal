// Grouping the list under headings, as Dolphin's "Show in groups" does, apart from the sort
// (Dolphin 26.08): by when a thing changed ("Today", "Last week", "March 2026"), by kind
// ("Pictures", "Documents"), by size ("Large (100 MB to 1 GB)") or by first letter. Items are
// put in their groups' order first, then in the sort's order inside each group. Plain data, no Qt
// GUI: FolderModel calls it, and tests/core/tst_groups.cpp checks it.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include "folderloader.h"

namespace uqportal::groups {

/// The groupings: "none", "date", "type", "size", "name".
bool isKey(const QString &by);

/// The group of one item, with where that group goes: a lower rank shows first.
struct Group {
    int rank = 0;
    QString label;
};
/// `item`'s group under `by` ("none": no group), measuring dates from `now`.
Group of(const FileItem &item, const QString &by, const QDateTime &now);

/// Sets each item's `group` and moves the items, keeping their order inside a group, so that
/// groups come in rank order (the other way round with `reverse`, as when the sort is by the same
/// thing turned round). Nothing moves for "none".
void arrange(QList<FileItem> &items, const QString &by, const QDateTime &now, bool reverse = false);

} // namespace uqportal::groups
