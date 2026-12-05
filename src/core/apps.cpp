#include "apps.h"

#include "desktopfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>

namespace uqportal::apps {

std::optional<Entry> parse(const QString &id, const QString &text, const QString &locale)
{
    const desktopfile::Keys kv = desktopfile::groups(text).value(QStringLiteral("Desktop Entry"));
    if (kv.value(QStringLiteral("Type")) != QLatin1String("Application"))
        return std::nullopt;
    Entry e;
    e.id = id;
    e.name = desktopfile::localised(kv, QStringLiteral("Name"), locale);
    if (e.name.isEmpty())
        return std::nullopt;
    e.genericName = desktopfile::localised(kv, QStringLiteral("GenericName"), locale);
    e.comment = desktopfile::localised(kv, QStringLiteral("Comment"), locale);
    e.icon = kv.value(QStringLiteral("Icon"));
    e.mimeTypes = desktopfile::list(kv.value(QStringLiteral("MimeType")));
    e.exec = kv.value(QStringLiteral("Exec"));
    e.terminal = kv.value(QStringLiteral("Terminal")) == QLatin1String("true");
    e.removed = kv.value(QStringLiteral("Hidden")) == QLatin1String("true");
    e.hidden = e.removed || kv.value(QStringLiteral("NoDisplay")) == QLatin1String("true");
    return e;
}

QStringList dirs()
{
    QStringList out;
    QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (!QDir::isAbsolutePath(dataHome))
        dataHome = QDir::homePath() + QStringLiteral("/.local/share");
    out << dataHome + QStringLiteral("/applications");
    QString dataDirs = qEnvironmentVariable("XDG_DATA_DIRS");
    if (dataDirs.isEmpty())
        dataDirs = QStringLiteral("/usr/local/share:/usr/share");
    for (const QString &d : dataDirs.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        if (QDir::isAbsolutePath(d))
            out << d + QStringLiteral("/applications");
    out.removeDuplicates();
    return out;
}

QString fileFor(const QString &id, const QStringList &searchDirs)
{
    if (id.isEmpty() || id.contains(QLatin1Char('/')) || id.startsWith(QLatin1Char('.')))
        return QString();
    // Portal ids drop ".desktop", and Telegram's id is org.telegram.desktop: an id ending in
    // ".desktop" is tried as written, then as `<id>.desktop`.
    const bool suffixed = id.endsWith(QLatin1String(".desktop"));
    QStringList names{suffixed ? id : id + QStringLiteral(".desktop")};
    if (suffixed)
        names << id + QStringLiteral(".desktop");
    for (const QString &name : names) {
        for (const QString &d : searchDirs) {
            const QString direct = d + QLatin1Char('/') + name;
            if (QFileInfo(direct).isFile())
                return direct;
            // "kde-org.kate.desktop" may live at kde/org.kate.desktop.
            for (qsizetype i = 0; i < name.size(); ++i) {
                if (name[i] != QLatin1Char('-'))
                    continue;
                QString candidate = name;
                candidate[i] = QLatin1Char('/');
                if (QFileInfo(d + QLatin1Char('/') + candidate).isFile())
                    return d + QLatin1Char('/') + candidate;
            }
        }
    }
    return QString();
}

Entry lookup(const QString &id, const QStringList &searchDirs)
{
    const QString file = fileFor(id, searchDirs);
    if (!file.isEmpty()) {
        QFile f(file);
        if (f.size() < 256 * 1024 && f.open(QIODevice::ReadOnly))
            if (auto e = parse(id, QString::fromUtf8(f.readAll()), QLocale().name()))
                return *e;
    }
    Entry e;
    e.id = id;
    // "org.kde.dolphin" → "dolphin"
    e.name = id.section(QLatin1Char('.'), -1);
    if (!e.name.isEmpty())
        e.name[0] = e.name[0].toUpper();
    e.icon = id;
    return e;
}

QVariantMap toMap(const Entry &e)
{
    return {{QStringLiteral("id"), e.id},
            {QStringLiteral("name"), e.name},
            {QStringLiteral("comment"), e.comment.isEmpty() ? e.genericName : e.comment},
            {QStringLiteral("icon"), e.icon.isEmpty() ? QStringLiteral("application-x-executable") : e.icon}};
}

QList<Entry> search(const QList<Entry> &entries, const QString &query)
{
    const QString q = query.trimmed();
    if (q.isEmpty())
        return entries;
    QList<Entry> starts, holds, rest;
    for (const Entry &e : entries) {
        if (e.name.startsWith(q, Qt::CaseInsensitive))
            starts << e;
        else if (e.name.contains(q, Qt::CaseInsensitive))
            holds << e;
        else if (e.id.contains(q, Qt::CaseInsensitive) || e.genericName.contains(q, Qt::CaseInsensitive) ||
                 e.comment.contains(q, Qt::CaseInsensitive))
            rest << e;
    }
    return starts + holds + rest;
}

} // namespace uqportal::apps
