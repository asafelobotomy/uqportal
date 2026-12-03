// Recent: the freedesktop recently-used.xbel, and the Recent place in the folder model.
#include "foldermodel.h"
#include "recent.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

static QString xbel(const QStringList &rows)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<xbel version=\"1.0\" xmlns:bookmark=\"http://www.freedesktop.org/standards/desktop-bookmarks\">\n"
           + rows.join("\n") + "\n</xbel>\n";
}

static QString row(const QString &href, const QString &added, const QString &visited)
{
    return QString("<bookmark href=\"%1\" added=\"%2\" modified=\"%2\" visited=\"%3\"><info/></bookmark>").arg(href, added, visited);
}

class TstRecent : public QObject {
    Q_OBJECT
    QTemporaryDir data, files;

private slots:
    void initTestCase() { qputenv("XDG_DATA_HOME", data.path().toUtf8()); }

    void parse()
    {
        const auto all = recent::parse(xbel({
            row("file:///home/u/a.txt", "2026-01-01T10:00:00.000000Z", "2026-01-01T10:00:00.000000Z"),
            row("file:///home/u/my%20b.pdf", "2026-01-01T09:00:00Z", "2026-03-01T09:00:00Z"),
            row("https://example.org/x", "2026-05-01T09:00:00Z", "2026-05-01T09:00:00Z"),
            row("file:///home/u/a.txt", "2025-01-01T10:00:00Z", "2025-01-01T10:00:00Z"),
        }));
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].path, QString("/home/u/my b.pdf"));
        QCOMPARE(all[1].path, QString("/home/u/a.txt"));
        QCOMPARE(all[1].used.date(), QDate(2026, 1, 1));
        QVERIFY(recent::parse("not xml").isEmpty());
        QCOMPARE(recent::xbelPath(), data.path() + "/recently-used.xbel");
    }

    void place()
    {
        const QString a = files.path() + "/old.txt", b = files.path() + "/new.txt";
        for (const QString &p : {a, b}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QFile x(recent::xbelPath());
        QVERIFY(x.open(QIODevice::WriteOnly));
        x.write(xbel({row("file://" + a, "2026-01-01T00:00:00Z", "2026-01-01T00:00:00Z"),
                      row("file://" + b, "2026-02-01T00:00:00Z", "2026-02-01T00:00:00Z"),
                      row("file://" + files.path() + "/gone.txt", "2026-03-01T00:00:00Z", "2026-03-01T00:00:00Z")})
                    .toUtf8());
        x.close();
        FolderModel m;
        QSignalSpy spy(&m, &FolderModel::loaded);
        m.setSortKey("name");
        m.setFolder(recent::kPlace);
        QCOMPARE(m.folder(), recent::kPlace);
        QVERIFY(spy.wait(3000));
        QCOMPARE(m.count(), 2); // gone.txt left out
        QCOMPARE(m.get(0).value("name").toString(), QString("new.txt"));
        QCOMPARE(m.get(1).value("path").toString(), a);
        QVERIFY(!m.writable());
    }
};

QTEST_GUILESS_MAIN(TstRecent)
#include "tst_recent.moc"
