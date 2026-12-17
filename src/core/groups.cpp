#include "groups.h"

#include <QLocale>
#include <algorithm>

namespace uqportal::groups {

namespace {

// Broad kinds, in the order they show; anything not listed is "Other files".
struct Kind {
    const char *label;
    QStringList prefixes;
};
const QList<Kind> &kinds()
{
    static const QList<Kind> k = {
        {"Pictures", {QStringLiteral("image/")}},
        {"Videos", {QStringLiteral("video/")}},
        {"Music and sound", {QStringLiteral("audio/")}},
        {"Documents",
         {QStringLiteral("application/pdf"), QStringLiteral("application/vnd.oasis.opendocument"),
          QStringLiteral("application/vnd.openxmlformats"), QStringLiteral("application/msword"),
          QStringLiteral("application/vnd.ms-"), QStringLiteral("application/epub"), QStringLiteral("application/rtf"),
          QStringLiteral("text/markdown"), QStringLiteral("application/postscript")}},
        {"Text and code", {QStringLiteral("text/"), QStringLiteral("application/json"), QStringLiteral("application/xml"),
                           QStringLiteral("application/x-shellscript"), QStringLiteral("application/javascript"),
                           QStringLiteral("application/toml"), QStringLiteral("application/x-yaml")}},
        {"Archives and disk images",
         {QStringLiteral("application/zip"), QStringLiteral("application/x-7z"), QStringLiteral("application/x-tar"),
          QStringLiteral("application/x-compressed-tar"), QStringLiteral("application/x-bzip"), QStringLiteral("application/x-xz"),
          QStringLiteral("application/gzip"), QStringLiteral("application/zstd"), QStringLiteral("application/x-zstd"),
          QStringLiteral("application/vnd.rar"), QStringLiteral("application/x-rar"), QStringLiteral("application/x-cd-image"),
          QStringLiteral("application/x-iso9660"), QStringLiteral("application/vnd.efi"), QStringLiteral("application/x-raw-disk")}},
        {"Programs and packages",
         {QStringLiteral("application/x-executable"), QStringLiteral("application/x-pie-executable"),
          QStringLiteral("application/x-sharedlib"), QStringLiteral("application/x-msdownload"),
          QStringLiteral("application/x-ms-dos-executable"), QStringLiteral("application/x-msi"),
          QStringLiteral("application/vnd.appimage"), QStringLiteral("application/x-desktop"),
          QStringLiteral("application/vnd.flatpak"), QStringLiteral("application/x-alpm-package")}},
        {"Fonts", {QStringLiteral("font/"), QStringLiteral("application/x-font")}},
    };
    return k;
}

Group byType(const FileItem &it)
{
    if (it.dir)
        return {0, QStringLiteral("Folders")};
    const QList<Kind> &k = kinds();
    for (qsizetype i = 0; i < k.size(); ++i)
        for (const QString &p : k[i].prefixes)
            if (it.mime.startsWith(p))
                return {int(i) + 1, QString::fromLatin1(k[i].label)};
    return {int(k.size()) + 1, QStringLiteral("Other files")};
}

Group bySize(const FileItem &it)
{
    if (it.dir)
        return {0, QStringLiteral("Folders")};
    const qint64 s = it.size;
    // Largest first, as the size sort is.
    if (s >= 1024LL * 1024 * 1024)
        return {1, QStringLiteral("Huge (over 1 GB)")};
    if (s >= 100LL * 1024 * 1024)
        return {2, QStringLiteral("Large (100 MB to 1 GB)")};
    if (s >= 1024LL * 1024)
        return {3, QStringLiteral("Medium (1 to 100 MB)")};
    if (s >= 16LL * 1024)
        return {4, QStringLiteral("Small (16 KB to 1 MB)")};
    if (s > 0)
        return {5, QStringLiteral("Tiny (under 16 KB)")};
    return {6, QStringLiteral("Empty")};
}

Group byName(const FileItem &it)
{
    const QString n = it.name.startsWith(QLatin1Char('.')) ? it.name.mid(1) : it.name;
    const QChar c = n.isEmpty() ? QChar() : n.at(0).toUpper();
    if (c.isDigit())
        return {1, QStringLiteral("0–9")};
    if (c.isLetter())
        return {10 + c.unicode(), QString(c)};
    return {0, QStringLiteral("Symbols")};
}

// Newest first: today, yesterday, this week, last week, earlier this month, then each earlier
// month of the last twelve by name, then each year.
Group byDate(const FileItem &it, const QDateTime &now)
{
    if (!it.modified.isValid())
        return {1000000, QStringLiteral("No date")};
    const QDate d = it.modified.toLocalTime().date(), today = now.toLocalTime().date();
    const qint64 days = d.daysTo(today);
    if (days < 0)
        return {0, QStringLiteral("In the future")};
    if (days == 0)
        return {1, QStringLiteral("Today")};
    if (days == 1)
        return {2, QStringLiteral("Yesterday")};
    const QDate weekStart = today.addDays(1 - today.dayOfWeek());
    if (d >= weekStart)
        return {3, QStringLiteral("Earlier this week")};
    if (d >= weekStart.addDays(-7))
        return {4, QStringLiteral("Last week")};
    if (d.year() == today.year() && d.month() == today.month())
        return {5, QStringLiteral("Earlier this month")};
    const int monthsAgo = (today.year() - d.year()) * 12 + today.month() - d.month();
    if (monthsAgo < 12)
        return {10 + monthsAgo, QLocale(QLocale::English).toString(d, QStringLiteral("MMMM yyyy"))};
    return {100 + (today.year() - d.year()), QString::number(d.year())};
}

} // namespace

bool isKey(const QString &by)
{
    static const QStringList keys = {QStringLiteral("none"), QStringLiteral("date"), QStringLiteral("type"),
                                     QStringLiteral("size"), QStringLiteral("name")};
    return keys.contains(by);
}

Group of(const FileItem &item, const QString &by, const QDateTime &now)
{
    if (by == QLatin1String("date"))
        return byDate(item, now);
    if (by == QLatin1String("type"))
        return byType(item);
    if (by == QLatin1String("size"))
        return bySize(item);
    if (by == QLatin1String("name"))
        return byName(item);
    return {};
}

void arrange(QList<FileItem> &items, const QString &by, const QDateTime &now, bool reverse)
{
    if (!isKey(by) || by == QLatin1String("none")) {
        for (FileItem &it : items)
            it.group.clear();
        return;
    }
    QList<int> rank(items.size());
    for (qsizetype i = 0; i < items.size(); ++i) {
        const Group g = of(items[i], by, now);
        items[i].group = g.label;
        rank[i] = g.rank;
    }
    QList<qsizetype> order(items.size());
    for (qsizetype i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](qsizetype a, qsizetype b) {
        return reverse ? rank[a] > rank[b] : rank[a] < rank[b];
    });
    QList<FileItem> out;
    out.reserve(items.size());
    for (qsizetype i : std::as_const(order))
        out << std::move(items[i]);
    items = std::move(out);
}

} // namespace uqportal::groups
