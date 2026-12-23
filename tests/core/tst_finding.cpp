// Finding and naming: narrowing by kind, date and size, the sorts by ending and by when a thing
// was made, folders opened in place, stars and saved searches.
#include "foldermodel.h"
#include "keeps.h"
#include "narrow.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

namespace {
void touch(const QString &path, qint64 size = 1)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.resize(size);
}
QStringList names(const FolderModel &m)
{
    QStringList out;
    for (int r = 0; r < m.count(); ++r)
        out << QString(m.get(r).value("depth").toInt(), QLatin1Char('>')) + m.get(r).value("name").toString();
    return out;
}
void load(FolderModel &m, const QString &folder)
{
    QSignalSpy loaded(&m, &FolderModel::loaded);
    m.setFolder(folder);
    QVERIFY(loaded.wait(5000));
}
} // namespace

class TstFinding : public QObject {
    Q_OBJECT
    QTemporaryDir m_home;
private slots:
    void initTestCase()
    {
        qputenv("HOME", m_home.path().toUtf8());
        qputenv("UQPORTAL_KEEPS", m_home.filePath("state").toUtf8());
    }

    void kinds()
    {
        QVERIFY(narrow::isKind("image/png", false, "picture"));
        QVERIFY(narrow::isKind("application/pdf", false, "document"));
        QVERIFY(narrow::isKind("application/vnd.oasis.opendocument.text", false, "document"));
        QVERIFY(narrow::isKind("application/epub+zip", false, "document"));
        QVERIFY(!narrow::isKind("application/epub+zip", false, "archive"));
        QVERIFY(narrow::isKind("application/x-compressed-tar", false, "archive"));
        QVERIFY(narrow::isKind("inode/directory", true, "folder"));
        QVERIFY(!narrow::isKind("inode/directory", true, "picture"));
        QVERIFY(narrow::isKind("anything/at-all", false, ""));
    }

    void datesAndSizes()
    {
        const QDateTime now(QDate(2026, 12, 23), QTime(15, 0));
        FileItem it;
        it.mime = "image/png";
        it.size = 5 * 1024 * 1024;
        it.modified = now.addSecs(-3 * 3600);
        QVERIFY(narrow::passes(it, {"picture", "today", "medium"}, now));
        QVERIFY(!narrow::passes(it, {"", "", "small"}, now));
        QVERIFY(!narrow::passes(it, {"music", "", ""}, now));
        it.modified = now.addDays(-3);
        QVERIFY(!narrow::passes(it, {"", "today", ""}, now));
        QVERIFY(narrow::passes(it, {"", "week", ""}, now));
        it.modified = now.addDays(-200);
        QVERIFY(!narrow::passes(it, {"", "month", ""}, now));
        QVERIFY(narrow::passes(it, {"", "year", ""}, now));
        it.size = qint64(3) * 1024 * 1024 * 1024;
        QVERIFY(narrow::passes(it, {"", "", "huge"}, now));
        // A folder has no size to go by.
        it.dir = true;
        QVERIFY(!narrow::passes(it, {"", "", "huge"}, now));
    }

    void sortsByEndingAndByWhenMade()
    {
        QList<FileItem> items;
        const auto add = [&](const QString &name, int madeDaysAgo, bool dir = false) {
            FileItem it;
            it.name = name;
            it.path = "/x/" + name;
            it.dir = dir;
            if (madeDaysAgo >= 0)
                it.created = QDateTime(QDate(2026, 6, 1), QTime(12, 0)).addDays(-madeDaysAgo);
            items << it;
        };
        add("b.pdf", 3);
        add("a.JPG", 1);
        add("c.jpg", -1);
        add("notes", 2);
        add("Zed", 9, true);
        FolderModel::sortItems(items, "ending", true);
        QStringList got;
        for (const FileItem &it : items)
            got << it.name;
        QCOMPARE(got, QStringList({"Zed", "notes", "a.JPG", "c.jpg", "b.pdf"}));
        FolderModel::sortItems(items, "created", true);
        got.clear();
        for (const FileItem &it : items)
            got << it.name;
        // Newest made first; one whose making isn't known goes last.
        QCOMPARE(got, QStringList({"Zed", "a.JPG", "notes", "b.pdf", "c.jpg"}));
    }

    void foldersOpenInPlace()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("Work/Deep");
        QDir(d.path()).mkpath("Zoo");
        touch(d.filePath("Work/b.txt"));
        touch(d.filePath("Work/.hidden"));
        touch(d.filePath("Work/Deep/c.txt"));
        touch(d.filePath("a.txt"));
        FolderModel m;
        load(m, d.path());
        QCOMPARE(names(m), QStringList({"Work", "Zoo", "a.txt"}));
        m.setOpen(d.filePath("Work"), true);
        QTRY_COMPARE(names(m), QStringList({"Work", ">Deep", ">b.txt", "Zoo", "a.txt"}));
        QVERIFY(m.get(0).value("open").toBool());
        QVERIFY(!m.fresh());
        m.setOpen(d.filePath("Work/Deep"), true);
        QTRY_COMPARE(names(m), QStringList({"Work", ">Deep", ">>c.txt", ">b.txt", "Zoo", "a.txt"}));
        QCOMPARE(m.parentRow(2), 1);
        QCOMPARE(m.parentRow(3), 0);
        QCOMPARE(m.parentRow(4), -1);
        // What is made inside an open folder shows without a reload asked for.
        touch(d.filePath("Work/new.txt"));
        QTRY_COMPARE_WITH_TIMEOUT(names(m), QStringList({"Work", ">Deep", ">>c.txt", ">b.txt", ">new.txt", "Zoo", "a.txt"}), 5000);
        // A search shows finds, not the open folders; they are back after it.
        m.setSearch("a.t");
        QCOMPARE(names(m), QStringList({"a.txt"}));
        m.setSearch("");
        QCOMPARE(m.count(), 7);
        // Closing a folder closes the ones open inside it.
        m.setOpen(d.filePath("Work"), false);
        QCOMPARE(names(m), QStringList({"Work", "Zoo", "a.txt"}));
        QVERIFY(!m.isOpen(d.filePath("Work/Deep")));
    }

    void narrowingLooksBelowWithoutWords()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath("Trips/Rome");
        touch(d.filePath("Trips/Rome/forum.jpg"));
        touch(d.filePath("Trips/list.txt"));
        touch(d.filePath("top.png"));
        touch(d.filePath("big.bin"), 2 * 1024 * 1024);
        FolderModel m;
        load(m, d.path());
        m.setKind("picture");
        QVERIFY(m.narrowed());
        QTRY_COMPARE_WITH_TIMEOUT(names(m), QStringList({"top.png", "forum.jpg"}), 5000);
        m.setKind("");
        m.setSized("medium");
        QTRY_COMPARE_WITH_TIMEOUT(names(m), QStringList({"big.bin"}), 5000);
        m.setSized("");
        QTRY_COMPARE(m.count(), 3);
    }

    void starsAndTheStarredPlace()
    {
        QTemporaryDir d;
        touch(d.filePath("one.txt"));
        touch(d.filePath("two.txt"));
        Keeps keeps;
        QSignalSpy changed(&keeps, &Keeps::changed);
        QCOMPARE(keeps.star({d.filePath("one.txt"), d.filePath("two.txt")}, true), QString());
        QVERIFY(keeps.starred(d.filePath("one.txt")));
        QCOMPARE(keeps.stars(), 2);
        QVERIFY(changed.count() >= 1);
        // Another window's Keeps sees it too.
        Keeps other;
        QVERIFY(other.starred(d.filePath("two.txt")));
        FolderModel m;
        load(m, starred::kPlace);
        QCOMPARE(names(m), QStringList({"two.txt", "one.txt"}));
        // One that has gone isn't listed; its star comes off like any other.
        QFile::remove(d.filePath("two.txt"));
        QCOMPARE(starred::items().size(), 1);
        QCOMPARE(keeps.star({d.filePath("two.txt"), d.filePath("one.txt")}, false), QString());
        QCOMPARE(keeps.stars(), 0);
        QTRY_VERIFY(!other.starred(d.filePath("one.txt")));
    }

    void savedSearches()
    {
        Keeps keeps;
        QCOMPARE(keeps.saveSearch({{"folder", "/tmp"}}), QString());
        const QString home = QDir::homePath();
        QCOMPARE(keeps.saveSearch({{"folder", home}, {"text", "report"}, {"kind", "document"}, {"when", "week"}}),
                 QString("report in Home, documents, this week"));
        QCOMPARE(keeps.saveSearch({{"folder", "/srv/Photos"}, {"kind", "picture"}, {"size", "huge"}}),
                 QString("Everything in Photos, pictures, over 1 GB"));
        QCOMPARE(keeps.searches().size(), 2);
        QCOMPARE(keeps.searches().first().toMap().value("folder").toString(), QString("/srv/Photos"));
        // The same search again replaces the first one.
        keeps.saveSearch({{"folder", home}, {"text", "report"}, {"kind", "document"}, {"when", "week"}});
        QCOMPARE(keeps.searches().size(), 2);
        keeps.forgetSearch("Everything in Photos, pictures, over 1 GB");
        QCOMPARE(keeps.searches().size(), 1);
        QCOMPARE(searches::parse(searches::format({{"n", "/f", "t", "", "today", ""}})).first().when, QString("today"));
        QVERIFY(searches::parse("bad line\nname\tnot-a-path\t\t\t\t\n").isEmpty());
    }
};

QTEST_MAIN(TstFinding)
#include "tst_finding.moc"
