#include "portalconf.h"

namespace uqportal::conf {

namespace {

const QString kPreferred = QStringLiteral("[preferred]");
const QString kFallback = QStringLiteral("[preferred]\ndefault=hyprland;gtk\n");

QString keyOf(const QString &line)
{
    const QString t = line.trimmed();
    const qsizetype eq = t.indexOf(QLatin1Char('='));
    return eq < 0 ? QString() : t.left(eq).trimmed();
}

QString valueOf(const QString &line)
{
    const qsizetype eq = line.indexOf(QLatin1Char('='));
    return eq < 0 ? QString() : line.mid(eq + 1).trimmed();
}

bool isSection(const QString &line)
{
    const QString t = line.trimmed();
    return t.startsWith(QLatin1Char('[')) && t.endsWith(QLatin1Char(']'));
}

/// The uqportal interfaces `text` sends to the uq backend in [preferred].
QStringList routed(const QString &text)
{
    bool inPreferred = false;
    QStringList out;
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        if (isSection(l)) {
            inPreferred = l.trimmed() == kPreferred;
            continue;
        }
        if (inPreferred && interfaces.contains(keyOf(l)) &&
            valueOf(l).split(QLatin1Char(';')).value(0) == QLatin1String("uq"))
            out << keyOf(l);
    }
    return out;
}

QString joined(QStringList lines)
{
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    return lines.isEmpty() ? QString() : lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

} // namespace

QString desktopName(const QString &xdgCurrentDesktop)
{
    const QString first = xdgCurrentDesktop.split(QLatin1Char(':'), Qt::SkipEmptyParts).value(0).trimmed();
    return first.isEmpty() ? QStringLiteral("hyprland") : first.toLower();
}

QStringList searchDirs(const QString &configHome)
{
    return {configHome + QStringLiteral("/xdg-desktop-portal"), QStringLiteral("/etc/xdg/xdg-desktop-portal"),
            QStringLiteral("/etc/xdg-desktop-portal"), QStringLiteral("/usr/share/xdg-desktop-portal")};
}

QString enable(const QString &existing, const QString &base)
{
    QString text = existing;
    if (text.trimmed().isEmpty()) {
        text = base.trimmed().isEmpty() ? kFallback : base;
        text = header + QLatin1Char('\n') + text;
    }
    QStringList lines = text.split(QLatin1Char('\n'));
    // Our keys go away first, wherever they were, then into [preferred] right after its header.
    QStringList kept;
    for (const QString &l : lines)
        if (!interfaces.contains(keyOf(l)))
            kept << l;
    qsizetype at = -1;
    for (qsizetype i = 0; i < kept.size(); ++i)
        if (kept[i].trimmed() == kPreferred)
            at = i;
    if (at < 0) {
        while (!kept.isEmpty() && kept.last().trimmed().isEmpty())
            kept.removeLast();
        if (!kept.isEmpty())
            kept << QString();
        kept << kPreferred;
        at = kept.size() - 1;
    }
    QStringList ours;
    for (const QString &i : interfaces)
        ours << i + QStringLiteral("=uq");
    for (qsizetype k = 0; k < ours.size(); ++k)
        kept.insert(at + 1 + k, ours[k]);
    return joined(kept);
}

QString disable(const QString &text, const QString &base)
{
    QStringList kept;
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        const QString key = keyOf(l);
        if (interfaces.contains(key) && valueOf(l).split(QLatin1Char(';')).value(0) == QLatin1String("uq"))
            continue;
        kept << l;
    }
    if (!kept.isEmpty() && kept.first() == header) {
        // Our own file: gone, unless the user added something to it since.
        const QString rest = joined(kept.mid(1));
        const QString orig = base.trimmed().isEmpty() ? kFallback : base;
        if (rest.trimmed() == orig.trimmed())
            return QString();
    }
    return joined(kept);
}

bool desktopRoutes(const QString &base)
{
    return routed(base).size() == interfaces.size();
}

QString enableOnDesktop(const QString &existing, const QString &base)
{
    if (existing.trimmed().isEmpty())
        return QString();
    QStringList lines = existing.split(QLatin1Char('\n'));
    if (lines.first() == header) {
        // Ours: a copy of the desktop's file from when `enable` ran, maybe older than it is now.
        const QStringList baseLines = base.split(QLatin1Char('\n'));
        bool extra = false;
        for (const QString &l : lines.mid(1)) {
            const QString t = l.trimmed();
            if (t.isEmpty() || interfaces.contains(keyOf(t)) || baseLines.contains(l))
                continue;
            extra = true;
        }
        if (!extra)
            return QString();
    }
    return enable(existing, base);
}

QString disableOnDesktop(const QString &existing, const QString &base)
{
    const QString text = existing.trimmed().isEmpty() ? header + QLatin1Char('\n') + base : existing;
    QStringList kept;
    for (const QString &l : text.split(QLatin1Char('\n')))
        if (!(interfaces.contains(keyOf(l)) && valueOf(l).split(QLatin1Char(';')).value(0) == QLatin1String("uq")))
            kept << l;
    return joined(kept);
}

bool isEnabled(const QString &text)
{
    const QStringList on = routed(text);
    for (const QString &i : core)
        if (!on.contains(i))
            return false;
    return true;
}

QStringList notRouted(const QString &text)
{
    const QStringList on = routed(text);
    QStringList out;
    for (const QString &i : interfaces)
        if (!on.contains(i))
            out << i.section(QLatin1Char('.'), -1);
    return out;
}

} // namespace uqportal::conf
