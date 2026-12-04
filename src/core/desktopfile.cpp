#include "desktopfile.h"

#include <QStringList>

namespace uqportal::desktopfile {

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

} // namespace

QHash<QString, Keys> groups(const QString &text)
{
    QHash<QString, Keys> out;
    QString group;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            group = line.mid(1, line.size() - 2);
            continue;
        }
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (group.isEmpty() || eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed();
        if (!out[group].contains(key))
            out[group].insert(key, unescape(line.mid(eq + 1).trimmed()));
    }
    return out;
}

QString localised(const Keys &keys, const QString &key, const QString &locale)
{
    const QString lang = locale.section(QLatin1Char('_'), 0, 0);
    for (const QString &k : {key + QLatin1Char('[') + locale + QLatin1Char(']'),
                             key + QLatin1Char('[') + lang + QLatin1Char(']'), key})
        if (keys.contains(k))
            return keys.value(k);
    return QString();
}

QStringList list(const QString &value) { return value.split(QLatin1Char(';'), Qt::SkipEmptyParts); }

} // namespace uqportal::desktopfile
