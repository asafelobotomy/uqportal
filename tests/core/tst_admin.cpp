// What uqportal-admin does, as the person who runs the test (it needs no rights for a folder
// of their own), and the Admin object starting it. The password question is polkit's and is
// tried for real by tests/gui/admin.sh.
#include "admin.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

namespace {
void write(const QString &path, const QByteArray &text)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}
} // namespace

class TstAdmin : public QObject {
    Q_OBJECT
private slots:
    void changes()
    {
        QTemporaryDir tmp;
        const QString d = QDir(tmp.path()).canonicalPath();
        write(d + QStringLiteral("/a.txt"), "a");
        QCOMPARE(admin::perform(QStringLiteral("folder"), {d, QStringLiteral("etc")}), QString());
        QCOMPARE(admin::perform(QStringLiteral("copy"), {d + QStringLiteral("/etc"), d + QStringLiteral("/a.txt")}), QString());
        QVERIFY(QFile::exists(d + QStringLiteral("/etc/a.txt")) && QFile::exists(d + QStringLiteral("/a.txt")));
        // A name that is taken keeps both: nothing is replaced without a question.
        QCOMPARE(admin::perform(QStringLiteral("move"), {d + QStringLiteral("/etc"), d + QStringLiteral("/a.txt")}), QString());
        QVERIFY(QFile::exists(d + QStringLiteral("/etc/a (copy).txt")) && !QFile::exists(d + QStringLiteral("/a.txt")));
        QCOMPARE(admin::perform(QStringLiteral("rename"), {d + QStringLiteral("/etc/a.txt"), QStringLiteral("b.txt")}), QString());
        QCOMPARE(admin::perform(QStringLiteral("file"), {d + QStringLiteral("/etc"), QStringLiteral("new.conf")}), QString());
        QCOMPARE(QDir(d + QStringLiteral("/etc")).entryList(QDir::Files, QDir::Name),
                 QStringList({QStringLiteral("a (copy).txt"), QStringLiteral("b.txt"), QStringLiteral("new.conf")}));
        QCOMPARE(admin::perform(QStringLiteral("delete"), {d + QStringLiteral("/etc/b.txt"), d + QStringLiteral("/etc")}), QString());
        QVERIFY(!QFile::exists(d + QStringLiteral("/etc")));
    }
    void refusals()
    {
        QTemporaryDir tmp;
        const QString d = QDir(tmp.path()).canonicalPath();
        write(d + QStringLiteral("/a.txt"), "a");
        QVERIFY(!admin::perform(QStringLiteral("shred"), {d}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("copy"), {d}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("delete"), {}).isEmpty());
        // Paths are whole, names are names, and the top of the system stays.
        QVERIFY(!admin::perform(QStringLiteral("delete"), {QStringLiteral("a.txt")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("delete"), {d + QStringLiteral("/sub/../a.txt")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("delete"), {QStringLiteral("/")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("delete"), {QStringLiteral("/etc")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("rename"), {QStringLiteral("/etc"), QStringLiteral("x")}).isEmpty());
        // The folders the system is built from stay too. Asked of staysPut, not perform: CI runs
        // as root, where a slip would really delete them.
        QVERIFY(!admin::staysPut(QStringLiteral("/usr/lib")).isEmpty());
        QVERIFY(!admin::staysPut(QStringLiteral("/usr/share")).isEmpty());
        QVERIFY(!admin::staysPut(QStringLiteral("/usr/bin")).isEmpty());
        QVERIFY(!admin::staysPut(QStringLiteral("/etc")).isEmpty());
        QVERIFY(!admin::staysPut(QStringLiteral("/")).isEmpty());
        QVERIFY(admin::staysPut(d).isEmpty());
        QVERIFY(admin::staysPut(d + QStringLiteral("/a.txt")).isEmpty());
        QVERIFY(admin::staysPut(QStringLiteral("/etc/os-release")).isEmpty()); // a file, not a folder
        QVERIFY(!admin::perform(QStringLiteral("rename"), {d + QStringLiteral("/a.txt"), QStringLiteral("../b")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("folder"), {d, QStringLiteral("x/y")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("delete"), {d + QStringLiteral("/gone")}).isEmpty());
        QVERIFY(QFile::exists(d + QStringLiteral("/a.txt")));
    }
    // A link is deleted itself: what it points at stays.
    void deleteLeavesALinksTarget()
    {
        QTemporaryDir tmp;
        const QString d = QDir(tmp.path()).canonicalPath();
        QVERIFY(QDir(d).mkpath(QStringLiteral("real")));
        write(d + QStringLiteral("/real/keep.txt"), "k");
        QVERIFY(QFile::link(d + QStringLiteral("/real"), d + QStringLiteral("/link")));
        QCOMPARE(admin::perform(QStringLiteral("delete"), {d + QStringLiteral("/link")}), QString());
        QVERIFY(QFile::exists(d + QStringLiteral("/real/keep.txt")));
    }
    // Only a `.snapshots` folder, and only for looking.
    void opensSnapshots()
    {
        QTemporaryDir tmp;
        const QString d = QDir(tmp.path()).canonicalPath();
        const QString store = d + QStringLiteral("/.snapshots");
        QVERIFY(QDir(d).mkpath(QStringLiteral(".snapshots/1")) && QDir(d).mkpath(QStringLiteral("other")));
        QVERIFY(!admin::perform(QStringLiteral("snapshots"), {d + QStringLiteral("/other")}).isEmpty());
        QVERIFY(!admin::perform(QStringLiteral("snapshots"), {store, store}).isEmpty());
        QVERIFY(QDir(d).mkpath(QStringLiteral("x")) && QFile::link(store, d + QStringLiteral("/x/.snapshots")));
        QVERIFY(!admin::perform(QStringLiteral("snapshots"), {d + QStringLiteral("/x/.snapshots")}).isEmpty());
        if (!QFileInfo(QStringLiteral("/usr/bin/setfacl")).isExecutable())
            QSKIP("no setfacl here");
        qputenv("PKEXEC_UID", "4321");
        QCOMPARE(admin::perform(QStringLiteral("snapshots"), {store}), QString());
        qunsetenv("PKEXEC_UID");
        QProcess get;
        get.start(QStringLiteral("getfacl"), {QStringLiteral("-pn"), store});
        QVERIFY(get.waitForFinished());
        QVERIFY(get.readAllStandardOutput().contains("user:4321:r-x"));
    }
    void runsTheHelper()
    {
        qputenv("UQPORTAL_ADMIN_VIA", "");
        QTemporaryDir tmp;
        const QString d = QDir(tmp.path()).canonicalPath();
        Admin a;
        QVERIFY(a.available());
        QSignalSpy done(&a, &Admin::finished);
        a.run(QStringLiteral("folder"), {d, QStringLiteral("made")}, d);
        QVERIFY(a.working());
        QVERIFY(done.wait(10000));
        QCOMPARE(done.at(0).at(0).toString(), QString());
        QCOMPARE(done.at(0).at(1).toString(), d);
        QVERIFY(QDir(d + QStringLiteral("/made")).exists() && !a.working());
        // Why not comes back as the sentence the helper said.
        a.run(QStringLiteral("folder"), {d, QStringLiteral("made")}, d);
        QVERIFY(done.wait(10000));
        QVERIFY(done.at(1).at(0).toString().contains(QStringLiteral("made")));
    }
    void withoutPkexecItIsNotOffered()
    {
        qputenv("UQPORTAL_ADMIN_VIA", "no-such-program-here");
        QVERIFY(!Admin().available());
    }
};

QTEST_GUILESS_MAIN(TstAdmin)
#include "tst_admin.moc"
