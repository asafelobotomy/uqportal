#include "execline.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal::execline;
using Cmds = QList<QStringList>;

class TstExecline : public QObject {
    Q_OBJECT
private slots:
    void splitsWithQuotes()
    {
        QCOMPARE(split("gimp  %U"), QStringList({"gimp", "%U"}));
        QCOMPARE(split("\"/opt/My App/run\" --open \"a \\\"b\\\"\" %f"),
                 QStringList({"/opt/My App/run", "--open", "a \"b\"", "%f"}));
        QCOMPARE(split("sh -c \"\""), QStringList({"sh", "-c", ""}));
        QVERIFY(split("broken \"quote").isEmpty());
        QVERIFY(split("   ").isEmpty());
    }
    void splitsLikeKde()
    {
        // uQ's "Set as wallpaper" service menu.
        QCOMPARE(split("sh -c 'msg=$(uqctl wallpaper set -- \"$1\" 2>&1) || notify-send \"$msg\"' uq-set-wallpaper %f"),
                 QStringList({"sh", "-c", "msg=$(uqctl wallpaper set -- \"$1\" 2>&1) || notify-send \"$msg\"",
                              "uq-set-wallpaper", "%f"}));
        QCOMPARE(split("echo 'a\\b' \"c\\d\" \"\\$x\" e\\ f"), QStringList({"echo", "a\\b", "c\\d", "$x", "e f"}));
        QCOMPARE(split("a'b c'\"d\"e"), QStringList({"ab cde"}));
        QCOMPARE(split("x ''"), QStringList({"x", ""}));
        QVERIFY(split("sh -c 'open").isEmpty());
    }
    void singleQuotedCodesStillTakeTheFile()
    {
        QCOMPARE(commands("sh -c 'echo \"$1\"' x %f", {"/a b'c"}), Cmds({{"sh", "-c", "echo \"$1\"", "x", "/a b'c"}}));
    }
    void listCodesTakeEveryFile()
    {
        QCOMPARE(commands("gimp %F", {"/a b.png", "/c.png"}), Cmds({{"gimp", "/a b.png", "/c.png"}}));
        QCOMPARE(commands("firefox %U", {"/a b.html"}), Cmds({{"firefox", "file:///a%20b.html"}}));
    }
    void singleCodesRunOncePerFile()
    {
        QCOMPARE(commands("kate %f", {"/a", "/b"}), Cmds({{"kate", "/a"}, {"kate", "/b"}}));
        QCOMPARE(commands("mpv --force-window %u", {"/v.mkv"}), Cmds({{"mpv", "--force-window", "file:///v.mkv"}}));
    }
    void filesAreNeverSplitOrReadAsCode()
    {
        // A name with spaces, quotes, a percent sign or a leading dash stays one argument.
        const QString odd = "/tmp/50% off \"sale\" $(rm -rf ~).txt";
        QCOMPARE(commands("view %f", {odd}), Cmds({{"view", odd}}));
        QCOMPARE(commands("sh -c \"echo %f\"", {odd}), Cmds({{"sh", "-c", "echo " + odd}}));
    }
    void noFileCodeMeansNoFiles()
    {
        QCOMPARE(commands("settings --page display", {"/a"}), Cmds({{"settings", "--page", "display"}}));
    }
    void otherCodes()
    {
        const Context ctx{"My App", "my-icon", "/usr/share/applications/my.desktop"};
        QCOMPARE(commands("app %i --caption %c --from %k 100%% %f", {"/a"}, ctx),
                 Cmds({{"app", "--icon", "my-icon", "--caption", "My App", "--from",
                        "/usr/share/applications/my.desktop", "100%", "/a"}}));
        QCOMPARE(commands("app %i %f", {}, Context{}), Cmds({{"app"}}));
        // Codes the specification dropped are removed; an argument that was only a code stays, empty.
        QCOMPARE(commands("app --%d-x %f", {"/a"}), Cmds({{"app", "---x", "/a"}}));
    }
    void brokenLinesGiveNothing()
    {
        QVERIFY(commands("", {"/a"}).isEmpty());
        QVERIFY(commands("%f", {"/a"}).isEmpty());
        QVERIFY(commands("\"unterminated %f", {"/a"}).isEmpty());
    }
    void startsDetached()
    {
        QTemporaryDir dir;
        const QString out = dir.path() + "/out";
        QVERIFY(start({{"/bin/sh", "-c", "printf '%s' \"$1\" > \"$2\"", "sh", "a b", out}}, false, dir.path()));
        QTRY_VERIFY(QFile::exists(out));
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QTRY_COMPARE(f.size(), qint64(3));
        QVERIFY(!start({}, false, dir.path()));
        QVERIFY(!start({{"/nonexistent/program"}}, false, dir.path()));
    }
};

QTEST_GUILESS_MAIN(TstExecline)
#include "tst_execline.moc"
