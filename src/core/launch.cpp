#include "launch.h"

#include "cli.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace uqportal::launch {

QString toPath(const QString &arg, const QString &cwd, const QString &home)
{
    QString p = arg;
    if (p.startsWith(QLatin1String("file:"))) {
        p = QUrl(p).toLocalFile();
    } else if (p == QLatin1String("~")) {
        p = home;
    } else if (p.startsWith(QLatin1String("~/"))) {
        p = home + p.mid(1);
    }
    if (p.isEmpty())
        return QString();
    if (!p.startsWith(QLatin1Char('/')))
        p = cwd + QLatin1Char('/') + p;
    return QDir::cleanPath(p);
}

bool looksLikePath(const QString &arg)
{
    return arg.startsWith(QLatin1String("file:")) || arg.startsWith(QLatin1Char('/'))
        || arg.startsWith(QLatin1Char('~')) || arg.startsWith(QLatin1Char('.')) || arg.contains(QLatin1Char('/'));
}

Launch parse(const QStringList &args, const QString &cwd, const QString &home)
{
    Launch l;
    if (args.isEmpty())
        return l;
    const QString first = args.first();
    if (first == QLatin1String("service")) {
        l.kind = Kind::Service;
        return l;
    }
    if (isCliCommand(args)) {
        l.kind = Kind::Cli;
        return l;
    }
    QStringList rest = args;
    const bool open = first == QLatin1String("open");
    if (open)
        rest.removeFirst();
    for (const QString &a : rest) {
        if (a == QLatin1String("--select"))
            l.select = true;
        if (a.startsWith(QLatin1String("--")))
            continue; // a launcher's own flags
        const QString p = toPath(a, cwd, home);
        if (!open && !looksLikePath(a) && !QFileInfo::exists(p)) {
            l.kind = Kind::Unknown;
            l.paths = {a};
            return l;
        }
        if (!p.isEmpty())
            l.paths << p;
    }
    return l;
}

} // namespace uqportal::launch
