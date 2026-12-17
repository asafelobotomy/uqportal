#include "dirtree.h"

namespace uqportal {

DirTree::DirTree(QObject *parent) : QFileSystemModel(parent)
{
    setFilter(QDir::AllDirs | QDir::NoDotAndDotDot);
    // Folder icons come from the theme by name in QML; the model's own icons would need widgets.
    setOption(QFileSystemModel::DontUseCustomDirectoryIcons);
    setRootPath(QStringLiteral("/"));
}

int DirTree::columnCount(const QModelIndex &parent) const
{
    return parent.column() > 0 ? 0 : 1;
}

void DirTree::setShowHidden(bool on)
{
    if (on == m_hidden)
        return;
    m_hidden = on;
    setFilter(QDir::AllDirs | QDir::NoDotAndDotDot | (on ? QDir::Hidden : QDir::Filters()));
    emit showHiddenChanged();
}

QModelIndex DirTree::indexFor(const QString &path) const
{
    if (!path.startsWith(QLatin1Char('/')))
        return {};
    return index(path);
}

} // namespace uqportal
