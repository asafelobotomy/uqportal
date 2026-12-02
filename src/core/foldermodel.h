// One folder's entries for the dialog's list: sorted (folders first, by name / newest / largest),
// filtered (hidden files, the chosen filter's globs, the search box, folders only), and kept up
// to date with a file watch while the folder is shown.
#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QList>
#include <QRegularExpression>
#include <QTimer>

namespace uqportal {

class FolderModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(bool showHidden MEMBER m_showHidden WRITE setShowHidden NOTIFY optionsChanged)
    Q_PROPERTY(QString sortKey MEMBER m_sortKey WRITE setSortKey NOTIFY optionsChanged)
    Q_PROPERTY(bool foldersFirst MEMBER m_foldersFirst WRITE setFoldersFirst NOTIFY optionsChanged)
    Q_PROPERTY(bool dirsOnly MEMBER m_dirsOnly WRITE setDirsOnly NOTIFY optionsChanged)
    Q_PROPERTY(QStringList globs MEMBER m_globs WRITE setGlobs NOTIFY optionsChanged)
    Q_PROPERTY(QString search MEMBER m_search WRITE setSearch NOTIFY optionsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString error READ error NOTIFY folderChanged)

public:
    enum Role { Name = Qt::UserRole + 1, Path, IsDir, Size, Modified, Icon, Mime, IsImage, Hidden };
    Q_ENUM(Role)

    struct Item {
        QString name;
        QString path;
        bool dir = false;
        qint64 size = 0;
        QDateTime modified;
        QString icon;
        QString mime;
        bool hidden = false;
    };

    explicit FolderModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString folder() const { return m_folder; }
    void setFolder(const QString &folder);
    void setShowHidden(bool v);
    void setSortKey(const QString &v);
    void setFoldersFirst(bool v);
    void setDirsOnly(bool v);
    void setGlobs(const QStringList &v);
    void setSearch(const QString &v);
    int count() const { return int(m_items.size()); }
    QString error() const { return m_error; }

    /// The row of `name`, or -1.
    Q_INVOKABLE int indexOf(const QString &name) const;
    /// {name, path, isDir, size, modified, icon, mime, isImage}; {} out of range.
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE void reload();

    /// Whether `name` matches any of `globs` (case-insensitive). No globs match everything.
    static bool matches(const QString &name, const QList<QRegularExpression> &globs);
    /// `items` in the order the options ask for.
    static void sortItems(QList<Item> &items, const QString &key, bool foldersFirst);

signals:
    void folderChanged();
    void optionsChanged();
    void countChanged();

private:
    void refilter();
    QString m_folder;
    QString m_error;
    bool m_showHidden = false;
    QString m_sortKey = QStringLiteral("name");
    bool m_foldersFirst = true;
    bool m_dirsOnly = false;
    QStringList m_globs;
    QList<QRegularExpression> m_globRes;
    QString m_search;
    QList<Item> m_all;   // everything in the folder
    QList<Item> m_items; // what is shown
    QFileSystemWatcher m_watch;
    QTimer m_debounce;
};

} // namespace uqportal
