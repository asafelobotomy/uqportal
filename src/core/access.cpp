#include "access.h"

namespace uqportal::access {

namespace {

QString text(const QVariantMap &o, const char *key)
{
    const QVariant v = o.value(QLatin1String(key));
    return v.userType() == QMetaType::QString ? v.toString() : QString();
}

} // namespace

Question parse(const QString &appId, const QString &title, const QString &subtitle,
               const QString &body, const QVariantMap &o)
{
    Question q;
    q.appId = appId;
    q.title = title;
    q.subtitle = subtitle;
    q.body = body;
    q.icon = text(o, "icon");
    if (const QString g = text(o, "grant_label"); !g.isEmpty())
        q.grantLabel = g;
    if (const QString d = text(o, "deny_label"); !d.isEmpty())
        q.denyLabel = d;
    if (o.value(QStringLiteral("modal")).userType() == QMetaType::Bool)
        q.modal = o.value(QStringLiteral("modal")).toBool();
    q.choices = choicesIn(o.value(QStringLiteral("choices")));
    return q;
}

QVariantMap toMap(const Question &q)
{
    return {{QStringLiteral("kind"), QStringLiteral("access")},
            {QStringLiteral("appId"), q.appId},
            {QStringLiteral("title"), q.title},
            {QStringLiteral("subtitle"), q.subtitle},
            {QStringLiteral("body"), q.body},
            {QStringLiteral("icon"), q.icon},
            {QStringLiteral("grantLabel"), q.grantLabel},
            {QStringLiteral("denyLabel"), q.denyLabel},
            {QStringLiteral("modal"), q.modal},
            {QStringLiteral("choices"), choiceMaps(q.choices)}};
}

QVariantMap results(const Question &q, const DBusPairs &answers)
{
    if (q.choices.isEmpty())
        return {};
    DBusPairs known;
    for (const DBusPair &a : answers)
        for (const DBusChoice &c : q.choices)
            if (c.id == a.first)
                known << a;
    return {{QStringLiteral("choices"), QVariant::fromValue(known)}};
}

} // namespace uqportal::access
