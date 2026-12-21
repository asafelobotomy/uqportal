// The file list's screen rows (rowmodel.h): cut at the width and at every group, the keyboard's
// up and down, and the drag-select band.
#include "rowmodel.h"
#include "foldermodel.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <QTest>

using namespace uqportal;

class TstRowModel : public QObject {
    Q_OBJECT
private slots:
    void cutAtWidthAndGroups()
    {
        QCOMPARE(RowModel::cut({"", "", "", "", ""}, 2), QList<int>({0, 2, 4}));
        QCOMPARE(RowModel::cut({"A", "A", "A", "B", "C", "C"}, 2), QList<int>({0, 2, 3, 4}));
        QCOMPARE(RowModel::cut({"", "", ""}, 1), QList<int>({0, 1, 2}));
        QCOMPARE(RowModel::cut({}, 3), QList<int>());
    }
    void keysAndBandOverARealFolder()
    {
        QTemporaryDir d;
        for (const char *n : {"a", "b", "c", "d", "e"}) {
            QFile f(d.filePath(QLatin1String(n)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        FolderModel m;
        QSignalSpy loaded(&m, &FolderModel::loaded);
        m.setFolder(d.path());
        QVERIFY(loaded.wait(3000));
        RowModel rows;
        rows.setSource(&m);
        rows.setColumns(2);
        QCOMPARE(rows.count(), 3);
        QCOMPARE(rows.rowOf(3), 1);
        QCOMPARE(rows.cellsOf(2), 1);
        QCOMPARE(rows.vertical(1, 1), 3);
        QCOMPARE(rows.vertical(3, 1), 4); // the last row has one cell: its last
        QCOMPARE(rows.vertical(4, -1), 2);
        QCOMPARE(rows.vertical(0, -5), 0);
        // A band over both cells of the first row and into the second.
        QCOMPARE(rows.filesIn(10, 5, 150, 40, 100, 34, 0), QList<int>({0, 1, 2, 3}));
        QCOMPARE(rows.filesIn(110, 70, 120, 80, 100, 34, 0), QList<int>()); // past the last cell
        // Grouped by name: every file starts its own group, so its own row under a heading.
        m.setGroupBy("name");
        QCOMPARE(rows.count(), 5);
        QCOMPARE(rows.data(rows.index(1), RowModel::Group).toString(), QString("B"));
        // Heading 20, row 34: the second row's cell spans y 74..108.
        QCOMPARE(rows.filesIn(0, 80, 10, 90, 100, 34, 20), QList<int>({1}));
        rows.setColumns(1);
        QCOMPARE(rows.count(), 5);
    }
    // A file come on disk changes the rows in place (the view keeps its place and its rows);
    // another folder resets them (the view goes back to the top).
    void keepsRowsOnAReload()
    {
        QTemporaryDir d;
        for (int i = 0; i < 9; ++i) {
            QFile f(d.filePath(QString("f%1").arg(i)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        FolderModel m;
        QSignalSpy loaded(&m, &FolderModel::loaded);
        m.setFolder(d.path());
        QVERIFY(loaded.wait(3000));
        RowModel rows;
        rows.setSource(&m);
        rows.setColumns(4);
        QCOMPARE(rows.count(), 3);
        QSignalSpy resets(&rows, &QAbstractItemModel::modelReset), added(&rows, &QAbstractItemModel::rowsInserted),
            changed(&rows, &QAbstractItemModel::dataChanged);
        for (const char *n : {"a1", "a2", "a3", "a4"}) {
            QFile f(d.filePath(QLatin1String(n)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QTRY_COMPARE_WITH_TIMEOUT(m.count(), 13, 5000);
        QCOMPARE(rows.count(), 4);
        QCOMPARE(resets.count(), 0);
        QVERIFY(added.count() >= 1);
        QVERIFY(changed.count() >= 1);
        QCOMPARE(rows.cellsOf(3), 1);
        // A wider window keeps its place too.
        rows.setColumns(13);
        QCOMPARE(rows.count(), 1);
        QCOMPARE(resets.count(), 0);
        QTemporaryDir other;
        m.setFolder(other.path());
        QVERIFY(resets.count() >= 1);
    }
};

QTEST_GUILESS_MAIN(TstRowModel)
#include "tst_rowmodel.moc"
