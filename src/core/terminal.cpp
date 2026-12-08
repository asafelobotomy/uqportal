#include "terminal.h"

#include "apps.h"
#include "desktopfile.h"
#include "execline.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

namespace uqportal::terminal {

namespace {

struct Known {
    const char *name;
    const char *execArg;
    const char *dirArg;
};

constexpr Known kKnown[] = {
    {"kyko", "-e", "--working-directory="},  {"kitty", "--", "--working-directory="},
    {"foot", "-e", "--working-directory="},  {"konsole", "-e", "--workdir"},
    {"alacritty", "-e", "--working-directory"}, {"xterm", "-e", ""},
};

QString which(const QString &name, const QString &path)
{
    if (name.isEmpty())
        return QString();
    if (name.contains(QLatin1Char('/')))
        return QFileInfo(name).isExecutable() ? name : QString();
    for (const QString &d : path.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
        const QFileInfo fi(d + QLatin1Char('/') + name);
        if (fi.isFile() && fi.isExecutable())
            return fi.filePath();
    }
    return QString();
}

Terminal known(const QString &program)
{
    Terminal t;
    t.argv = {program};
    const QString base = QFileInfo(program).fileName();
    for (const Known &k : kKnown) {
        if (base == QLatin1String(k.name)) {
            t.execArg = QLatin1String(k.execArg);
            t.dirArg = QLatin1String(k.dirArg);
        }
    }
    return t;
}

/// A list line's entry ("org.kyko.Kyko.desktop", or "<id>:<action>" for one of its actions).
std::optional<Terminal> fromEntry(const QString &line, const Env &e)
{
    const QString id = line.section(QLatin1Char(':'), 0, 0);
    const QString action = line.section(QLatin1Char(':'), 1);
    QFile f(apps::fileFor(id, e.appDirs));
    if (f.fileName().isEmpty() || f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
        return std::nullopt;
    const auto groups = desktopfile::groups(QString::fromUtf8(f.readAll()));
    const desktopfile::Keys main = groups.value(QStringLiteral("Desktop Entry"));
    if (main.value(QStringLiteral("Type")) != QLatin1String("Application")
        || main.value(QStringLiteral("Hidden")) == QLatin1String("true"))
        return std::nullopt;
    const QString tryExec = main.value(QStringLiteral("TryExec"));
    if (!tryExec.isEmpty() && which(tryExec, e.path).isEmpty())
        return std::nullopt;
    const desktopfile::Keys &run = action.isEmpty() ? main : groups.value(QStringLiteral("Desktop Action ") + action);
    QStringList argv;
    for (const QString &a : execline::split(run.value(QStringLiteral("Exec"))))
        if (!(a.size() == 2 && a.startsWith(QLatin1Char('%'))))
            argv << a;
    if (argv.isEmpty() || (argv[0] = which(argv[0], e.path)).isEmpty())
        return std::nullopt;
    const QString execKey = QStringLiteral("X-TerminalArgExec");
    return Terminal{argv, main.contains(execKey) ? main.value(execKey) : QStringLiteral("-e"),
                    main.value(QStringLiteral("X-TerminalArgDir"))};
}

QStringList envDirs(const char *homeVar, const QString &homeDefault, const char *dirsVar, const QString &dirsDefault)
{
    QString home = qEnvironmentVariable(homeVar);
    if (!QDir::isAbsolutePath(home))
        home = QDir::homePath() + homeDefault;
    QString rest = qEnvironmentVariable(dirsVar);
    if (rest.isEmpty())
        rest = dirsDefault;
    QStringList out{home};
    for (const QString &d : rest.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        if (QDir::isAbsolutePath(d))
            out << d;
    return out;
}

} // namespace

QStringList listFiles(const QStringList &dirs, const QStringList &desktops)
{
    QStringList out;
    for (const QString &d : dirs) {
        for (const QString &desktop : desktops)
            if (!desktop.isEmpty())
                out << d + QLatin1Char('/') + desktop + QStringLiteral("-xdg-terminals.list");
        out << d + QStringLiteral("/xdg-terminals.list");
    }
    out.removeDuplicates();
    return out;
}

Env env()
{
    QStringList dirs = envDirs("XDG_CONFIG_HOME", QStringLiteral("/.config"), "XDG_CONFIG_DIRS", QStringLiteral("/etc/xdg"));
    for (const QString &d : envDirs("XDG_DATA_HOME", QStringLiteral("/.local/share"), "XDG_DATA_DIRS",
                                    QStringLiteral("/usr/local/share:/usr/share")))
        dirs << d + QStringLiteral("/xdg-terminal-exec");
    return {qEnvironmentVariable("PATH"), qEnvironmentVariable("TERMINAL"),
            listFiles(dirs, qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(QLatin1Char(':'))),
            apps::dirs()};
}

std::optional<Terminal> find(const Env &e)
{
    if (const QString bin = which(e.terminal, e.path); !bin.isEmpty())
        return known(bin);
    QSet<QString> excluded;
    for (const QString &file : e.listFiles) {
        QFile f(file);
        if (f.size() > 64 * 1024 || !f.open(QIODevice::ReadOnly))
            continue;
        for (QString line : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'))) {
            line = line.trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                continue;
            if (line.startsWith(QLatin1Char('-'))) {
                excluded.insert(line.mid(1));
                continue;
            }
            if (line.startsWith(QLatin1Char('+')))
                line = line.mid(1);
            if (excluded.contains(line))
                continue;
            if (auto t = fromEntry(line, e))
                return t;
            excluded.insert(line);
        }
    }
    for (const Known &k : kKnown)
        if (const QString bin = which(QLatin1String(k.name), e.path); !bin.isEmpty())
            return known(bin);
    return std::nullopt;
}

QStringList running(const Terminal &t, const QStringList &command)
{
    QStringList out = t.argv;
    if (!t.execArg.isEmpty())
        out << t.execArg;
    return out + command;
}

QStringList openingIn(const Terminal &t, const QString &dir)
{
    QStringList out = t.argv;
    if (t.dirArg.endsWith(QLatin1Char('=')))
        out << t.dirArg + dir;
    else if (!t.dirArg.isEmpty())
        out << t.dirArg << dir;
    return out;
}

} // namespace uqportal::terminal
