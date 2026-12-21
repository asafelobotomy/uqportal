#include "rowmodel.h"
#include "foldermodel.h"

#include <algorithm>

namespace uqportal {

RowModel::RowModel(QObject *parent) : QAbstractListModel(parent) {}

int RowModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : count(); }

QHash<int, QByteArray> RowModel::roleNames() const
{
    return {{First, "first"}, {Cells, "cells"}, {Group, "group"}};
}

QVariant RowModel::data(const QModelIndex &index, int role) const
{
    const int r = index.row();
    if (!index.isValid() || r >= count())
        return {};
    switch (role) {
    case First: return m_first[r];
    case Cells: return cellsOf(r);
    case Group: return m_groups[r];
    }
    return {};
}

QObject *RowModel::source() const { return m_source; }

void RowModel::setSource(QObject *source)
{
    auto *m = qobject_cast<FolderModel *>(source);
    if (m == m_source)
        return;
    if (m_source)
        disconnect(m_source, nullptr, this, nullptr);
    m_source = m;
    if (m)
        connect(m, &QAbstractItemModel::modelReset, this, [this] { rebuild(false); });
    rebuild(false);
    emit sourceChanged();
}

void RowModel::setColumns(int columns)
{
    columns = std::max(1, columns);
    if (columns == m_columns)
        return;
    m_columns = columns;
    rebuild(true); // a wider or narrower window keeps its place
    emit columnsChanged();
}

QList<int> RowModel::cut(const QStringList &groups, int columns)
{
    QList<int> first;
    for (int i = 0; i < groups.size(); ++i)
        if (first.isEmpty() || groups[i] != groups[i - 1] || i - first.last() >= columns)
            first << i;
    return first;
}

void RowModel::rebuild(bool inPlace)
{
    QStringList groups;
    const int n = m_source ? m_source->count() : 0;
    groups.reserve(n);
    for (int i = 0; i < n; ++i)
        groups << m_source->data(m_source->index(i), FolderModel::Group).toString();
    QList<int> first = cut(groups, m_columns);
    QStringList rowGroups;
    rowGroups.reserve(first.size());
    for (int f : std::as_const(first))
        rowGroups << groups[f];
    // A new list (another folder, a search) starts at the top. The same list kept up to date
    // (a file came or went on disk) changes its rows in place: the view stays where it was and
    // its rows aren't made again.
    const bool fresh = !m_source || (!inPlace && m_source->fresh()) || m_first.isEmpty() || first.isEmpty();
    if (fresh) {
        beginResetModel();
        m_first = std::move(first);
        m_groups = std::move(rowGroups);
        endResetModel();
        emit countChanged();
        return;
    }
    const int was = count(), now = int(first.size());
    if (now > was)
        beginInsertRows({}, was, now - 1);
    else if (now < was)
        beginRemoveRows({}, now, was - 1);
    m_first = std::move(first);
    m_groups = std::move(rowGroups);
    if (now > was)
        endInsertRows();
    else if (now < was)
        endRemoveRows();
    if (const int kept = std::min(was, now); kept > 0)
        emit dataChanged(index(0), index(kept - 1));
    if (now != was)
        emit countChanged();
}

int RowModel::rowOf(int file) const
{
    if (file < 0 || m_first.isEmpty() || (m_source && file >= m_source->count()))
        return -1;
    const auto it = std::upper_bound(m_first.begin(), m_first.end(), file);
    return int(it - m_first.begin()) - 1;
}

int RowModel::firstOf(int row) const { return row >= 0 && row < count() ? m_first[row] : -1; }

int RowModel::cellsOf(int row) const
{
    if (row < 0 || row >= count())
        return 0;
    const int end = row + 1 < count() ? m_first[row + 1] : (m_source ? m_source->count() : m_first[row]);
    return end - m_first[row];
}

int RowModel::vertical(int file, int rows) const
{
    const int r = rowOf(file);
    if (r < 0)
        return file;
    const int to = std::clamp(r + rows, 0, count() - 1);
    const int col = file - m_first[r];
    return m_first[to] + std::min(col, cellsOf(to) - 1);
}

QList<int> RowModel::filesIn(double x0, double y0, double x1, double y1, double cellW, double cellH, double headH) const
{
    QList<int> out;
    if (cellW <= 0 || cellH <= 0)
        return out;
    const double top = std::min(y0, y1), bottom = std::max(y0, y1);
    const int c0 = std::max(0, int(std::min(x0, x1) / cellW)), c1 = int(std::max(x0, x1) / cellW);
    double y = 0;
    for (int r = 0; r < count(); ++r) {
        if (!m_groups[r].isEmpty() && (r == 0 || m_groups[r] != m_groups[r - 1]))
            y += headH;
        if (y > bottom)
            break;
        if (y + cellH > top)
            for (int c = c0; c <= std::min(c1, cellsOf(r) - 1); ++c)
                out << m_first[r] + c;
        y += cellH;
    }
    return out;
}

} // namespace uqportal
