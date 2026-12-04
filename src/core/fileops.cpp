#include "fileops.h"

#include "config.h"
#include "places.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

namespace uqportal {

namespace {

QString bookmarksFile()
{
    QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!QDir::isAbsolutePath(cfg))
        cfg = QDir::homePath() + QStringLiteral("/.config");
    return cfg + QStringLiteral("/gtk-3.0/bookmarks");
}

QString readAll(const QString &file)
{
    QFile f(file);
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

} // namespace

QString FileOps::rename(const QString &path, const QString &name) const
{
    const QString bad = nameProblem(name);
    if (!bad.isEmpty())
        return bad;
    const QFileInfo fi(path);
    if (fi.fileName() == name)
        return QString();
    const QString dest = fi.absolutePath() + QLatin1Char('/') + name;
    if (QFileInfo::exists(dest))
        return QStringLiteral("“%1” is already here.").arg(name);
    if (!QFile::rename(path, dest))
        return QStringLiteral("Couldn't rename “%1”: you may not be allowed to change this folder.").arg(fi.fileName());
    return QString();
}

QString FileOps::newFile(const QString &folder, const QString &name) const
{
    const QString bad = nameProblem(name);
    if (!bad.isEmpty())
        return bad;
    QFile f(QDir(folder).filePath(name));
    if (f.exists())
        return QStringLiteral("“%1” is already here.").arg(name);
    if (!f.open(QIODevice::NewOnly | QIODevice::WriteOnly))
        return QStringLiteral("Couldn't make “%1” here: you may not be allowed to change this folder.").arg(name);
    return QString();
}

bool FileOps::isBookmarked(const QString &folder) const
{
    const QString url = QUrl::fromLocalFile(folder).toString(QUrl::FullyEncoded);
    for (const QString &line : readAll(bookmarksFile()).split(QLatin1Char('\n')))
        if (line.section(QLatin1Char(' '), 0, 0) == url)
            return true;
    return false;
}

QString FileOps::bookmark(const QString &folder)
{
    if (isBookmarked(folder))
        return QString();
    QString text = readAll(bookmarksFile());
    if (!text.isEmpty() && !text.endsWith(QLatin1Char('\n')))
        text += QLatin1Char('\n');
    text += QUrl::fromLocalFile(folder).toString(QUrl::FullyEncoded) + QLatin1Char('\n');
    if (!config::writeAtomically(bookmarksFile(), text.toUtf8()))
        return QStringLiteral("Couldn't write %1.").arg(bookmarksFile());
    emit bookmarksChanged();
    return QString();
}

} // namespace uqportal
