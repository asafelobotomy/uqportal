#include "recentfolders.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace uqportal::recentfolders {

QString statePath()
{
    const QString env = qEnvironmentVariable("UQPORTAL_RECENT_FOLDERS");
    if (!env.isEmpty())
        return env;
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + QStringLiteral("/uqportal/recent-folders");
}

QList<Visit> parse(const QString &text)
{
    QList<Visit> out;
    for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const qsizetype tab = line.indexOf(QLatin1Char('\t'));
        bool ok = false;
        const qint64 when = tab > 0 ? line.left(tab).toLongLong(&ok) : 0;
        const QString path = tab > 0 ? line.mid(tab + 1) : QString();
        if (ok && path.startsWith(QLatin1Char('/')) && out.size() < kKeep)
            out << Visit{path, when};
    }
    return out;
}

QString format(const QList<Visit> &visits)
{
    QString out;
    for (const Visit &v : visits)
        out += QString::number(v.when) + QLatin1Char('\t') + v.path + QLatin1Char('\n');
    return out;
}

QList<Visit> noted(QList<Visit> visits, const QString &path, qint64 when, int keep)
{
    visits.removeIf([&](const Visit &v) { return v.path == path; });
    visits.prepend(Visit{path, when});
    if (visits.size() > keep)
        visits.resize(keep);
    return visits;
}

QList<Visit> read()
{
    QFile f(statePath());
    if (f.size() > 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return {};
    return parse(QString::fromUtf8(f.readAll()));
}

namespace {

bool write(const QList<Visit> &visits)
{
    const QString file = statePath();
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(format(visits).toUtf8());
    return out.commit();
}

} // namespace

bool note(const QString &path)
{
    if (!path.startsWith(QLatin1Char('/')) || path.contains(QLatin1Char('\n')))
        return false;
    const QList<Visit> now = read();
    if (!now.isEmpty() && now.first().path == path)
        return true;
    return write(noted(now, path, QDateTime::currentMSecsSinceEpoch()));
}

bool clear()
{
    return !QFile::exists(statePath()) || QFile::remove(statePath());
}

} // namespace uqportal::recentfolders
