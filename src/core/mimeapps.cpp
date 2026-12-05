#include "mimeapps.h"

#include "config.h"
#include "desktopfile.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMimeDatabase>
#include <QSaveFile>

namespace uqportal::mimeapps {

namespace {

QString bare(const QString &id) { return id.endsWith(QLatin1String(".desktop")) ? id.chopped(8) : id; }

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

QString configHome()
{
    const QString v = qEnvironmentVariable("XDG_CONFIG_HOME");
    return QDir::isAbsolutePath(v) ? v : QDir::homePath() + QStringLiteral("/.config");
}

QHash<QString, QStringList> ids(const desktopfile::Keys &keys)
{
    QHash<QString, QStringList> out;
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        QStringList l;
        for (const QString &id : desktopfile::list(it.value()))
            l << bare(id.trimmed());
        out.insert(it.key(), l);
    }
    return out;
}

} // namespace

Lists parse(const QString &text)
{
    const auto g = desktopfile::groups(text);
    return {ids(g.value(QStringLiteral("Default Applications"))), ids(g.value(QStringLiteral("Added Associations"))),
            ids(g.value(QStringLiteral("Removed Associations")))};
}

QStringList files(const QString &desktop)
{
    QStringList dirs{configHome()};
    QString cfgDirs = qEnvironmentVariable("XDG_CONFIG_DIRS");
    if (cfgDirs.isEmpty())
        cfgDirs = QStringLiteral("/etc/xdg");
    dirs << cfgDirs.split(QLatin1Char(':'), Qt::SkipEmptyParts) << apps::dirs();
    QStringList out;
    for (const QString &d : dirs) {
        if (!desktop.isEmpty())
            out << d + QLatin1Char('/') + desktop + QStringLiteral("-mimeapps.list");
        out << d + QStringLiteral("/mimeapps.list");
    }
    return out;
}

QStringList chain(const QString &mime)
{
    QStringList out{mime};
    const QMimeType t = QMimeDatabase().mimeTypeForName(mime);
    if (t.isValid()) {
        if (t.name() != mime)
            out << t.name(); // `mime` was an alias
        out << t.allAncestors();
    }
    out.removeDuplicates();
    return out;
}

QList<apps::Entry> pick(const QStringList &types, const QList<Lists> &lists, const QList<apps::Entry> &all)
{
    QHash<QString, const apps::Entry *> byId;
    for (const apps::Entry &e : all)
        if (!e.removed && !e.exec.isEmpty() && !byId.contains(e.id))
            byId.insert(e.id, &e);
    QStringList order;
    QSet<QString> banned;
    const auto offer = [&](const QString &id) {
        if (byId.contains(id) && !banned.contains(id) && !order.contains(id))
            order << id;
    };
    for (const QString &t : types) {
        // A list's removals hold for the lists after it, for this type and the wider ones.
        for (const Lists &l : lists) {
            for (const QString &id : l.defaults.value(t))
                offer(id);
            for (const QString &id : l.added.value(t))
                offer(id);
            for (const QString &id : l.removed.value(t))
                banned.insert(id);
        }
        QList<const apps::Entry *> named;
        for (const apps::Entry &e : all)
            if (e.mimeTypes.contains(t))
                named << &e;
        std::stable_sort(named.begin(), named.end(), [](const apps::Entry *a, const apps::Entry *b) {
            return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
        });
        for (const apps::Entry *e : named)
            offer(e->id);
    }
    QList<apps::Entry> out;
    for (const QString &id : order)
        out << *byId.value(id);
    return out;
}

QString withDefault(const QString &text, const QString &mime, const QString &id)
{
    const QString line = mime + QLatin1Char('=') + bare(id) + QStringLiteral(".desktop;");
    QStringList lines = text.split(QLatin1Char('\n'));
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    int group = -1, end = -1;
    for (int i = 0; i < lines.size(); ++i) {
        const QString t = lines.at(i).trimmed();
        if (t == QLatin1String("[Default Applications]")) {
            group = i;
            end = lines.size();
        } else if (group >= 0 && end == lines.size() && t.startsWith(QLatin1Char('['))) {
            end = i;
        } else if (group >= 0 && end == lines.size() && t.startsWith(mime + QLatin1Char('='))) {
            lines[i] = line;
            return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
        }
    }
    if (group < 0) {
        if (!lines.isEmpty())
            lines << QString();
        lines << QStringLiteral("[Default Applications]") << line;
    } else {
        // After the group's last key, before the blank lines that part it from the next group.
        int at = end;
        while (at > group + 1 && lines.at(at - 1).trimmed().isEmpty())
            --at;
        lines.insert(at, line);
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QList<apps::Entry> installed()
{
    static QList<apps::Entry> cache;
    static QString stamp;
    const QStringList dirs = apps::dirs();
    QString now;
    for (const QString &d : dirs)
        now += QString::number(QFileInfo(d).lastModified().toMSecsSinceEpoch()) + QLatin1Char(',');
    if (now == stamp && !cache.isEmpty())
        return cache;
    QList<apps::Entry> out;
    QSet<QString> seen;
    const QString locale = QLocale().name();
    for (const QString &d : dirs) {
        QDirIterator it(d, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            const QString file = it.next();
            // "kde/org.kate.desktop" has the id "kde-org.kate".
            const QString id = bare(QDir(d).relativeFilePath(file)).replace(QLatin1Char('/'), QLatin1Char('-'));
            if (seen.contains(id))
                continue;
            seen.insert(id);
            if (auto e = apps::parse(id, readSmall(file), locale))
                out << *e;
        }
    }
    cache = out;
    stamp = now;
    return out;
}

QList<apps::Entry> appsFor(const QString &mime)
{
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").section(QLatin1Char(':'), 0, 0).toLower();
    QList<Lists> lists;
    for (const QString &f : files(desktop)) {
        const QString text = readSmall(f);
        if (!text.isEmpty())
            lists << parse(text);
    }
    return pick(chain(mime), lists, installed());
}

bool setDefault(const QString &mime, const QString &id)
{
    const QString file = configHome() + QStringLiteral("/mimeapps.list");
    QDir().mkpath(configHome());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    // An id that already ends in ".desktop" (Telegram's org.telegram.desktop) keeps it when that
    // is what is installed: withDefault would otherwise cut it off.
    QString fileId = id;
    if (id.endsWith(QLatin1String(".desktop")) && apps::fileFor(id).endsWith(QLatin1Char('/') + id + QStringLiteral(".desktop")))
        fileId = id + QStringLiteral(".desktop");
    f.write(withDefault(readSmall(file), mime, fileId).toUtf8());
    return f.commit();
}

} // namespace uqportal::mimeapps
