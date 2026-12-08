#include "service.h"

#include "apps.h"
#include "launcher.h"
#include "request.h"

namespace uqportal {

void Service::prepareInstall(const QDBusMessage &m)
{
    if (badArgs(m, "osssva{sv}"))
        return;
    const QVariantList a = m.arguments();
    const launcher::Prepare p = launcher::parse(a[1].toString(), a[3].toString(), a[4], vardict(a[5]));
    QVariantMap req = launcher::toMap(p);
    if (!p.appId.isEmpty())
        req.insert(QStringLiteral("appName"), apps::lookup(p.appId).name);
    auto answer = [p](const QVariantList &args) { return launcher::results(p, args.value(0).toString()); };
    ask(m, QStringLiteral("LauncherDialog"), req, answer, a[2].toString());
}

void Service::requestInstallToken(const QDBusMessage &m)
{
    if (badArgs(m, "sa{sv}"))
        return;
    m_bus.send(m.createReply(QVariant::fromValue(launcher::tokenResponse(m.arguments()[0].toString()))));
}

} // namespace uqportal
