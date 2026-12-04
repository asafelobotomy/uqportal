// Taking back what a job did (transfer::Step): a copy or a new file goes away again, a moved
// or renamed item goes back, and something sent to the trash is restored. Undo never destroys
// work: a copy that was changed since, or a new folder that has things in it, goes to the trash
// instead of being deleted, and nothing is put back over something that has taken its place.
// Qt Core only.
#pragma once

#include "transfer.h"

namespace uqportal::journal {

/// Undoes `steps`, the last first. "" when all of it was taken back, else what was left as is.
QString undo(const QList<transfer::Step> &steps);

/// Moves `path` to the trash and notes it. False when it couldn't be moved.
bool trash(const QString &path, QList<transfer::Step> *steps);

/// Puts something back from the trash (`inTrash` is its path under the trash's files/) to
/// `original`, and drops its trash record. False when `original` is taken or it is gone.
bool restore(const QString &inTrash, const QString &original);

} // namespace uqportal::journal
