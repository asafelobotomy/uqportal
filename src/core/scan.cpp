#include "scan.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

namespace uqportal {

namespace scan {

State parse(const QByteArray &json)
{
    State s;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    if (!o.value(QLatin1String("ok")).toBool())
        return s;
    s.known = true;
    s.watched = o.value(QLatin1String("watched")).toBool();
    const QJsonObject last = o.value(QLatin1String("last_scan")).toObject();
    s.lastScan = QDateTime::fromString(last.value(QLatin1String("finished_at")).toString(), Qt::ISODate);
    s.lastClean = last.value(QLatin1String("clean")).toBool();
    for (const QJsonValue &v : o.value(QLatin1String("flagged")).toArray()) {
        const QJsonObject f = v.toObject();
        const QString path = f.value(QLatin1String("path")).toString();
        if (path.startsWith(QLatin1Char('/')))
            s.flagged.insert(path, f.value(QLatin1String("threat")).toString());
    }
    return s;
}

QString summary(const State &s, const QDateTime &now)
{
    if (!s.known)
        return QString();
    QString text;
    if (!s.lastScan.isValid()) {
        text = QStringLiteral("Never scanned by oysterAV");
    } else {
        const bool today = s.lastScan.date() == now.date();
        const QLocale c = QLocale::c();
        const QString when = today ? QStringLiteral("today at ") + c.toString(s.lastScan.time(), QStringLiteral("HH:mm"))
                                   : c.toString(s.lastScan.date(), QStringLiteral("d MMM"));
        text = QStringLiteral("Scanned %1, %2").arg(when, s.lastClean ? QStringLiteral("clean") : QStringLiteral("with findings"));
    }
    return s.watched ? QStringLiteral("Watched by oysterAV · ") + text : text;
}

} // namespace scan

Scan::Scan(QObject *parent) : QObject(parent)
{
    // A test puts its own program here; "" there means "not installed".
    m_program = qEnvironmentVariableIsSet("UQPORTAL_OYST") ? qEnvironmentVariable("UQPORTAL_OYST")
                                                          : QStandardPaths::findExecutable(QStringLiteral("oyst-cli"));
}

void Scan::look(const QString &folder)
{
    if (m_program.isEmpty() || !folder.startsWith(QLatin1Char('/')) || m_asking.value(folder))
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto it = m_states.constFind(folder);
    if (it != m_states.constEnd() && now - it->asked < 30000)
        return;
    m_asking.insert(folder, true);
    auto *p = new QProcess(this);
    p->setProcessChannelMode(QProcess::SeparateChannels);
    // Python takes a moment to start; a hung one is ended.
    QTimer::singleShot(15000, p, [p] { p->kill(); });
    const auto done = [this, p, folder, now] {
        if (!m_asking.remove(folder))
            return;
        scan::State s = scan::parse(p->readAllStandardOutput());
        s.asked = now;
        m_states.insert(folder, s);
        p->deleteLater();
        ++m_revision;
        emit changed();
    };
    connect(p, &QProcess::finished, this, done);
    connect(p, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            done();
    });
    p->start(m_program, {QStringLiteral("status"), QStringLiteral("folder"), folder, QStringLiteral("--json")});
}

QString Scan::threat(const QString &path) const
{
    const QString below = path + QLatin1Char('/');
    for (const scan::State &s : m_states) {
        const auto hit = s.flagged.constFind(path);
        if (hit != s.flagged.constEnd())
            return hit.value().isEmpty() ? QStringLiteral("a threat") : hit.value();
        for (auto f = s.flagged.constBegin(); f != s.flagged.constEnd(); ++f) {
            if (f.key().startsWith(below))
                return QStringLiteral("something inside");
        }
    }
    return QString();
}

int Scan::flaggedIn(const QString &folder) const { return m_states.value(folder).flagged.size(); }

QString Scan::summary(const QString &folder) const
{
    return scan::summary(m_states.value(folder), QDateTime::currentDateTime());
}

} // namespace uqportal
