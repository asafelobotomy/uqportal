// Deleting things for good, away from the window: a folder goes thing by thing, so a big one can
// be watched and stopped (QDir::removeRecursively can be neither). A link goes, never what it
// points to. Runs on the calling thread; Jobs (jobs.h) runs it away from the window. Qt Core only.
#pragma once

#include "transfer.h"

namespace uqportal::removal {

enum class What {
    Paths,      // files and folders anywhere (Shift+Delete)
    FromTrash,  // things in a trash's files folder, with their records
    WholeTrash, // every trash of this user
};

/// Deletes `path` and all that is in it. False when something couldn't be deleted or the job
/// was stopped (hooks.cancelled); what was deleted until then stays deleted.
bool tree(const QString &path, const transfer::Hooks &hooks = {});

/// Deletes `paths` (ignored for WholeTrash). The result has no steps: nothing here can be
/// undone. `cancelled` when it was stopped part way.
transfer::Result run(What what, const QStringList &paths, const transfer::Hooks &hooks = {});

} // namespace uqportal::removal
