#include "foldermodel.h"
#include "archivefs.h"

#include <QDir>
#include <QFileInfo>
#include "folderlook.h"
#include "groups.h"
#include "insidesearch.h"
#include "mounts.h"
#include "lists.h"
#include "recent.h"
#include "trash.h"
#include <algorithm>

namespace uqportal {

FolderModel::FolderModel(QObject *parent) : QAbstractListModel(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(200);
    connect(&m_debounce, &QTimer::timeout, this, &FolderModel::reload);
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this](const QString &dir) {
        if (dir != m_folder && m_open.contains(dir))
            loadBranch(dir);
        else
            touched();
    });
    m_slowTimer.setSingleShot(true);
    m_slowTimer.setInterval(1500);
    connect(&m_slowTimer, &QTimer::timeout, this, [this] {
        m_slow = m_loading;
        emit loadingChanged();
    });
    connect(&m_load, &QFutureWatcher<FolderBatch>::resultsReadyAt, this, &FolderModel::takeBatches);
    // A search below the folder starts once typing pauses.
    m_searchDelay.setSingleShot(true);
    m_searchDelay.setInterval(250);
    connect(&m_searchDelay, &QTimer::timeout, this, &FolderModel::startSearch);
    connect(&m_deepWatch, &QFutureWatcher<FolderBatch>::resultsReadyAt, this, [this](int from, int to) {
        for (int i = from; i < to; ++i)
            m_deep << m_deepWatch.resultAt(i).items;
        refilter(false);
    });
    connect(&m_deepWatch, &QFutureWatcher<FolderBatch>::started, this, &FolderModel::searchingChanged);
    connect(&m_deepWatch, &QFutureWatcher<FolderBatch>::finished, this, &FolderModel::searchingChanged);
    connect(&m_insideWatch, &QFutureWatcher<FolderBatch>::resultsReadyAt, this, [this](int from, int to) {
        for (int i = from; i < to; ++i)
            m_inside << m_insideWatch.resultAt(i).items;
        refilter(false);
    });
    connect(&m_insideWatch, &QFutureWatcher<FolderBatch>::started, this, &FolderModel::searchingChanged);
    connect(&m_insideWatch, &QFutureWatcher<FolderBatch>::finished, this, &FolderModel::searchingChanged);
}

FolderModel::~FolderModel()
{
    m_load.cancel();
    m_deepWatch.cancel();
    m_insideWatch.cancel();
}

void FolderModel::setSearchInside(bool v)
{
    if (v == m_searchInside)
        return;
    m_searchInside = v;
    startSearch();
    emit optionsChanged();
}

void FolderModel::setSearchBelow(bool v)
{
    if (v == m_searchBelow)
        return;
    m_searchBelow = v;
    startSearch();
    emit optionsChanged();
}

void FolderModel::startSearch()
{
    m_deepWatch.cancel();
    m_insideWatch.cancel();
    const bool had = !m_deep.isEmpty() || !m_inside.isEmpty();
    m_deep.clear();
    m_inside.clear();
    const bool local = m_folder.startsWith(QLatin1Char('/')) && !mounts::isSlow(m_folder);
    if (m_searchBelow && (m_search.size() >= 2 || (m_search.isEmpty() && m_narrow.any())) && local)
        m_deepWatch.setFuture(searchBelow(m_folder, m_search, m_showHidden, 8, 500, m_narrow));
    if (m_searchInside && m_search.size() >= 3 && local)
        m_insideWatch.setFuture(inside::search(m_folder, m_search, m_showHidden, m_searchBelow ? 8 : 1));
    if (had)
        refilter();
    emit searchingChanged();
}

int FolderModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(m_items.size()); }

QHash<int, QByteArray> FolderModel::roleNames() const
{
    return {{Name, "name"}, {Path, "path"},   {IsDir, "isDir"},     {Size, "size"},    {Modified, "modified"},
            {Icon, "iconName"}, {Mime, "mime"},   {IsImage, "isImage"}, {Hidden, "hidden"}, {Thumb, "thumb"}, {Used, "used"}, {Where, "where"}, {Line, "found"},
            {Group, "group"}, {Created, "created"}, {Owner, "owner"}, {Perms, "perms"}, {Game, "game"}, {Art, "art"},
            {IsLink, "isLink"}, {Broken, "broken"}, {Target, "target"}, {Count, "count"}, {Depth, "depth"}, {Open, "open"}};
}

QVariant FolderModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const Item &it = m_items[index.row()];
    switch (role) {
    case Qt::DisplayRole:
    case Name: return it.name;
    case Path: return it.path;
    case IsDir: return it.dir;
    case Size: return double(it.size);
    case Modified: return it.modified.toMSecsSinceEpoch();
    case Icon: return it.icon;
    case Mime: return it.mime;
    case IsImage: return it.mime.startsWith(QLatin1String("image/"));
    case Hidden: return it.hidden;
    case Thumb: return it.thumb;
    case Used: return double(it.used);
    case Where: return it.where;
    case Line: return it.line;
    case Group: return it.group;
    case Created: return it.created.isValid() ? double(it.created.toMSecsSinceEpoch()) : 0.0;
    case Owner: return ownerName(it.ownerId);
    case Perms: return permsText(it.perms);
    case IsLink: return it.link;
    case Broken: return it.broken;
    case Target: return it.target;
    case Count: return it.count;
    case Depth: return it.depth;
    case Open: return it.dir && m_open.contains(it.path);
    case Game: return it.game;
    case Art: return it.art;
    }
    return {};
}

void FolderModel::setFolder(const QString &folder)
{
    // An archive address keeps its "//" (archivefs.h), which cleanPath would fold.
    const QString clean = folder.isEmpty()               ? QDir::homePath()
                        : archivefs::isAddress(folder) ? folder
                                                         : QDir::cleanPath(folder);
    if (clean == m_folder)
        return;
    if (!m_watch.directories().isEmpty())
        m_watch.removePaths(m_watch.directories());
    m_folder = clean;
    closeBranches();
    m_deepWatch.cancel();
    m_insideWatch.cancel();
    m_deep.clear();
    m_inside.clear();
    startLoad(false);
    emit folderChanged();
}

void FolderModel::setShowHidden(bool v)
{
    if (v == m_showHidden)
        return;
    m_showHidden = v;
    refilter();
    emit optionsChanged();
}

void FolderModel::setSortKey(const QString &v)
{
    if (v == m_sortKey)
        return;
    m_sortKey = v;
    m_sortedValid = false;
    refilter();
    emit optionsChanged();
}

void FolderModel::setSortReverse(bool v)
{
    if (v == m_sortReverse)
        return;
    m_sortReverse = v;
    m_sortedValid = false;
    refilter();
    emit optionsChanged();
}

void FolderModel::setFoldersFirst(bool v)
{
    if (v == m_foldersFirst)
        return;
    m_foldersFirst = v;
    m_sortedValid = false;
    refilter();
    emit optionsChanged();
}

void FolderModel::setDirsOnly(bool v)
{
    if (v == m_dirsOnly)
        return;
    m_dirsOnly = v;
    refilter();
    emit optionsChanged();
}

void FolderModel::setGlobs(const QStringList &v)
{
    if (v == m_globs)
        return;
    m_globs = v;
    m_globRes.clear();
    for (const QString &g : v) {
        const QString re = QRegularExpression::wildcardToRegularExpression(g, QRegularExpression::UnanchoredWildcardConversion);
        m_globRes << QRegularExpression(QLatin1Char('^') + re + QLatin1Char('$'), QRegularExpression::CaseInsensitiveOption);
    }
    refilter();
    emit optionsChanged();
}

void FolderModel::setGroupBy(const QString &v)
{
    const QString by = groups::isKey(v) ? v : QStringLiteral("none");
    if (by == m_groupBy)
        return;
    m_groupBy = by;
    m_sortedValid = false;
    refilter();
    emit optionsChanged();
}

void FolderModel::setSearch(const QString &v)
{
    if (v == m_search)
        return;
    m_search = v;
    // "*.jpg", "IMG_20??": a pattern for the folder's own names (the filter bar, Ctrl+I).
    m_searchGlob = v.contains(QLatin1Char('*')) || v.contains(QLatin1Char('?'))
        ? QRegularExpression(QRegularExpression::wildcardToRegularExpression(v, QRegularExpression::UnanchoredWildcardConversion).prepend(QLatin1Char('^')).append(QLatin1Char('$')),
                             QRegularExpression::CaseInsensitiveOption)
        : QRegularExpression();
    m_deepWatch.cancel();
    m_insideWatch.cancel();
    m_deep.clear();
    m_inside.clear();
    refilter();
    m_searchDelay.start();
    emit optionsChanged();
}

void FolderModel::reload()
{
    // A read already on its way is let finish (in a folder that keeps changing, each new one
    // would stop the last and none would end); one more follows it.
    if (m_loading && m_keepRows) {
        m_again = true;
        return;
    }
    startLoad(true);
}

void FolderModel::touched()
{
    // Read again once changes pause for a moment (longer for a folder slow to read), but at
    // least every second or so while they don't: a copy into the folder shows as it goes.
    const int wait = int(std::clamp<qint64>(m_lastLoadMs / 2, 200, 2000));
    if (!m_debounce.isActive())
        m_changing.start();
    if (!m_debounce.isActive() || m_changing.elapsed() < std::max<qint64>(1000, 2 * m_lastLoadMs))
        m_debounce.start(wait);
}

void FolderModel::startLoad(bool keepRows)
{
    m_load.cancel();
    m_keepRows = keepRows;
    m_again = false;
    m_loadClock.start();
    m_pending.clear();
    // Loading before the list empties, so whoever reacts to the reset knows more is coming.
    m_loading = true;
    m_slow = false;
    if (!keepRows) {
        m_all.clear();
        m_sortedValid = false;
        m_error.clear();
        m_writable = false;
        m_locked = false;
        refilter();
    }
    m_slowTimer.start();
    emit loadingChanged();
    m_load.setFuture(loadFolder(m_folder));
}

void FolderModel::takeBatches(int from, int to)
{
    bool done = false;
    FolderBatch last;
    for (int i = from; i < to; ++i) {
        const FolderBatch b = m_load.resultAt(i);
        (m_keepRows ? m_pending : m_all) << b.items;
        if (b.done) {
            done = true;
            m_error = b.error;
            m_writable = b.writable;
            m_locked = b.locked;
            last = b;
        }
    }
    setCovers(m_keepRows ? m_pending : m_all, last.art);
    if (!done && m_keepRows)
        return;
    // A reload that found the same entries (a file's change of mode, a lock file come and gone)
    // changes nothing on screen.
    const bool same = done && m_keepRows && sameEntries(m_pending, m_all);
    if (done && m_keepRows)
        m_all = std::exchange(m_pending, {});
    if (!same)
        m_sortedValid = false;
    if (done) {
        m_loading = m_slow = false;
        m_slowTimer.stop();
        m_lastLoadMs = m_loadClock.elapsed();
        if (std::exchange(m_again, false))
            m_debounce.start(int(std::clamp<qint64>(m_lastLoadMs / 2, 200, 2000)));
        // A watch on a network mount would only ask the server again; local folders get one.
        QStringList watch = QStringList{m_folder} + last.artDirs;
        if (m_folder == trash::kPlace) {
            watch.clear();
            for (const QString &d : trash::dirs())
                watch << d + QStringLiteral("/files");
        }
        for (const QString &w : std::as_const(watch))
            if (m_error.isEmpty() && w.startsWith(QLatin1Char('/')) && !m_watch.directories().contains(w) && !mounts::isSlow(w))
                m_watch.addPath(w);
    }
    if (!same)
        refilter(!m_keepRows);
    if (done) {
        emit loadingChanged();
        emit loaded();
    }
}

bool FolderModel::matches(const QString &name, const QList<QRegularExpression> &globs)
{
    if (globs.isEmpty())
        return true;
    return std::any_of(globs.begin(), globs.end(), [&](const QRegularExpression &re) { return re.match(name).hasMatch(); });
}

void FolderModel::refilter(bool fresh)
{
    // The whole folder in order once, again only when it or the order changes: a search, the
    // hidden files or a filter then only pick from it.
    if (!m_sortedValid) {
        m_sorted = m_all;
        if (isListPlace(m_folder)) // newest first, whatever the sort
            std::stable_sort(m_sorted.begin(), m_sorted.end(), [](const Item &a, const Item &b) { return a.used > b.used; });
        else {
            fillTotals(m_sorted);
            sortItems(m_sorted, m_sortKey, m_foldersFirst, m_sortReverse);
            // Groups keep the sort inside them; they turn round with a sort by the same thing.
            static const QHash<QString, QString> same = {{QStringLiteral("date"), QStringLiteral("modified")},
                                                         {QStringLiteral("size"), QStringLiteral("size")},
                                                         {QStringLiteral("name"), QStringLiteral("name")},
                                                         {QStringLiteral("type"), QStringLiteral("type")}};
            groups::arrange(m_sorted, m_groupBy, QDateTime::currentDateTime(), m_sortReverse && same.value(m_groupBy) == m_sortKey);
        }
        m_sortedValid = true;
    }
    QList<Item> shown;
    shown.reserve(m_sorted.size());
    const QDateTime now = QDateTime::currentDateTime();
    for (const Item &it : std::as_const(m_sorted)) {
        if (!shows(it) || (m_narrow.any() && !narrow::passes(it, m_narrow, now)))
            continue;
        if (!m_search.isEmpty() && !(m_searchGlob.isValid() && !m_searchGlob.pattern().isEmpty()
                                         ? m_searchGlob.match(it.name).hasMatch()
                                         : it.name.contains(m_search, Qt::CaseInsensitive)))
            continue;
        shown << it;
    }
    // Finds below the folder come after its own, nearest folder first, in the order found.
    for (const Item &it : std::as_const(m_deep))
        if ((!m_dirsOnly || it.dir) && (it.dir || matches(it.name, m_globRes)) && (!m_search.isEmpty() || m_narrow.any()))
            shown << it;
    // Then the files that hold the words: a file already listed gets its line, the rest follow.
    if (!m_search.isEmpty() && !m_inside.isEmpty()) {
        QHash<QString, qsizetype> rows;
        for (qsizetype i = 0; i < shown.size(); ++i)
            rows.insert(shown[i].path, i);
        for (const Item &it : std::as_const(m_inside)) {
            if (const auto row = rows.constFind(it.path); row != rows.constEnd())
                shown[*row].line = it.line;
            else if (!m_dirsOnly && matches(it.name, m_globRes) && (!m_narrow.any() || narrow::passes(it, m_narrow, now)))
                shown << it;
        }
    }
    if (!m_open.isEmpty() && m_search.isEmpty() && !m_narrow.any())
        shown = withBranches(shown);
    m_fresh = fresh;
    beginResetModel();
    m_items = std::move(shown);
    ++m_revision;
    endResetModel();
    emit revisionChanged();
    emit countChanged();
}

int FolderModel::indexOf(const QString &name) const
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        if (m_items[i].name == name)
            return int(i);
    return -1;
}

QVariantMap FolderModel::get(int row) const
{
    if (row < 0 || row >= m_items.size())
        return {};
    const Item &it = m_items[row];
    return {{QStringLiteral("name"), it.name},       {QStringLiteral("path"), it.path},
            {QStringLiteral("isDir"), it.dir},       {QStringLiteral("size"), double(it.size)},
            {QStringLiteral("modified"), it.modified.toMSecsSinceEpoch()},
            {QStringLiteral("icon"), it.icon},       {QStringLiteral("mime"), it.mime},
            {QStringLiteral("isImage"), it.mime.startsWith(QLatin1String("image/"))},
            {QStringLiteral("thumb"), it.thumb},     {QStringLiteral("group"), it.group},
            {QStringLiteral("game"), it.game},       {QStringLiteral("art"), it.art},
            {QStringLiteral("isLink"), it.link},     {QStringLiteral("broken"), it.broken},
            {QStringLiteral("target"), it.target},   {QStringLiteral("count"), it.count},
            {QStringLiteral("runs"), !it.dir && folderlook::isProgram(it.mime, it.perms)},
            {QStringLiteral("depth"), it.depth},     {QStringLiteral("open"), it.dir && m_open.contains(it.path)}};
}

} // namespace uqportal
