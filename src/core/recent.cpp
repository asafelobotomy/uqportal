#include "recent.h"

#include <QHash>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>
#include <algorithm>

namespace uqportal::recent {

QList<Entry> parse(const QString &xbel)
{
    QHash<QString, QDateTime> latest;
    QXmlStreamReader xml(xbel);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != QLatin1String("bookmark"))
            continue;
        const auto a = xml.attributes();
        const QUrl url(a.value(QLatin1String("href")).toString());
        if (!url.isLocalFile())
            continue;
        QDateTime when;
        for (const char *key : {"added", "modified", "visited"}) {
            const QDateTime t = QDateTime::fromString(a.value(QLatin1String(key)).toString(), Qt::ISODateWithMs);
            if (t.isValid() && (!when.isValid() || t > when))
                when = t;
        }
        const QString path = url.toLocalFile();
        if (!latest.contains(path) || when > latest[path])
            latest[path] = when;
    }
    QList<Entry> out;
    for (auto it = latest.cbegin(); it != latest.cend(); ++it)
        out << Entry{it.key(), it.value()};
    std::sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) {
        return a.used != b.used ? a.used > b.used : a.path < b.path;
    });
    return out;
}

QString xbelPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/recently-used.xbel");
}

} // namespace uqportal::recent
