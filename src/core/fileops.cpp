#include "fileops.h"

#include "config.h"
#include "places.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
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

QVariantList FileOps::templatesIn(const QString &dir)
{
    QVariantList out;
    if (dir.isEmpty() || QDir(dir) == QDir::home())
        return out;
    const auto files = QDir(dir).entryInfoList(QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware);
    for (const QFileInfo &f : files)
        out << QVariantMap{{QStringLiteral("name"), f.fileName()}, {QStringLiteral("path"), f.absoluteFilePath()}};
    return out;
}

QVariantList FileOps::templates() const
{
    return templatesIn(QStandardPaths::writableLocation(QStandardPaths::TemplatesLocation));
}

QString FileOps::newFile(const QString &folder, const QString &name, const QString &from) const
{
    const QString bad = nameProblem(name);
    if (!bad.isEmpty())
        return bad;
    QFile f(QDir(folder).filePath(name));
    if (f.exists())
        return QStringLiteral("“%1” is already here.").arg(name);
    if (!from.isEmpty() && !QFileInfo(from).isFile())
        return QStringLiteral("The template “%1” is gone.").arg(QFileInfo(from).fileName());
    if (from.isEmpty() ? !f.open(QIODevice::NewOnly | QIODevice::WriteOnly) : !QFile::copy(from, f.fileName()))
        return QStringLiteral("Couldn't make “%1” here: you may not be allowed to change this folder.").arg(name);
    // A copy keeps the template's rights; the new file is the person's to change.
    if (!from.isEmpty())
        f.setPermissions(f.permissions() | QFileDevice::WriteOwner);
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
