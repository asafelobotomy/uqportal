#include "apps.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>

namespace uqportal::apps {

namespace {

QString unescape(const QString &v)
{
    QString out;
    out.reserve(v.size());
    for (qsizetype i = 0; i < v.size(); ++i) {
        if (v[i] == QLatin1Char('\\') && i + 1 < v.size()) {
            const QChar n = v[++i];
            if (n == QLatin1Char('n'))
                out += QLatin1Char('\n');
            else if (n == QLatin1Char('t'))
                out += QLatin1Char('\t');
            else if (n == QLatin1Char('s'))
                out += QLatin1Char(' ');
            else
                out += n;
        } else {
            out += v[i];
        }
    }
    return out;
}

QString localised(const QHash<QString, QString> &kv, const QString &key, const QString &locale)
{
    const QString lang = locale.section(QLatin1Char('_'), 0, 0);
    for (const QString &k : {key + QLatin1Char('[') + locale + QLatin1Char(']'),
                             key + QLatin1Char('[') + lang + QLatin1Char(']'), key})
        if (kv.contains(k))
            return kv.value(k);
    return QString();
}

} // namespace

std::optional<Entry> parse(const QString &id, const QString &text, const QString &locale)
{
    QHash<QString, QString> kv;
    bool inGroup = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inGroup = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inGroup || line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (eq > 0)
            kv.insert(line.left(eq).trimmed(), unescape(line.mid(eq + 1).trimmed()));
    }
    if (kv.value(QStringLiteral("Type")) != QLatin1String("Application"))
        return std::nullopt;
    Entry e;
    e.id = id;
    e.name = localised(kv, QStringLiteral("Name"), locale);
    if (e.name.isEmpty())
        return std::nullopt;
    e.genericName = localised(kv, QStringLiteral("GenericName"), locale);
    e.comment = localised(kv, QStringLiteral("Comment"), locale);
    e.icon = kv.value(QStringLiteral("Icon"));
    e.mimeTypes = kv.value(QStringLiteral("MimeType")).split(QLatin1Char(';'), Qt::SkipEmptyParts);
    e.hidden = kv.value(QStringLiteral("NoDisplay")) == QLatin1String("true") ||
               kv.value(QStringLiteral("Hidden")) == QLatin1String("true");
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
    const QString name = id.endsWith(QLatin1String(".desktop")) ? id : id + QStringLiteral(".desktop");
    for (const QString &d : searchDirs) {
        const QString direct = d + QLatin1Char('/') + name;
        if (QFileInfo(direct).isFile())
            return direct;
        // "kde-org.kate.desktop" may live at kde/org.kate.desktop.
        QString nested = name;
        for (qsizetype i = 0; i < nested.size(); ++i) {
            if (nested[i] != QLatin1Char('-'))
                continue;
            QString candidate = nested;
            candidate[i] = QLatin1Char('/');
            if (QFileInfo(d + QLatin1Char('/') + candidate).isFile())
                return d + QLatin1Char('/') + candidate;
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
