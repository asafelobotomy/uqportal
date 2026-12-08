#include "service.h"

#include "access.h"
#include "apps.h"

namespace uqportal {

void Service::accessDialog(const QDBusMessage &m)
{
    if (badArgs(m, "osssssa{sv}"))
        return;
    const QVariantList a = m.arguments();
    const access::Question q =
        access::parse(a[1].toString(), a[3].toString(), a[4].toString(), a[5].toString(), vardict(a[6]));
    QVariantMap req = access::toMap(q);
    if (!q.appId.isEmpty()) {
        const apps::Entry app = apps::lookup(q.appId);
        req.insert(QStringLiteral("appName"), app.name);
        req.insert(QStringLiteral("appIcon"), app.icon);
    }
    auto answer = [q](const QVariantList &args) { return access::results(q, choicePairs(args.value(0).toList())); };
    ask(m, QStringLiteral("AccessDialog"), req, answer, a[2].toString());
}

} // namespace uqportal
