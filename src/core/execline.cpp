#include "execline.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

namespace uqportal::execline {

QStringList split(const QString &exec)
{
    QStringList out;
    QString cur;
    bool quoted = false, any = false;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec[i];
        if (quoted) {
            if (c == QLatin1Char('\\') && i + 1 < exec.size())
                cur += exec[++i];
            else if (c == QLatin1Char('"'))
                quoted = false;
            else
                cur += c;
        } else if (c == QLatin1Char('"')) {
            quoted = any = true;
        } else if (c.isSpace()) {
            if (any)
                out << cur;
            cur.clear();
            any = false;
        } else {
            cur += c;
            any = true;
        }
    }
    if (quoted)
        return {};
    if (any)
        out << cur;
    return out;
}

namespace {

QString url(const QString &path) { return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()); }

/// One command for `files` (all of them when `many`, else the first; none when empty).
QStringList build(const QStringList &args, const QStringList &files, const Context &ctx)
{
    QStringList out;
    for (const QString &a : args) {
        // A list code stands alone and becomes one argument per file.
        if (a == QLatin1String("%F")) {
            out << files;
            continue;
        }
        if (a == QLatin1String("%U")) {
            for (const QString &f : files)
                out << url(f);
            continue;
        }
        if (a == QLatin1String("%i")) {
            if (!ctx.icon.isEmpty())
                out << QStringLiteral("--icon") << ctx.icon;
            continue;
        }
        QString s;
        bool dropped = false;
        for (qsizetype i = 0; i < a.size(); ++i) {
            if (a[i] != QLatin1Char('%') || i + 1 >= a.size()) {
                s += a[i];
                continue;
            }
            const char code = a[++i].toLatin1();
            switch (code) {
            case '%': s += QLatin1Char('%'); break;
            case 'f': case 'F': s += files.value(0); dropped = dropped || files.isEmpty(); break;
            case 'u': case 'U': s += files.isEmpty() ? QString() : url(files.first()); dropped = dropped || files.isEmpty(); break;
            case 'c': s += ctx.name; break;
            case 'k': s += ctx.desktopFile; break;
            default: break; // %d %D %n %N %v %m are gone from the spec: dropped
            }
        }
        // "%f" with nothing to open is no argument at all, not an empty one.
        if (!(dropped && s.isEmpty()))
            out << s;
    }
    return out;
}

} // namespace

QList<QStringList> commands(const QString &exec, const QStringList &paths, const Context &ctx)
{
    const QStringList args = split(exec);
    if (args.isEmpty() || args.first().startsWith(QLatin1Char('%')))
        return {};
    bool list = false, single = false;
    for (const QString &a : args) {
        list = list || a.contains(QLatin1String("%F")) || a.contains(QLatin1String("%U"));
        single = single || a.contains(QLatin1String("%f")) || a.contains(QLatin1String("%u"));
    }
    QList<QStringList> out;
    if (single && !list && paths.size() > 1) {
        for (const QString &p : paths)
            out << build(args, {p}, ctx);
    } else {
        out << build(args, list || single ? paths : QStringList(), ctx);
    }
    return out;
}

QStringList terminalPrefix(const QString &path, const QString &terminalEnv)
{
    const auto find = [&](const QString &name) {
        if (name.contains(QLatin1Char('/')))
            return QFileInfo(name).isExecutable() ? name : QString();
        for (const QString &d : path.split(QLatin1Char(':'), Qt::SkipEmptyParts))
            if (QFileInfo(d + QLatin1Char('/') + name).isExecutable())
                return d + QLatin1Char('/') + name;
        return QString();
    };
    QStringList names;
    if (!terminalEnv.isEmpty())
        names << terminalEnv;
    names << QStringLiteral("kyko") << QStringLiteral("kitty") << QStringLiteral("foot") << QStringLiteral("konsole")
          << QStringLiteral("alacritty") << QStringLiteral("xterm");
    for (const QString &n : names) {
        const QString bin = find(n);
        if (!bin.isEmpty())
            return {bin, QStringLiteral("-e")};
    }
    return {};
}

bool start(const QList<QStringList> &commands, bool terminal, const QString &workDir)
{
    if (commands.isEmpty())
        return false;
    QStringList prefix;
    if (terminal) {
        prefix = terminalPrefix(qEnvironmentVariable("PATH"), qEnvironmentVariable("TERMINAL"));
        if (prefix.isEmpty())
            return false;
    }
    bool ok = true;
    for (const QStringList &c : commands) {
        QStringList argv = prefix + c;
        if (argv.isEmpty()) {
            ok = false;
            continue;
        }
        const QString program = argv.takeFirst();
        ok = QProcess::startDetached(program, argv, QDir(workDir).exists() ? workDir : QDir::homePath()) && ok;
    }
    return ok;
}

} // namespace uqportal::execline
