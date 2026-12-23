#include "sendto.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>
#include <algorithm>

#include "email.h"
#include "execline.h"
#include "mimeapps.h"

namespace uqportal {

namespace sendto {

QVariantList devices(const QByteArray &statusJson)
{
    const QJsonObject root = QJsonDocument::fromJson(statusJson).object();
    if (root.value(QLatin1String("BackendState")).toString() != QLatin1String("Running"))
        return {};
    const qint64 me = root.value(QLatin1String("Self")).toObject().value(QLatin1String("UserID")).toInteger();
    QList<QVariantMap> out;
    const QJsonObject peers = root.value(QLatin1String("Peer")).toObject();
    for (const QJsonValue &v : peers) {
        const QJsonObject p = v.toObject();
        // Taildrop goes between one person's own devices; a tagged or shared one can't take files.
        if (!p.value(QLatin1String("Online")).toBool() || p.value(QLatin1String("UserID")).toInteger() != me
            || p.contains(QLatin1String("Tags")) || p.value(QLatin1String("ShareeNode")).toBool())
            continue;
        const QString ip = p.value(QLatin1String("TailscaleIPs")).toArray().at(0).toString();
        const QString dns = p.value(QLatin1String("DNSName")).toString().section(QLatin1Char('.'), 0, 0);
        QString name = !dns.isEmpty() ? dns : p.value(QLatin1String("HostName")).toString();
        if (ip.isEmpty() || name.isEmpty())
            continue;
        const QString os = p.value(QLatin1String("OS")).toString();
        const bool phone = os == QLatin1String("iOS") || os == QLatin1String("android");
        out << QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("host"), ip}, {QStringLiteral("os"), os},
                           {QStringLiteral("icon"), phone ? QStringLiteral("phone") : QStringLiteral("computer")}};
    }
    std::sort(out.begin(), out.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("name")).toString().localeAwareCompare(b.value(QStringLiteral("name")).toString()) < 0;
    });
    QVariantList list;
    for (const QVariantMap &m : std::as_const(out))
        list << m;
    return list;
}

QString problem(const QString &tailscaleSaid, const QString &name)
{
    const QString said = tailscaleSaid.trimmed();
    if (said.contains(QLatin1String("Access denied"), Qt::CaseInsensitive) || said.contains(QLatin1String("operator"), Qt::CaseInsensitive))
        return QStringLiteral("Tailscale doesn't let this account send files yet. Open scale_tail once, which sets that up.");
    if (said.contains(QLatin1String("offline"), Qt::CaseInsensitive) || said.contains(QLatin1String("no route"), Qt::CaseInsensitive))
        return QStringLiteral("“%1” isn't reachable right now.").arg(name);
    const QString last = said.section(QLatin1Char('\n'), -1).left(200);
    return last.isEmpty() ? QStringLiteral("Sending to “%1” didn't work.").arg(name)
                          : QStringLiteral("Sending to “%1” didn't work: %2").arg(name, last);
}

} // namespace sendto

Sender::Sender(QObject *parent) : QObject(parent)
{
    const QString env = qEnvironmentVariable("UQPORTAL_TAILSCALE");
    m_program = qEnvironmentVariableIsSet("UQPORTAL_TAILSCALE") ? env : QStandardPaths::findExecutable(QStringLiteral("tailscale"));
}

bool Sender::canEmail() const
{
    return !mimeapps::appsFor(QStringLiteral("x-scheme-handler/mailto")).isEmpty();
}

void Sender::look()
{
    if (m_program.isEmpty() || m_looking)
        return;
    m_looking = true;
    auto *p = new QProcess(this);
    auto done = [this, p](bool ok) {
        m_looking = false;
        const QVariantList found = ok ? sendto::devices(p->readAllStandardOutput()) : QVariantList();
        p->deleteLater();
        if (found != m_devices) {
            m_devices = found;
            emit devicesChanged();
        }
    };
    connect(p, &QProcess::finished, this, [done](int code, QProcess::ExitStatus how) { done(how == QProcess::NormalExit && code == 0); });
    connect(p, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            done(false);
    });
    QTimer::singleShot(4000, p, [p] { p->kill(); });
    p->start(m_program, {QStringLiteral("status"), QStringLiteral("--json")});
}

bool Sender::email(const QStringList &paths) const
{
    const QList<apps::Entry> mailers = mimeapps::appsFor(QStringLiteral("x-scheme-handler/mailto"));
    if (mailers.isEmpty() || paths.isEmpty())
        return false;
    email::Message m;
    m.attachments = paths;
    m.subject = paths.size() == 1 ? QFileInfo(paths.first()).fileName() : QString();
    const QStringList cmd = email::command(mailers.first().id, mailers.first().exec, m);
    return !cmd.isEmpty() && execline::start({cmd}, mailers.first().terminal, QDir::homePath(), {});
}

void Sender::taildrop(const QStringList &paths, const QString &host, const QString &name)
{
    if (m_program.isEmpty() || paths.isEmpty() || host.isEmpty()) {
        emit failed(QStringLiteral("Tailscale isn't installed, so nothing was sent."));
        return;
    }
    auto *p = new QProcess(this);
    const int count = paths.size();
    const QString what = count == 1 ? QStringLiteral("“%1”").arg(QFileInfo(paths.first()).fileName()) : QStringLiteral("%1 files").arg(count);
    connect(p, &QProcess::finished, this, [this, p, name, what](int code, QProcess::ExitStatus how) {
        p->deleteLater();
        if (how == QProcess::NormalExit && code == 0)
            emit sent(QStringLiteral("Sent %1 to “%2”.").arg(what, name));
        else
            emit failed(sendto::problem(QString::fromUtf8(p->readAllStandardError()), name));
    });
    connect(p, &QProcess::errorOccurred, this, [this, p, name](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        emit failed(sendto::problem(QString(), name));
    });
    // "--" keeps a file called "-x" a file; the target is "device:".
    QStringList args{QStringLiteral("file"), QStringLiteral("cp"), QStringLiteral("--")};
    args << paths << host + QLatin1Char(':');
    p->start(m_program, args);
}

} // namespace uqportal
