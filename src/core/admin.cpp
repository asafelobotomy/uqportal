#include "admin.h"

#include "fileops.h"
#include "places.h"
#include "transfer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace uqportal {

namespace admin {

namespace {

bool whole(const QString &path)
{
    return path.startsWith(QLatin1Char('/')) && QDir::cleanPath(path) == path;
}

/// "/" and the folders right under it (/etc, /usr, /home) are never deleted or renamed here.
bool tooHigh(const QString &path)
{
    return path.count(QLatin1Char('/')) < 2;
}

/// A folder the system is built from: the first three levels of /usr, /etc, /boot, /efi, /var,
/// /opt, /srv and /root (/usr/lib, /etc/pam.d, /boot/EFI/Linux), and everyone's home folder.
/// One password must not be able to take one of them away. Files in them can still go.
bool systemFolder(const QString &path)
{
    static const QStringList tops{QStringLiteral("usr"), QStringLiteral("etc"), QStringLiteral("boot"),
                                  QStringLiteral("efi"), QStringLiteral("var"), QStringLiteral("opt"),
                                  QStringLiteral("srv"), QStringLiteral("root")};
    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return true;
    const QFileInfo fi(path);
    if (!fi.isDir() || fi.isSymLink())
        return false;
    if (parts.first() == QLatin1String("home"))
        return parts.size() <= 2;
    return tops.contains(parts.first()) && parts.size() <= 3;
}

QString remove(const QStringList &paths)
{
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        if (const QString why = staysPut(p); !why.isEmpty())
            return why;
        if (!fi.exists() && !fi.isSymLink())
            return QStringLiteral("“%1” is no longer there.").arg(fi.fileName());
        const bool ok = fi.isDir() && !fi.isSymLink() ? QDir(p).removeRecursively() : QFile::remove(p);
        if (!ok)
            return QStringLiteral("Couldn't delete “%1”.").arg(fi.fileName());
    }
    return {};
}

} // namespace

QString staysPut(const QString &path)
{
    if (tooHigh(path) || systemFolder(path))
        return QStringLiteral("“%1” is part of the system and stays.").arg(path);
    return {};
}

QString perform(const QString &verb, const QStringList &args)
{
    const QString bad = QStringLiteral("uqportal-admin: “%1” isn't something it does that way.").arg(verb);
    const bool named = verb == QLatin1String("folder") || verb == QLatin1String("file") || verb == QLatin1String("rename");
    if (args.isEmpty() || (named && args.size() != 2))
        return bad;
    // The last argument of these three is a name, every other one a whole path.
    for (qsizetype i = 0; i < args.size() - (named ? 1 : 0); ++i) {
        if (!whole(args.at(i)))
            return QStringLiteral("“%1” isn't a whole path.").arg(args.at(i));
    }
    if (verb == QLatin1String("copy") || verb == QLatin1String("move")) {
        if (args.size() < 2)
            return bad;
        // Moving a system folder away takes it away just the same.
        for (qsizetype i = 1; verb == QLatin1String("move") && i < args.size(); ++i)
            if (const QString why = staysPut(args.at(i)); !why.isEmpty())
                return why;
        return transfer::run(args.mid(1), args.first(), verb == QLatin1String("move")).error;
    }
    if (verb == QLatin1String("folder"))
        return Fs().makeFolder(args.at(0), args.at(1));
    if (verb == QLatin1String("file"))
        return FileOps().newFile(args.at(0), args.at(1));
    if (verb == QLatin1String("rename"))
        return !staysPut(args.at(0)).isEmpty() ? QStringLiteral("“%1” is part of the system and keeps its name.").arg(args.at(0))
                                               : FileOps().rename(args.at(0), args.at(1));
    if (verb == QLatin1String("delete"))
        return remove(args);
    return bad;
}

QString helper()
{
    const QString bin = QCoreApplication::applicationDirPath();
    for (const QString &p : {bin + QStringLiteral("/../lib/uqportal/uqportal-admin"), bin + QStringLiteral("/uqportal-admin")}) {
        if (QFileInfo(p).isExecutable())
            return QFileInfo(p).canonicalFilePath();
    }
    return {};
}

} // namespace admin

Admin::Admin(QObject *parent)
    : QObject(parent)
    // A test runs the helper as itself: UQPORTAL_ADMIN_VIA="" (no more rights than it had).
    , m_via(qEnvironmentVariableIsSet("UQPORTAL_ADMIN_VIA") ? qEnvironmentVariable("UQPORTAL_ADMIN_VIA")
                                                           : QStringLiteral("pkexec"))
{
    m_available = !admin::helper().isEmpty() && (m_via.isEmpty() || !QStandardPaths::findExecutable(m_via).isEmpty());
}

void Admin::run(const QString &verb, const QStringList &args, const QString &folder)
{
    if (m_process) {
        emit finished(QStringLiteral("Still working as administrator. Wait for that to finish."), folder);
        return;
    }
    QStringList line{admin::helper(), verb};
    line += args;
    if (!m_via.isEmpty())
        line.prepend(m_via);
    m_process = new QProcess(this);
    emit workingChanged();
    const auto done = [this, folder](const QString &error) {
        m_process->deleteLater();
        m_process = nullptr;
        emit workingChanged();
        emit finished(error, folder);
    };
    connect(m_process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            done(QStringLiteral("Couldn't ask for administrator rights: pkexec (polkit) didn't start."));
    });
    connect(m_process, &QProcess::finished, this, [this, done](int code, QProcess::ExitStatus status) {
        // pkexec's own answers: 126 the question was closed, 127 the password wasn't accepted.
        if (status == QProcess::NormalExit && (code == 0 || (code == 126 && !m_via.isEmpty())))
            return done(QString());
        if (code == 127 && !m_via.isEmpty())
            return done(QStringLiteral("Not done: administrator rights weren't given."));
        const QStringList said = QString::fromUtf8(m_process->readAllStandardError()).trimmed().split(QLatin1Char('\n'));
        done(said.last().isEmpty() ? QStringLiteral("Couldn't do that as administrator.") : said.last());
    });
    m_process->start(line.first(), line.mid(1));
}

} // namespace uqportal
