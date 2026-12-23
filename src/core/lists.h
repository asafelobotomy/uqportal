// The places that are lists in their own order (newest first), not folders: Recent, Recent
// locations, Changed today and yesterday, Starred, and the trash.
#pragma once

#include "changed.h"
#include "keeps.h"
#include "recent.h"
#include "recentfolders.h"
#include "trash.h"

namespace uqportal {

inline bool isListPlace(const QString &path)
{
    return path == recent::kPlace || path == recentfolders::kPlace || path == trash::kPlace || changed::isPlace(path) || path == starred::kPlace;
}

} // namespace uqportal
