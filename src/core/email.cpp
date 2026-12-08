#include "email.h"

#include "execline.h"

#include <QUrl>

namespace uqportal::email {

namespace {

QStringList strings(const QVariant &v)
{
    return v.userType() == QMetaType::QStringList ? v.toStringList() : QStringList();
}

QString string(const QVariant &v) { return v.userType() == QMetaType::QString ? v.toString() : QString(); }

QString localPath(const QString &s)
{
    if (s.startsWith(QLatin1Char('/')))
        return s;
    const QUrl u(s);
    return u.isLocalFile() ? u.toLocalFile() : QString();
}

QString encoded(const QString &s, const QByteArray &keep = {})
{
    return QString::fromLatin1(QUrl::toPercentEncoding(s, keep));
}

QString fileUri(const QString &path)
{
    // A comma would end the attachment in Thunderbird's list.
    return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()).replace(QLatin1Char(','), QLatin1String("%2C"));
}

/// Thunderbird's -compose value: field='value' pairs split at commas outside the quotes. A
/// single quote can't be written inside one, so it becomes a typographic one.
QString composeArg(const Message &m)
{
    QStringList parts;
    auto add = [&parts](const char *key, QString value) {
        if (!value.isEmpty())
            parts << QLatin1String(key) + QStringLiteral("='") + value.replace(QLatin1Char('\''), QChar(0x2019)) + QLatin1Char('\'');
    };
    add("to", m.to.join(QLatin1Char(',')));
    add("cc", m.cc.join(QLatin1Char(',')));
    add("bcc", m.bcc.join(QLatin1Char(',')));
    add("subject", m.subject);
    add("body", m.body);
    QStringList files;
    for (const QString &a : m.attachments)
        files << fileUri(a);
    add("attachment", files.join(QLatin1Char(',')));
    return parts.join(QLatin1Char(','));
}

bool isThunderbird(const QString &appId)
{
    const QString id = appId.toLower();
    return id.contains(QLatin1String("thunderbird")) || id.contains(QLatin1String("betterbird"));
}

} // namespace

Message parse(const QVariantMap &o)
{
    Message m;
    if (const QString a = string(o.value(QStringLiteral("address"))); !a.isEmpty())
        m.to << a;
    m.to << strings(o.value(QStringLiteral("addresses")));
    m.to.removeDuplicates();
    m.cc = strings(o.value(QStringLiteral("cc")));
    m.bcc = strings(o.value(QStringLiteral("bcc")));
    m.subject = string(o.value(QStringLiteral("subject")));
    m.body = string(o.value(QStringLiteral("body")));
    for (const QString &a : strings(o.value(QStringLiteral("attachments"))))
        if (const QString p = localPath(a); !p.isEmpty())
            m.attachments << p;
    return m;
}

QString mailto(const Message &m)
{
    QStringList to;
    for (const QString &a : m.to)
        to << encoded(a, "@");
    QStringList query;
    auto add = [&query](const char *key, const QString &value) {
        if (!value.isEmpty())
            query << QLatin1String(key) + QLatin1Char('=') + encoded(value, "@");
    };
    add("cc", m.cc.join(QLatin1Char(',')));
    add("bcc", m.bcc.join(QLatin1Char(',')));
    add("subject", m.subject);
    add("body", m.body);
    for (const QString &a : m.attachments)
        query << QStringLiteral("attach=") + encoded(QString::fromLatin1(QUrl::fromLocalFile(a).toEncoded()));
    QString uri = QStringLiteral("mailto:") + to.join(QLatin1Char(','));
    if (!query.isEmpty())
        uri += QLatin1Char('?') + query.join(QLatin1Char('&'));
    return uri;
}

QStringList command(const QString &appId, const QString &exec, const Message &m)
{
    const QStringList args = execline::split(exec);
    if (args.isEmpty())
        return {};
    const bool tb = isThunderbird(appId);
    const QStringList with = tb ? QStringList{QStringLiteral("-compose"), composeArg(m)} : QStringList{mailto(m)};
    QStringList out;
    bool placed = false;
    for (const QString &a : args) {
        // Flatpak's file forwarding (@@u %u @@) only passes files; -compose isn't one.
        if (tb && (a == QLatin1String("@@u") || a == QLatin1String("@@")))
            continue;
        if (a == QLatin1String("%u") || a == QLatin1String("%U") || a == QLatin1String("%f") || a == QLatin1String("%F")) {
            if (!placed)
                out << with;
            placed = true;
            continue;
        }
        // The other field codes (%i %c %k) say nothing a compose window needs.
        if (a.size() == 2 && a.startsWith(QLatin1Char('%')) && a != QLatin1String("%%"))
            continue;
        out << QString(a).replace(QLatin1String("%%"), QLatin1String("%"));
    }
    if (!placed)
        out << with;
    return out;
}

} // namespace uqportal::email
