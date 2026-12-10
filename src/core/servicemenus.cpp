#include "servicemenus.h"

#include "desktopfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>

namespace uqportal::servicemenus {

Menu parse(const QString &file, const QString &text, const QString &locale)
{
    Menu m;
    const auto groups = desktopfile::groups(text);
    const desktopfile::Keys main = groups.value(QStringLiteral("Desktop Entry"));
    if (main.value(QStringLiteral("Type")) != QLatin1String("Service")
        || main.value(QStringLiteral("Hidden")) == QLatin1String("true")
        // An app whose own uQportal menu covers it (GutCheck's Git menu) leaves its Dolphin one out.
        || main.value(QStringLiteral("X-uQportal-Hide")) == QLatin1String("true"))
        return m;
    m.mimes = desktopfile::list(main.value(QStringLiteral("MimeType")));
    m.minFiles = main.value(QStringLiteral("X-KDE-MinNumberOfUrls")).toInt();
    m.maxFiles = main.value(QStringLiteral("X-KDE-MaxNumberOfUrls")).toInt();
    const QString submenu = desktopfile::localised(main, QStringLiteral("X-KDE-Submenu"), locale);
    const QString terminalKey = QStringLiteral("Terminal");
    for (const QString &id : desktopfile::list(main.value(QStringLiteral("Actions")))) {
        const desktopfile::Keys k = groups.value(QStringLiteral("Desktop Action ") + id.trimmed());
        const QString terminal = k.contains(terminalKey) ? k.value(terminalKey) : main.value(terminalKey);
        Action a{file, id.trimmed(), desktopfile::localised(k, QStringLiteral("Name"), locale),
                 k.value(QStringLiteral("Icon")), k.value(QStringLiteral("Exec")), submenu,
                 terminal == QLatin1String("true")};
        if (!a.name.isEmpty() && !a.exec.isEmpty())
            m.actions << a;
    }
    return m;
}

bool matches(const QStringList &mimes, const QStringList &chain, bool dir)
{
    for (const QString &m : mimes) {
        if (m == QLatin1String("all/all") || (m == QLatin1String("all/allfiles") && !dir))
            return true;
        // "application/octet-stream" is every file's widest type: it means all files.
        if (m == QLatin1String("application/octet-stream") && dir)
            continue;
        if (chain.contains(m))
            return true;
        if (m.endsWith(QLatin1String("/*"))) {
            const QString prefix = m.chopped(1); // "image/"
            // Only the item's own type counts for a group: every file is "application/…" at root.
            if (!chain.isEmpty() && chain.first().startsWith(prefix))
                return true;
        }
    }
    return false;
}

QStringList dirs()
{
    QStringList out;
    QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (!QDir::isAbsolutePath(dataHome))
        dataHome = QDir::homePath() + QStringLiteral("/.local/share");
    out << dataHome + QStringLiteral("/kio/servicemenus");
    QString dataDirs = qEnvironmentVariable("XDG_DATA_DIRS");
    if (dataDirs.isEmpty())
        dataDirs = QStringLiteral("/usr/local/share:/usr/share");
    for (const QString &d : dataDirs.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        if (QDir::isAbsolutePath(d))
            out << d + QStringLiteral("/kio/servicemenus");
    out.removeDuplicates();
    return out;
}

QList<Menu> installed(const QStringList &searchDirs)
{
    QList<Menu> out;
    QSet<QString> seen;
    const QString locale = QLocale().name();
    for (int i = 0; i < searchDirs.size(); ++i) {
        const QDir dir(searchDirs.at(i));
        for (const QFileInfo &fi : dir.entryInfoList({QStringLiteral("*.desktop")}, QDir::Files, QDir::Name)) {
            if (seen.contains(fi.fileName()))
                continue;
            seen.insert(fi.fileName());
            if (i == 0 && !fi.isExecutable())
                continue;
            QFile f(fi.absoluteFilePath());
            if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
                continue;
            const Menu m = parse(fi.absoluteFilePath(), QString::fromUtf8(f.readAll()), locale);
            if (!m.actions.isEmpty())
                out << m;
        }
    }
    return out;
}

QList<Action> forSelection(const QList<Menu> &menus, const QList<QStringList> &chains, const QList<bool> &areDirs)
{
    QList<Action> out;
    const int n = int(chains.size());
    if (n == 0 || areDirs.size() != chains.size())
        return out;
    for (const Menu &m : menus) {
        if (n < m.minFiles || (m.maxFiles > 0 && n > m.maxFiles))
            continue;
        bool all = true;
        for (int i = 0; i < n && all; ++i)
            all = matches(m.mimes, chains.at(i), areDirs.at(i));
        if (all)
            out << m.actions;
    }
    return out;
}

} // namespace uqportal::servicemenus
