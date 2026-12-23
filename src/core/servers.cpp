#include "servers.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

namespace uqportal::servers {

namespace {

QString stateDir()
{
    const QString env = qEnvironmentVariable("UQPORTAL_KEEPS");
    return !env.isEmpty() ? env : QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + QStringLiteral("/uqportal");
}

bool write(const QStringList &list)
{
    QDir().mkpath(stateDir());
    QSaveFile f(statePath());
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(list.join(QLatin1Char('\n')).toUtf8());
    if (!list.isEmpty())
        f.write("\n");
    return f.commit();
}

} // namespace

QString tidy(const QString &address)
{
    QUrl u(address.trimmed(), QUrl::StrictMode);
    if (!u.isValid() || u.scheme().isEmpty() || u.host().isEmpty() || u.scheme() == QLatin1String("file"))
        return QString();
    u.setPassword(QString());
    u.setFragment(QString());
    QString out = u.toString(QUrl::FullyEncoded);
    while (out.endsWith(QLatin1Char('/')) && !out.endsWith(QLatin1String("://")))
        out.chop(1);
    return out;
}

QStringList with(const QStringList &list, const QString &address)
{
    const QString a = tidy(address);
    if (a.isEmpty())
        return list;
    QStringList out{a};
    for (const QString &l : list)
        if (l != a && out.size() < kMost)
            out << l;
    return out;
}

QString kind(const QString &address)
{
    const QString s = QUrl(address).scheme();
    if (s == QLatin1String("sftp") || s == QLatin1String("ssh"))
        return QStringLiteral("SSH");
    if (s == QLatin1String("smb"))
        return QStringLiteral("Windows share");
    if (s == QLatin1String("ftp") || s == QLatin1String("ftps") || s == QLatin1String("ftpis"))
        return QStringLiteral("FTP");
    if (s.startsWith(QLatin1String("dav")))
        return QStringLiteral("WebDAV");
    if (s == QLatin1String("nfs"))
        return QStringLiteral("NFS");
    if (s == QLatin1String("afp"))
        return QStringLiteral("Apple share");
    return s.toUpper();
}

QString label(const QString &address)
{
    const QUrl u(address);
    QString folder = u.path();
    while (folder.startsWith(QLatin1Char('/')))
        folder.remove(0, 1);
    QString out = folder.isEmpty() ? u.host() : QStringLiteral("%1 on %2").arg(folder, u.host());
    if (!u.userName().isEmpty())
        out += QStringLiteral(" (%1)").arg(u.userName());
    return out;
}

QString statePath() { return stateDir() + QStringLiteral("/servers"); }

QStringList read()
{
    QFile f(statePath());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024)
        return {};
    QStringList out;
    for (const QString &line : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString a = tidy(line);
        if (!a.isEmpty() && !out.contains(a) && out.size() < kMost)
            out << a;
    }
    return out;
}

bool remember(const QString &address)
{
    const QStringList before = read();
    const QStringList after = with(before, address);
    return after == before || write(after);
}

bool forget(const QString &address)
{
    QStringList list = read();
    return list.removeAll(tidy(address)) == 0 || write(list);
}

QVariantList rows(const QStringList &addresses)
{
    QVariantList out;
    for (const QString &a : addresses)
        out << QVariantMap{{QStringLiteral("address"), a}, {QStringLiteral("name"), label(a)}, {QStringLiteral("kind"), kind(a)},
                           {QStringLiteral("icon"), QStringLiteral("folder-network")}};
    return out;
}

} // namespace uqportal::servers
