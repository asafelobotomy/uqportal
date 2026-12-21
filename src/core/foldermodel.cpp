#include "foldermodel.h"
#include "archivefs.h"

#include <QDir>
#include <QFileInfo>
#include "groups.h"
#include "insidesearch.h"
#include "mounts.h"
#include "changed.h"
#include "recent.h"
#include "trash.h"
#include <algorithm>

namespace uqportal {

namespace {

// "a2" before "a10", any case: runs of digits compare as numbers (whatever the locale).
int naturalCompare(const QString &a, const QString &b)
{
    qsizetype i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {
            qsizetype ei = i, ej = j;
            while (ei < a.size() && a[ei].isDigit())
                ++ei;
            while (ej < b.size() && b[ej].isDigit())
                ++ej;
            // Leading zeros don't count: "007" and "7" are the same number.
            auto digits = [](const QString &s, qsizetype from, qsizetype to) {
                while (from + 1 < to && s[from] == QLatin1Char('0'))
                    ++from;
                return QStringView(s).mid(from, to - from);
            };
            const QStringView ta = digits(a, i, ei), tb = digits(b, j, ej);
            if (ta.size() != tb.size())
                return ta.size() < tb.size() ? -1 : 1;
            if (const int c = ta.compare(tb))
                return c;
            i = ei;
            j = ej;
            continue;
        }
        const int c = QString::compare(a.mid(i, 1), b.mid(j, 1), Qt::CaseInsensitive);
        if (c)
            return c;
        ++i;
        ++j;
    }
    if (a.size() - i != b.size() - j)
        return (a.size() - i) < (b.size() - j) ? -1 : 1;
    return a.compare(b);
}

} // namespace

FolderModel::FolderModel(QObject *parent) : QAbstractListModel(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(200);
    connect(&m_debounce, &QTimer::timeout, this, &FolderModel::reload);
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, &m_debounce, qOverload<>(&QTimer::start));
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
        refilter();
    });
    connect(&m_deepWatch, &QFutureWatcher<FolderBatch>::started, this, &FolderModel::searchingChanged);
    connect(&m_deepWatch, &QFutureWatcher<FolderBatch>::finished, this, &FolderModel::searchingChanged);
    connect(&m_insideWatch, &QFutureWatcher<FolderBatch>::resultsReadyAt, this, [this](int from, int to) {
        for (int i = from; i < to; ++i)
            m_inside << m_insideWatch.resultAt(i).items;
        refilter();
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
    if (m_searchBelow && m_search.size() >= 2 && local)
        m_deepWatch.setFuture(searchBelow(m_folder, m_search, m_showHidden));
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
            {Group, "group"}, {Created, "created"}, {Owner, "owner"}, {Perms, "perms"}, {Game, "game"}, {Art, "art"}};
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
    refilter();
    emit optionsChanged();
}

void FolderModel::setSortReverse(bool v)
{
    if (v == m_sortReverse)
        return;
    m_sortReverse = v;
    refilter();
    emit optionsChanged();
}

void FolderModel::setFoldersFirst(bool v)
{
    if (v == m_foldersFirst)
        return;
    m_foldersFirst = v;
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
    startLoad(true);
}

void FolderModel::startLoad(bool keepRows)
{
    m_load.cancel();
    m_keepRows = keepRows;
    m_pending.clear();
    // Loading before the list empties, so whoever reacts to the reset knows more is coming.
    m_loading = true;
    m_slow = false;
    if (!keepRows) {
        m_all.clear();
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
    if (done && m_keepRows)
        m_all = std::exchange(m_pending, {});
    if (!done && m_keepRows)
        return;
    if (done) {
        m_loading = m_slow = false;
        m_slowTimer.stop();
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
    refilter();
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

void FolderModel::sortItems(QList<Item> &items, const QString &key, bool foldersFirst, bool reverse)
{
    // Whether `a` goes before `b` in the key's own direction (ties: by name).
    const auto before = [&](const Item &a, const Item &b) {
        if (key == QLatin1String("modified") && a.modified != b.modified)
            return a.modified > b.modified;
        if (key == QLatin1String("size") && a.size != b.size)
            return a.size > b.size;
        if (key == QLatin1String("type") && a.mime != b.mime)
            return a.mime < b.mime;
        return naturalCompare(a.name, b.name) < 0;
    };
    std::stable_sort(items.begin(), items.end(), [&](const Item &a, const Item &b) {
        if (foldersFirst && a.dir != b.dir)
            return a.dir;
        return reverse ? before(b, a) : before(a, b);
    });
}

void FolderModel::refilter()
{
    QList<Item> shown;
    for (const Item &it : std::as_const(m_all)) {
        if (it.hidden && !m_showHidden && !m_search.startsWith(QLatin1Char('.')))
            continue;
        if (m_dirsOnly && !it.dir)
            continue;
        if (!it.dir && !matches(it.name, m_globRes))
            continue;
        if (!m_search.isEmpty() && !(m_searchGlob.isValid() && !m_searchGlob.pattern().isEmpty()
                                         ? m_searchGlob.match(it.name).hasMatch()
                                         : it.name.contains(m_search, Qt::CaseInsensitive)))
            continue;
        shown << it;
    }
    if (m_folder == recent::kPlace || m_folder == trash::kPlace || changed::isPlace(m_folder)) // newest first, whatever the sort
        std::stable_sort(shown.begin(), shown.end(), [](const Item &a, const Item &b) { return a.used > b.used; });
    else {
        sortItems(shown, m_sortKey, m_foldersFirst, m_sortReverse);
        // Groups keep the sort inside them; they turn round with a sort by the same thing.
        static const QHash<QString, QString> same = {{QStringLiteral("date"), QStringLiteral("modified")},
                                                     {QStringLiteral("size"), QStringLiteral("size")},
                                                     {QStringLiteral("name"), QStringLiteral("name")},
                                                     {QStringLiteral("type"), QStringLiteral("type")}};
        groups::arrange(shown, m_groupBy, QDateTime::currentDateTime(), m_sortReverse && same.value(m_groupBy) == m_sortKey);
    }
    // Finds below the folder come after its own, nearest folder first, in the order found.
    for (const Item &it : std::as_const(m_deep))
        if ((!m_dirsOnly || it.dir) && (it.dir || matches(it.name, m_globRes)) && !m_search.isEmpty())
            shown << it;
    // Then the files that hold the words: a file already listed gets its line, the rest follow.
    if (!m_search.isEmpty() && !m_inside.isEmpty()) {
        QHash<QString, qsizetype> rows;
        for (qsizetype i = 0; i < shown.size(); ++i)
            rows.insert(shown[i].path, i);
        for (const Item &it : std::as_const(m_inside)) {
            if (const auto row = rows.constFind(it.path); row != rows.constEnd())
                shown[*row].line = it.line;
            else if (!m_dirsOnly && matches(it.name, m_globRes))
                shown << it;
        }
    }
    beginResetModel();
    m_items = shown;
    endResetModel();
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
            {QStringLiteral("game"), it.game},       {QStringLiteral("art"), it.art}};
}

} // namespace uqportal
