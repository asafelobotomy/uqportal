#include "execline.h"

#include "terminal.h"

#include <QDir>
#include <QProcess>
#include <QUrl>

namespace uqportal::execline {

QStringList split(const QString &exec)
{
    QStringList out;
    QString cur;
    QChar quote; // '"', '\'' or none
    bool any = false;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec[i];
        if (quote == QLatin1Char('\'')) {
            if (c == QLatin1Char('\''))
                quote = QChar();
            else
                cur += c;
        } else if (quote == QLatin1Char('"')) {
            if (c == QLatin1Char('\\') && i + 1 < exec.size()
                && QStringView(u"\"`$\\").contains(exec[i + 1]))
                cur += exec[++i];
            else if (c == QLatin1Char('"'))
                quote = QChar();
            else
                cur += c;
        } else if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            quote = c;
            any = true;
        } else if (c == QLatin1Char('\\') && i + 1 < exec.size()) {
            cur += exec[++i];
            any = true;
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
    if (!quote.isNull())
        return {};
    if (any)
        out << cur;
    return out;
}

namespace {

QString url(const QString &path) { return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()); }

bool isShell(const QString &program)
{
    static const QStringList shells{QStringLiteral("sh"), QStringLiteral("bash"), QStringLiteral("dash"),
                                    QStringLiteral("zsh"), QStringLiteral("ksh"), QStringLiteral("mksh"),
                                    QStringLiteral("fish")};
    return shells.contains(program.section(QLatin1Char('/'), -1));
}

bool runsScriptAt(const QStringList &args, qsizetype n)
{
    return n > 0 && args.at(n - 1) == QLatin1String("-c") && isShell(args.first());
}

/// Where a spot in a shell script is: outside quotes, or inside single or double ones.
enum class Quote { None, Single, Double };

/// `value` written into a shell script at a spot quoted as `q`, so the shell reads it back as
/// the same one word: a file called `$(rm -rf ~).png` stays a name and never runs.
QString shellWord(const QString &value, Quote q)
{
    QString out;
    switch (q) {
    case Quote::Single:
        return QString(value).replace(QLatin1Char('\''), QLatin1String("'\\''"));
    case Quote::Double:
        for (const QChar c : value) {
            if (c == QLatin1Char('\\') || c == QLatin1Char('"') || c == QLatin1Char('$') || c == QLatin1Char('`'))
                out += QLatin1Char('\\');
            out += c;
        }
        return out;
    case Quote::None:
        break;
    }
    return QLatin1Char('\'') + QString(value).replace(QLatin1Char('\''), QLatin1String("'\\''")) + QLatin1Char('\'');
}

/// `arg` with each %x in `codes` replaced by its values (joined with spaces); an unknown code is
/// dropped and %% is a %. In a shell script (`script`) each value is quoted for the spot it is
/// in. `*empty` says a code stood for nothing.
QString fill(const QString &arg, const QHash<QChar, QStringList> &codes, bool script, bool *empty)
{
    Quote q = Quote::None;
    QString s;
    for (qsizetype i = 0; i < arg.size(); ++i) {
        const QChar c = arg[i];
        if (c != QLatin1Char('%') || i + 1 >= arg.size()) {
            if (script && c == QLatin1Char('\\') && q != Quote::Single && i + 1 < arg.size()) {
                s += c;
                s += arg[++i];
                continue;
            }
            if (script && c == QLatin1Char('\'') && q != Quote::Double)
                q = q == Quote::Single ? Quote::None : Quote::Single;
            else if (script && c == QLatin1Char('"') && q != Quote::Single)
                q = q == Quote::Double ? Quote::None : Quote::Double;
            s += c;
            continue;
        }
        const QChar code = arg[++i];
        if (code == QLatin1Char('%')) {
            s += code;
            continue;
        }
        // %d %D %n %N %v %m are gone from the spec: dropped, like any code not given.
        const QStringList values = codes.value(code);
        if (values.isEmpty() && empty)
            *empty = *empty || codes.contains(code);
        QStringList words;
        for (const QString &v : values)
            words << (script ? shellWord(v, q) : v);
        s += words.join(QLatin1Char(' '));
    }
    return s;
}

/// One command for `files` (all of them when `many`, else the first; none when empty).
QStringList build(const QStringList &args, const QStringList &files, const Context &ctx)
{
    QStringList out;
    QStringList urls;
    for (const QString &f : files)
        urls << url(f);
    for (qsizetype n = 0; n < args.size(); ++n) {
        const QString &a = args.at(n);
        // A list code stands alone and becomes one argument per file.
        if (a == QLatin1String("%F")) {
            out << files;
            continue;
        }
        if (a == QLatin1String("%U")) {
            out << urls;
            continue;
        }
        if (a == QLatin1String("%i")) {
            if (!ctx.icon.isEmpty())
                out << QStringLiteral("--icon") << ctx.icon;
            continue;
        }
        // The script of `sh -c "…"`: whatever a code stands for is quoted for the shell there,
        // as KDE does, or a file name would be read as shell code. Elsewhere a list code inside
        // a longer argument takes the first file.
        const bool script = runsScriptAt(args, n);
        const QHash<QChar, QStringList> codes{{QLatin1Char('f'), files.mid(0, 1)},
                                              {QLatin1Char('F'), script ? files : files.mid(0, 1)},
                                              {QLatin1Char('u'), urls.mid(0, 1)},
                                              {QLatin1Char('U'), script ? urls : urls.mid(0, 1)},
                                              {QLatin1Char('c'), {ctx.name}},
                                              {QLatin1Char('k'), {ctx.desktopFile}}};
        bool dropped = false;
        const QString s = fill(a, codes, script, &dropped);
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

QStringList fillCodes(const QStringList &args, const QHash<QChar, QString> &codes)
{
    QHash<QChar, QStringList> lists;
    for (auto it = codes.cbegin(); it != codes.cend(); ++it)
        lists.insert(it.key(), {it.value()});
    QStringList out;
    for (qsizetype n = 0; n < args.size(); ++n)
        out << fill(args.at(n), lists, runsScriptAt(args, n), nullptr);
    return out;
}

namespace {

QStringList &ownOnly()
{
    static QStringList names;
    return names;
}

} // namespace

void keepToSelf(const QString &name)
{
    if (!ownOnly().contains(name))
        ownOnly() << name;
}

QProcessEnvironment environment(const QHash<QString, QString> &extra)
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString &name : ownOnly())
        env.remove(name);
    for (auto it = extra.cbegin(); it != extra.cend(); ++it)
        env.insert(it.key(), it.value());
    return env;
}

bool detach(const QStringList &argv, const QString &workDir, const QHash<QString, QString> &extra)
{
    if (argv.isEmpty())
        return false;
    QProcess p;
    p.setProgram(argv.first());
    p.setArguments(argv.mid(1));
    p.setWorkingDirectory(QDir(workDir).exists() ? workDir : QDir::homePath());
    p.setProcessEnvironment(environment(extra));
    return p.startDetached();
}

bool start(const QList<QStringList> &commands, bool inTerminal, const QString &workDir,
           const QHash<QString, QString> &extra)
{
    if (commands.isEmpty())
        return false;
    std::optional<terminal::Terminal> term;
    if (inTerminal && !(term = terminal::find()))
        return false;
    bool ok = true;
    for (const QStringList &c : commands) {
        const QStringList argv = term && !c.isEmpty() ? terminal::running(*term, c) : c;
        ok = detach(argv, workDir, extra) && ok;
    }
    return ok;
}

} // namespace uqportal::execline
