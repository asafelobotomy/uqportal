// One folder's entries for the dialog's list: sorted (folders first, by name / newest / largest),
// filtered (hidden files, the chosen filter's globs, the search box, folders only), and kept up
// to date with a file watch while the folder is shown. Folders load off the window's thread
// (folderloader.h): `loading` is true until the last entry is in, and `slow` once that has taken
// long enough to say so (a network drive that went away).
#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QSet>
#include <QList>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>

#include "folderloader.h"
#include "foldersizes.h"

namespace uqportal {

class FolderModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(bool showHidden MEMBER m_showHidden WRITE setShowHidden NOTIFY optionsChanged)
    Q_PROPERTY(QString sortKey MEMBER m_sortKey WRITE setSortKey NOTIFY optionsChanged)
    Q_PROPERTY(bool foldersFirst MEMBER m_foldersFirst WRITE setFoldersFirst NOTIFY optionsChanged)
    // The sort's other way round: Z to A, oldest first, smallest first.
    Q_PROPERTY(bool sortReverse MEMBER m_sortReverse WRITE setSortReverse NOTIFY optionsChanged)
    Q_PROPERTY(bool dirsOnly MEMBER m_dirsOnly WRITE setDirsOnly NOTIFY optionsChanged)
    Q_PROPERTY(QStringList globs MEMBER m_globs WRITE setGlobs NOTIFY optionsChanged)
    Q_PROPERTY(QString search MEMBER m_search WRITE setSearch NOTIFY optionsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString error READ error NOTIFY loadingChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool slow READ slow NOTIFY loadingChanged)
    Q_PROPERTY(bool writable READ writable NOTIFY loadingChanged)
    /// An archive that needs its password before it can be listed.
    Q_PROPERTY(bool locked READ locked NOTIFY loadingChanged)
    // Searching below the folder too (the search box with two or more letters).
    Q_PROPERTY(bool searchBelow MEMBER m_searchBelow WRITE setSearchBelow NOTIFY optionsChanged)
    // Searching inside text files too (three or more letters).
    Q_PROPERTY(bool searchInside MEMBER m_searchInside WRITE setSearchInside NOTIFY optionsChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    // The search row's narrowing (narrow.h): by kind, by when it last changed, by size.
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY optionsChanged)
    Q_PROPERTY(QString changed READ changed WRITE setChanged NOTIFY optionsChanged)
    Q_PROPERTY(QString sized READ sized WRITE setSized NOTIFY optionsChanged)
    Q_PROPERTY(bool narrowed READ narrowed NOTIFY optionsChanged)
    // Headings over the list (groups.h): "none", "date", "type", "size" or "name".
    Q_PROPERTY(QString groupBy MEMBER m_groupBy WRITE setGroupBy NOTIFY optionsChanged)
    /// What folders hold (App.sizes), for the sort by size; null leaves folders in name order.
    Q_PROPERTY(FolderSizes *sizes READ sizes WRITE setSizes NOTIFY optionsChanged)
    /// Goes up each time the rows change: a binding on it reads a row again (get(), data()).
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    /// Whether the rows last changed for a new list (another folder, search, sort or filter)
    /// rather than the same list kept up to date (a reload after a change on disk, more finds):
    /// the view goes back to the top for a new one only.
    Q_PROPERTY(bool fresh READ fresh NOTIFY revisionChanged)

public:
    enum Role { Name = Qt::UserRole + 1, Path, IsDir, Size, Modified, Icon, Mime, IsImage, Hidden, Thumb, Used, Where, Line, Group, Created, Owner, Perms, Game, Art, IsLink, Broken, Target, Count, Depth, Open };
    Q_ENUM(Role)

    using Item = FileItem;

    explicit FolderModel(QObject *parent = nullptr);
    ~FolderModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString folder() const { return m_folder; }
    void setFolder(const QString &folder);
    void setShowHidden(bool v);
    void setSortKey(const QString &v);
    void setFoldersFirst(bool v);
    void setSortReverse(bool v);
    void setDirsOnly(bool v);
    void setGlobs(const QStringList &v);
    void setSearch(const QString &v);
    void setGroupBy(const QString &v);
    FolderSizes *sizes() const { return m_sizes; }
    void setSizes(FolderSizes *sizes);
    int count() const { return int(m_items.size()); }
    int revision() const { return m_revision; }
    bool fresh() const { return m_fresh; }
    QString error() const { return m_error; }
    bool loading() const { return m_loading; }
    bool slow() const { return m_slow; }
    bool searching() const { return m_deepWatch.isRunning() || m_insideWatch.isRunning(); }
    QString kind() const { return m_narrow.kind; }
    QString changed() const { return m_narrow.when; }
    QString sized() const { return m_narrow.size; }
    bool narrowed() const { return m_narrow.any(); }
    void setKind(const QString &v) { setNarrow({v, m_narrow.when, m_narrow.size}); }
    void setChanged(const QString &v) { setNarrow({m_narrow.kind, v, m_narrow.size}); }
    void setSized(const QString &v) { setNarrow({m_narrow.kind, m_narrow.when, v}); }
    void setSearchInside(bool v);
    void setSearchBelow(bool v);
    /// Whether files can be made in the folder, once it has loaded.
    bool writable() const { return m_writable; }
    bool locked() const { return m_locked; }

    /// The row of `name`, or -1.
    Q_INVOKABLE int indexOf(const QString &name) const;
    /// The row of each path (-1 where it isn't shown), and the path of each row: for keeping a
    /// selection of thousands across a reload without a look through the list for each.
    Q_INVOKABLE QList<int> rowsOf(const QStringList &paths) const;
    Q_INVOKABLE QStringList pathsOf(const QList<int> &rows) const;
    /// {name, path, isDir, size, modified, icon, mime, isImage}; {} out of range.
    Q_INVOKABLE QVariantMap get(int row) const;
    /// Opens a folder of the list in place: what it holds follows it, a step in (or closes it,
    /// and every folder open inside it). Only real folders, and nothing shows while searching.
    Q_INVOKABLE void setOpen(const QString &path, bool open);
    Q_INVOKABLE bool isOpen(const QString &path) const { return m_open.contains(path); }
    /// The row of the opened folder that row `row` sits in, or -1 for one of the folder's own.
    Q_INVOKABLE int parentRow(int row) const;
    /// Reads the folder again; the rows shown stay until the new ones are all in.
    Q_INVOKABLE void reload();

    /// Whether `name` matches any of `globs` (case-insensitive). No globs match everything.
    static bool matches(const QString &name, const QList<QRegularExpression> &globs);
    /// `items` in the order the options ask for: by "name" (A to Z), "modified" (newest first),
    /// "size" (largest first), "type" (by kind, then name), "created" (newest made first) or
    /// "ending" (.jpg before .pdf, then name); `reverse` turns that round, but
    /// folders stay first when `foldersFirst`.
    static void sortItems(QList<Item> &items, const QString &key, bool foldersFirst, bool reverse = false);

signals:
    void folderChanged();
    void optionsChanged();
    void countChanged();
    void loadingChanged();
    void searchingChanged();
    /// The folder's last entry is in (or it couldn't be read).
    void loaded();
    void revisionChanged();

private:
    void fillTotals(QList<Item> &items) const;
    QPointer<FolderSizes> m_sizes;
    void refilter(bool fresh = true);
    void touched();
    static bool sameEntries(const QList<Item> &a, const QList<Item> &b);
    void startLoad(bool keepRows);
    void takeBatches(int from, int to);
    void startSearch();
    void setNarrow(const narrow::Narrow &n);
    /// Whether the options show `it` at all (hidden files, folders only, the filter's globs).
    bool shows(const Item &it) const;
    void loadBranch(const QString &path);
    void closeBranches();
    void addBranches(QList<Item> &out, const Item &parent) const;
    QList<Item> withBranches(const QList<Item> &rows) const;
    narrow::Narrow m_narrow;
    QSet<QString> m_open;                 // the folders opened in place
    QHash<QString, QList<Item>> m_kids;   // … and what each holds, as read
    QHash<QString, QFutureWatcher<FolderBatch> *> m_branchLoads;
    QString m_folder;
    QString m_error;
    bool m_showHidden = false;
    QString m_sortKey = QStringLiteral("name");
    bool m_foldersFirst = true;
    bool m_sortReverse = false;
    bool m_dirsOnly = false;
    QStringList m_globs;
    QList<QRegularExpression> m_globRes;
    QRegularExpression m_searchGlob; // the search when it has * or ?
    QString m_search;
    QString m_groupBy = QStringLiteral("none");
    QList<Item> m_all;   // everything in the folder
    QList<Item> m_sorted; // m_all in the order asked for (with groups set)
    bool m_sortedValid = false;
    QList<Item> m_items; // what is shown
    int m_revision = 0;
    bool m_fresh = true;
    bool m_again = false;      // another reload is due when this one ends
    qint64 m_lastLoadMs = 0;   // how long the folder took to read last time
    QElapsedTimer m_loadClock;
    QElapsedTimer m_changing;  // since changes on disk began coming
    QList<Item> m_pending; // a reload's entries, shown once they are all in
    bool m_keepRows = false;
    bool m_loading = false;
    bool m_slow = false;
    bool m_writable = false;
    bool m_locked = false;
    QFutureWatcher<FolderBatch> m_load;
    bool m_searchBelow = true;
    QList<Item> m_deep; // finds below the folder, shown after the folder's own
    QFutureWatcher<FolderBatch> m_deepWatch;
    bool m_searchInside = false;
    QList<Item> m_inside; // finds inside files, here and below
    QFutureWatcher<FolderBatch> m_insideWatch;
    QTimer m_searchDelay;
    QFileSystemWatcher m_watch;
    QTimer m_debounce;
    QTimer m_slowTimer;
};

} // namespace uqportal
