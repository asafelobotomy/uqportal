// The side list's folder tree (Folders, F7): every folder from / down, read as they are opened,
// without files. A QFileSystemModel with one column and path helpers for QML. Qt Gui.
#pragma once

#include <QFileSystemModel>

namespace uqportal {

class DirTree : public QFileSystemModel {
    Q_OBJECT
    /// Folders whose names start with a dot too.
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)

public:
    explicit DirTree(QObject *parent = nullptr);
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    bool showHidden() const { return m_hidden; }
    void setShowHidden(bool on);

    /// The row of `path` (an invalid index when it isn't a folder on this computer).
    Q_INVOKABLE QModelIndex indexFor(const QString &path) const;
    /// The folder at `index`.
    Q_INVOKABLE QString pathFor(const QModelIndex &index) const { return filePath(index); }

signals:
    void showHiddenChanged();

private:
    bool m_hidden = false;
};

} // namespace uqportal
