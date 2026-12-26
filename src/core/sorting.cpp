// FolderModel's order and lookups: the natural name compare, the sort by name, date, size or
// type, whether a reload found the same entries, and rows by path. Kept apart from
// foldermodel.cpp, and fast: a 50,000-file folder sorts in well under a tenth of a
// second (the items themselves never move until the order is known).
#include "foldermodel.h"
#include "foldersizes.h"

#include <algorithm>
#include <numeric>

#include <QHash>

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
        // One character each, case folded: what a case-insensitive compare does, without a
        // string made for each.
        const char32_t ca = QChar::toCaseFolded(char32_t(a[i].unicode())), cb = QChar::toCaseFolded(char32_t(b[j].unicode()));
        if (ca != cb)
            return ca < cb ? -1 : 1;
        ++i;
        ++j;
    }
    if (a.size() - i != b.size() - j)
        return (a.size() - i) < (b.size() - j) ? -1 : 1;
    return a.compare(b);
}

enum class Key { Name, Modified, Size, Type, Created, Ending };

// ".jpg" of "a.JPG" as "jpg"; "" for a folder, a name without a dot, or a dot file's own name.
QString endingOf(const FileItem &it)
{
    const qsizetype dot = it.name.lastIndexOf(QLatin1Char('.'));
    return it.dir || dot <= 0 ? QString() : it.name.mid(dot + 1).toLower();
}

// A file's size, or what a folder holds where that is known.
qint64 bytesIn(const FileItem &it) { return it.dir ? it.total : it.size; }

} // namespace

void FolderModel::sortItems(QList<Item> &items, const QString &key, bool foldersFirst, bool reverse)
{
    const Key k = key == QLatin1String("modified") ? Key::Modified
                : key == QLatin1String("size")     ? Key::Size
                : key == QLatin1String("type")     ? Key::Type
                : key == QLatin1String("created")  ? Key::Created
                : key == QLatin1String("ending")   ? Key::Ending
                                                   : Key::Name;
    // Each name's ending once, not at every compare.
    QHash<QString, QString> endings;
    if (k == Key::Ending)
        for (const Item &it : std::as_const(items))
            endings.insert(it.path, endingOf(it));
    // Whether `a` goes before `b` in the key's own direction (ties: by name).
    const auto before = [k, &endings](const Item &a, const Item &b) {
        // Where the filesystem doesn't say when a thing was made, it goes after those that do.
        if (k == Key::Created && a.created != b.created)
            return a.created.isValid() && (!b.created.isValid() || a.created > b.created);
        if (k == Key::Ending) {
            const QString ea = endings.value(a.path), eb = endings.value(b.path);
            if (ea != eb)
                return ea < eb;
        }
        if (k == Key::Modified && a.modified != b.modified)
            return a.modified > b.modified;
        if (k == Key::Size && bytesIn(a) != bytesIn(b))
            return bytesIn(a) > bytesIn(b);
        if (k == Key::Type && a.mime != b.mime)
            return a.mime < b.mime;
        return naturalCompare(a.name, b.name) < 0;
    };
    // The order first, as positions; the items move once, at the end.
    QList<qsizetype> order(items.size());
    std::iota(order.begin(), order.end(), qsizetype(0));
    std::stable_sort(order.begin(), order.end(), [&](qsizetype x, qsizetype y) {
        const Item &a = items[x], &b = items[y];
        if (foldersFirst && a.dir != b.dir)
            return a.dir;
        return reverse ? before(b, a) : before(a, b);
    });
    QList<Item> out;
    out.reserve(items.size());
    for (const qsizetype i : std::as_const(order))
        out << std::move(items[i]);
    items = std::move(out);
}

void FolderModel::setSizes(FolderSizes *sizes)
{
    if (sizes == m_sizes)
        return;
    if (m_sizes)
        disconnect(m_sizes, nullptr, this, nullptr);
    m_sizes = sizes;
    // Folders move to their place once every size is in, not one by one.
    if (m_sizes)
        connect(m_sizes, &FolderSizes::settled, this, [this] {
            if (m_sortKey != QLatin1String("size") || m_folder.contains(QLatin1Char(':')))
                return;
            QList<Item> again = m_sorted;
            fillTotals(again);
            const auto same = [](const Item &a, const Item &b) { return a.total == b.total; };
            if (std::equal(again.begin(), again.end(), m_sorted.begin(), m_sorted.end(), same))
                return;
            m_sortedValid = false;
            refilter(false);
        });
    m_sortedValid = false;
    refilter(false);
    emit optionsChanged();
}

void FolderModel::fillTotals(QList<Item> &items) const
{
    if (m_sortKey != QLatin1String("size"))
        return;
    for (Item &it : items)
        if (it.dir)
            it.total = m_sizes && !it.link ? m_sizes->bytesOf(it.path) : -1;
}

bool FolderModel::sameEntries(const QList<Item> &a, const QList<Item> &b)
{
    if (a.size() != b.size())
        return false;
    for (qsizetype i = 0; i < a.size(); ++i)
        if (a[i].path != b[i].path || a[i].size != b[i].size || a[i].modified != b[i].modified || a[i].dir != b[i].dir
            || a[i].perms != b[i].perms || a[i].ownerId != b[i].ownerId || a[i].art != b[i].art
            || a[i].count != b[i].count || a[i].icon != b[i].icon || a[i].target != b[i].target || a[i].broken != b[i].broken)
            return false;
    return true;
}

QList<int> FolderModel::rowsOf(const QStringList &paths) const
{
    QHash<QString, int> at;
    at.reserve(m_items.size());
    for (qsizetype i = 0; i < m_items.size(); ++i)
        at.insert(m_items[i].path, int(i));
    QList<int> out;
    for (const QString &p : paths)
        out << at.value(p, -1);
    return out;
}

QStringList FolderModel::pathsOf(const QList<int> &rows) const
{
    QStringList out;
    out.reserve(rows.size());
    for (const int r : rows)
        out << (r >= 0 && r < m_items.size() ? m_items[r].path : QString());
    return out;
}

} // namespace uqportal
