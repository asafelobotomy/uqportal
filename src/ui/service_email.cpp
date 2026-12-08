#include "service.h"

#include "email.h"
#include "execline.h"
#include "mimeapps.h"
#include "request.h"

#include <QDir>

namespace uqportal {

void Service::composeEmail(const QDBusMessage &m)
{
    if (badArgs(m, "ossa{sv}"))
        return;
    const QVariantMap o = vardict(m.arguments()[3]);
    const QList<apps::Entry> mailers = mimeapps::appsFor(QStringLiteral("x-scheme-handler/mailto"));
    uint response = 2;
    if (mailers.isEmpty()) {
        qWarning("[UQPORTAL-004] no app is set to send email (x-scheme-handler/mailto)");
    } else {
        const apps::Entry &app = mailers.first();
        const QStringList cmd = email::command(app.id, app.exec, email::parse(o));
        // The mail app reads its activation token from its environment, which it inherits.
        const QString token = o.value(QStringLiteral("activation_token")).toString();
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        const bool ok = !cmd.isEmpty() && execline::start({cmd}, app.terminal, QDir::homePath());
        qunsetenv("XDG_ACTIVATION_TOKEN");
        if (ok)
            response = 0;
        else
            qWarning("[UQPORTAL-004] couldn't start %s to send email", qPrintable(app.id));
    }
    m_bus.send(m.createReply({response, QVariantMap()}));
}

} // namespace uqportal
