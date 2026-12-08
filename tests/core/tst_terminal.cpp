#include "opener.h"
#include "terminal.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal::terminal;

class TstTerminal : public QObject {
    Q_OBJECT

    QTemporaryDir tmp;
    QString bin, apps, list;

    void write(const QString &file, const QString &text, bool exec = false)
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(text.toUtf8());
        if (exec)
            f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    Env env(const QString &terminal = QString()) const { return {bin, terminal, {list}, {apps}}; }

private slots:
    void init()
    {
        bin = tmp.path() + "/bin";
        apps = tmp.path() + "/applications";
        list = tmp.path() + "/xdg-terminals.list";
        QDir(bin).removeRecursively();
        QDir(apps).removeRecursively();
        QFile::remove(list);
        QDir().mkpath(bin);
        QDir().mkpath(apps);
        for (const char *n : {"kyko", "kitty", "xterm", "myterm"})
            write(bin + "/" + n, "#!/bin/sh\n", true);
        write(apps + "/org.kyko.Kyko.desktop",
              "[Desktop Entry]\nType=Application\nName=kyko\nExec=kyko\nX-TerminalArgExec=-e\n"
              "X-TerminalArgDir=--working-directory=\nActions=dd\n[Desktop Action dd]\nName=Drop\nExec=kyko dropdown %U\n");
        write(apps + "/my.desktop", "[Desktop Entry]\nType=Application\nName=My\nExec=myterm --one %F\n"
                                    "X-TerminalArgExec=\nX-TerminalArgDir=--dir\n");
        write(apps + "/plain.desktop", "[Desktop Entry]\nType=Application\nName=Plain\nExec=xterm\n");
        write(apps + "/gone.desktop", "[Desktop Entry]\nType=Application\nName=Gone\nTryExec=not-here\nExec=xterm\n");
        write(apps + "/hidden.desktop", "[Desktop Entry]\nType=Application\nName=H\nHidden=true\nExec=xterm\n");
    }
    void listFilesPutTheDesktopsOwnFirst()
    {
        QCOMPARE(listFiles({"/c", "/d/xdg-terminal-exec"}, {"uq", "hyprland"}),
                 QStringList({"/c/uq-xdg-terminals.list", "/c/hyprland-xdg-terminals.list", "/c/xdg-terminals.list",
                              "/d/xdg-terminal-exec/uq-xdg-terminals.list",
                              "/d/xdg-terminal-exec/hyprland-xdg-terminals.list",
                              "/d/xdg-terminal-exec/xdg-terminals.list"}));
        QCOMPARE(listFiles({"/c"}, {""}), QStringList({"/c/xdg-terminals.list"}));
    }
    void terminalVariableComesFirst()
    {
        write(list, "org.kyko.Kyko.desktop\n");
        auto t = find(env("kitty"));
        QVERIFY(t);
        QCOMPARE(t->argv, QStringList({bin + "/kitty"}));
        QCOMPARE(t->execArg, QString("--"));
        t = find(env(bin + "/myterm"));
        QVERIFY(t);
        QCOMPARE(t->argv, QStringList({bin + "/myterm"}));
        QCOMPARE(t->execArg, QString("-e"));
        QCOMPARE(t->dirArg, QString());
        QCOMPARE(find(env("not-installed"))->argv, QStringList({bin + "/kyko"})); // falls through to the list
    }
    void theListNamesDesktopEntries()
    {
        write(list, "# chosen in uQ Settings\n\nmissing.desktop\ngone.desktop\nhidden.desktop\n"
                    "  org.kyko.Kyko.desktop  \nkitty.desktop\n");
        auto t = find(env());
        QVERIFY(t);
        QCOMPARE(t->argv, QStringList({bin + "/kyko"}));
        QCOMPARE(t->execArg, QString("-e"));
        QCOMPARE(t->dirArg, QString("--working-directory="));
    }
    void theListsOwnFlagsAndActions()
    {
        write(list, "my.desktop\n");
        auto t = find(env());
        QCOMPARE(t->argv, QStringList({bin + "/myterm", "--one"}));
        QCOMPARE(t->execArg, QString());
        QCOMPARE(running(*t, {"top"}), QStringList({bin + "/myterm", "--one", "top"}));
        QCOMPARE(openingIn(*t, "/a b"), QStringList({bin + "/myterm", "--one", "--dir", "/a b"}));
        write(list, "org.kyko.Kyko.desktop:dd\n");
        QCOMPARE(find(env())->argv, QStringList({bin + "/kyko", "dropdown"}));
        write(list, "plain.desktop\n");
        t = find(env());
        QCOMPARE(t->execArg, QString("-e")); // the spec's default
        QCOMPARE(openingIn(*t, "/a"), QStringList({bin + "/xterm"}));
    }
    void excludedEntriesAreSkipped()
    {
        write(list, "-org.kyko.Kyko.desktop\n+org.kyko.Kyko.desktop\n+plain.desktop\n");
        QCOMPARE(find(env())->argv, QStringList({bin + "/xterm"}));
    }
    void opensATerminalInAFolder()
    {
        const QString out = tmp.path() + "/argv", here = tmp.path() + "/a folder";
        QDir().mkpath(here);
        write(bin + "/kyko", QString("#!/bin/sh\n{ pwd; printf '%s\\n' \"$@\"; } > '%1.part' && mv '%1.part' '%1'\n").arg(out), true);
        qputenv("TERMINAL", (bin + "/kyko").toUtf8());
        QVERIFY(uqportal::Opener().openTerminal(here));
        QTRY_VERIFY(QFile::exists(out));
        QFile f(out);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(f.readAll()), here + "\n--working-directory=" + here + "\n");
        qputenv("TERMINAL", "");
        qputenv("PATH", "/nonexistent");
        QVERIFY(!uqportal::Opener().openTerminal(here));
    }
    void builtInListLast()
    {
        auto t = find(env());
        QCOMPARE(t->argv, QStringList({bin + "/kyko"}));
        QCOMPARE(running(*t, {"crumbs", "uninstall"}), QStringList({bin + "/kyko", "-e", "crumbs", "uninstall"}));
        QCOMPARE(openingIn(*t, "/a b"), QStringList({bin + "/kyko", "--working-directory=/a b"}));
        QFile::remove(bin + "/kyko");
        QCOMPARE(find(env())->argv, QStringList({bin + "/kitty"}));
        QVERIFY(!find({"/nonexistent", "", {list}, {apps}}));
    }
};

QTEST_GUILESS_MAIN(TstTerminal)
#include "tst_terminal.moc"
