// The file list's rows on screen: FolderModel's items cut into rows of `columns` (one in the
// list, as many as fit in the grid), a new row at every new group so each group starts on a line
// of its own under its heading (ListView sections, FileList.qml). Selection, the keyboard and the
// drag-select band still count in file rows (FolderModel's); this says where each one sits.
#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QPointer>

namespace uqportal {

class FolderModel;

class RowModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QObject *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { First = Qt::UserRole + 1, Cells, Group };

    explicit RowModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QObject *source() const;
    void setSource(QObject *source);
    int columns() const { return m_columns; }
    void setColumns(int columns);
    int count() const { return int(m_first.size()); }

    /// The screen row holding file row `file` (-1 when there is none).
    Q_INVOKABLE int rowOf(int file) const;
    Q_INVOKABLE int firstOf(int row) const;
    Q_INVOKABLE int cellsOf(int row) const;
    /// The file `rows` screen rows above (negative) or below `file`, in the same column where the
    /// row has one, else its last; `file` itself at either end.
    Q_INVOKABLE int vertical(int file, int rows) const;
    /// The file rows a band from (x0, y0) to (x1, y1) touches, in the list's content coordinates,
    /// with cells `cellW` × `cellH` and `headH` for each group's heading.
    Q_INVOKABLE QList<int> filesIn(double x0, double y0, double x1, double y1, double cellW, double cellH,
                                   double headH) const;

    /// The rows for these groups ("" for none) cut at `columns`: each row's first file row.
    static QList<int> cut(const QStringList &groups, int columns);

signals:
    void sourceChanged();
    void columnsChanged();
    void countChanged();

private:
    void rebuild(bool inPlace);
    QPointer<FolderModel> m_source;
    int m_columns = 1;
    QList<int> m_first;
    QStringList m_groups; // each row's group
};

} // namespace uqportal
