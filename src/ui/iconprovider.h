// image://icon/<name>: a theme icon (QIcon::fromTheme), falling back through the name's shorter
// forms ("text-x-c++src" → "text-x-generic") and then a plain file or app icon. Synchronous on
// purpose: uQ's apps never load image://icon asynchronously (a theme lookup off the GUI thread
// crashed notifd once).
#pragma once

#include <QIcon>
#include <QQuickImageProvider>

namespace uqportal {

class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override
    {
        const int edge = requested.isValid() && requested.width() > 0 ? requested.width() : 32;
        const QIcon icon = find(id);
        const QPixmap pm = icon.pixmap(QSize(edge, edge));
        if (size)
            *size = pm.size();
        return pm;
    }

    static QIcon find(const QString &id)
    {
        if (id.startsWith(QLatin1Char('/')))
            return QIcon(id);
        QString name = id;
        while (!name.isEmpty()) {
            if (QIcon::hasThemeIcon(name))
                return QIcon::fromTheme(name);
            const qsizetype dash = name.lastIndexOf(QLatin1Char('-'));
            if (dash <= 0)
                break;
            name.truncate(dash);
        }
        const qsizetype slash = id.indexOf(QLatin1Char('-'));
        const QString generic = slash > 0 ? id.left(slash) + QStringLiteral("-x-generic") : QString();
        for (const QString &n : {generic, QStringLiteral("application-x-executable"), QStringLiteral("text-x-generic")})
            if (!n.isEmpty() && QIcon::hasThemeIcon(n))
                return QIcon::fromTheme(n);
        return QIcon::fromTheme(QStringLiteral("unknown"));
    }
};

} // namespace uqportal
