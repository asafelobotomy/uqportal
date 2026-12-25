// FolderModel's narrowing (the search row's kind, date and size) and the folders opened in
// place: each one's entries are read on the loader's threads, kept as read, and put after it in
// the folder's own order, a step in. Kept apart from foldermodel.cpp.
#include "foldermodel.h"

#include "mounts.h"

namespace uqportal {

void FolderModel::setNarrow(const narrow::Narrow &n)
{
    if (n == m_narrow)
        return;
    m_narrow = n;
    m_deepWatch.cancel();
    m_insideWatch.cancel();
    m_deep.clear();
    m_inside.clear();
    refilter();
    m_searchDelay.start();
    emit optionsChanged();
}

bool FolderModel::shows(const Item &it) const
{
    if (it.hidden && !m_showHidden && !m_search.startsWith(QLatin1Char('.')))
        return false;
    if (m_dirsOnly && !it.dir)
        return false;
    return it.dir || matches(it.name, m_globRes);
}

void FolderModel::setOpen(const QString &path, bool open)
{
    if (open == m_open.contains(path) || !m_folder.startsWith(QLatin1Char('/')))
        return;
    if (open) {
        m_open.insert(path);
        loadBranch(path);
        return;
    }
    // Closing takes the folders open inside it along.
    const QString below = path + QLatin1Char('/');
    const QSet<QString> was = m_open;
    for (const QString &p : was) {
        if (p != path && !p.startsWith(below))
            continue;
        m_open.remove(p);
        m_kids.remove(p);
        if (QFutureWatcher<FolderBatch> *w = m_branchLoads.take(p)) {
            w->cancel();
            w->deleteLater();
        }
        if (m_watch.directories().contains(p))
            m_watch.removePath(p);
    }
    refilter(false);
}

void FolderModel::closeBranches()
{
    for (QFutureWatcher<FolderBatch> *w : std::as_const(m_branchLoads)) {
        w->cancel();
        w->deleteLater();
    }
    m_branchLoads.clear();
    m_open.clear();
    m_kids.clear();
}

void FolderModel::loadBranch(const QString &path)
{
    if (m_branchLoads.contains(path))
        return; // the read on its way will do
    auto *w = new QFutureWatcher<FolderBatch>(this);
    m_branchLoads.insert(path, w);
    connect(w, &QFutureWatcher<FolderBatch>::finished, this, [this, w, path] {
        if (m_branchLoads.value(path) != w)
            return;
        m_branchLoads.remove(path);
        w->deleteLater();
        if (w->isCanceled() || !m_open.contains(path))
            return;
        QList<Item> kids;
        for (const FolderBatch &b : w->future().results())
            kids << b.items;
        m_kids.insert(path, kids);
        if (!m_watch.directories().contains(path) && !mounts::isSlow(path))
            m_watch.addPath(path);
        refilter(false);
    });
    w->setFuture(loadFolder(path));
}

void FolderModel::addBranches(QList<Item> &out, const Item &parent) const
{
    QList<Item> kids = m_kids.value(parent.path);
    fillTotals(kids);
    sortItems(kids, m_sortKey, m_foldersFirst, m_sortReverse);
    for (Item &kid : kids) {
        if (!shows(kid))
            continue;
        kid.depth = parent.depth + 1;
        kid.group = parent.group; // under its folder's heading
        out << kid;
        if (kid.dir && m_open.contains(kid.path))
            addBranches(out, kid);
    }
}

QList<FolderModel::Item> FolderModel::withBranches(const QList<Item> &rows) const
{
    QList<Item> out;
    out.reserve(rows.size());
    for (const Item &it : rows) {
        out << it;
        if (it.dir && m_open.contains(it.path))
            addBranches(out, it);
    }
    return out;
}

int FolderModel::parentRow(int row) const
{
    if (row < 0 || row >= m_items.size() || m_items[row].depth == 0)
        return -1;
    for (int r = row - 1; r >= 0; --r)
        if (m_items[r].depth < m_items[row].depth)
            return r;
    return -1;
}

} // namespace uqportal
