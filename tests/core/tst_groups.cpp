// Grouping the list (groups.h): which heading each item gets and the order the groups come in.
#include "groups.h"

#include <QTest>

using namespace uqportal;

static FileItem item(const QString &name, const QString &mime, qint64 size, const QDateTime &modified, bool dir = false)
{
    FileItem it;
    it.name = name;
    it.mime = mime;
    it.size = size;
    it.modified = modified;
    it.dir = dir;
    return it;
}

class TstGroups : public QObject {
    Q_OBJECT
    // A Thursday, so "this week" has days before yesterday.
    const QDateTime now{QDate(2026, 12, 17), QTime(15, 0)};

private slots:
    void dates()
    {
        const auto label = [&](const QDate &d) { return groups::of(item("a", "text/plain", 1, QDateTime(d, QTime(9, 0))), "date", now).label; };
        QCOMPARE(label(QDate(2026, 12, 17)), QString("Today"));
        QCOMPARE(label(QDate(2026, 12, 16)), QString("Yesterday"));
        QCOMPARE(label(QDate(2026, 12, 14)), QString("Earlier this week")); // Monday
        QCOMPARE(label(QDate(2026, 12, 8)), QString("Last week"));
        QCOMPARE(label(QDate(2026, 12, 2)), QString("Earlier this month"));
        QCOMPARE(label(QDate(2026, 11, 20)), QString("November 2026"));
        QCOMPARE(label(QDate(2026, 1, 3)), QString("January 2026"));
        QCOMPARE(label(QDate(2025, 6, 1)), QString("2025"));
        QCOMPARE(label(QDate(2027, 1, 1)), QString("In the future"));
    }
    void kindsSizesNames()
    {
        const QDateTime t = now;
        QCOMPARE(groups::of(item("x", "image/png", 1, t), "type", now).label, QString("Pictures"));
        QCOMPARE(groups::of(item("x", "application/pdf", 1, t), "type", now).label, QString("Documents"));
        QCOMPARE(groups::of(item("x", "application/x-compressed-tar", 1, t), "type", now).label, QString("Archives and disk images"));
        QCOMPARE(groups::of(item("x", "inode/directory", 0, t, true), "type", now).label, QString("Folders"));
        QCOMPARE(groups::of(item("x", "application/x-what", 1, t), "type", now).label, QString("Other files"));
        QCOMPARE(groups::of(item("x", "a/b", 0, t), "size", now).label, QString("Empty"));
        QCOMPARE(groups::of(item("x", "a/b", 2LL << 30, t), "size", now).label, QString("Huge (over 1 GB)"));
        QCOMPARE(groups::of(item("x", "a/b", 5 << 20, t), "size", now).label, QString("Medium (1 to 100 MB)"));
        QCOMPARE(groups::of(item("beach.png", "a/b", 1, t), "name", now).label, QString("B"));
        QCOMPARE(groups::of(item(".config", "a/b", 1, t), "name", now).label, QString("C"));
        QCOMPARE(groups::of(item("2026 taxes", "a/b", 1, t), "name", now).label, QString("0–9"));
        QCOMPARE(groups::of(item("x", "a/b", 1, t), "none", now).label, QString());
    }
    void arrangeKeepsTheSortInsideGroups()
    {
        const QDateTime today(QDate(2026, 12, 17), QTime(9, 0)), old(QDate(2025, 3, 1), QTime(9, 0));
        // Sorted by name already; grouped by date, newest group first, names stay in order.
        QList<FileItem> items = {item("a", "t/p", 1, old), item("b", "t/p", 1, today), item("c", "t/p", 1, old), item("d", "t/p", 1, today)};
        groups::arrange(items, "date", now);
        QStringList names;
        for (const FileItem &it : items)
            names << it.name + "/" + it.group;
        QCOMPARE(names, QStringList({"b/Today", "d/Today", "a/2025", "c/2025"}));
        groups::arrange(items, "date", now, true);
        QCOMPARE(items.first().group, QString("2025"));
        groups::arrange(items, "none", now);
        QVERIFY(items.first().group.isEmpty());
        QVERIFY(!groups::isKey("colour"));
    }
};

QTEST_GUILESS_MAIN(TstGroups)
#include "tst_groups.moc"
