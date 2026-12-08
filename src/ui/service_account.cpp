#include "service.h"

#include "account.h"
#include "apps.h"
#include "request.h"

#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QUrl>

#include <pwd.h>
#include <unistd.h>

#include <functional>

namespace uqportal {

namespace {

const QString kAccounts = QStringLiteral("org.freedesktop.Accounts");

/// AccountsService's properties for this user, or {} when it isn't there; `then` runs either way.
void readAccounts(QObject *context, std::function<void(const QVariantMap &)> then)
{
    QDBusConnection system = QDBusConnection::systemBus();
    if (!system.isConnected()) {
        then({});
        return;
    }
    QDBusMessage find = QDBusMessage::createMethodCall(kAccounts, QStringLiteral("/org/freedesktop/Accounts"), kAccounts,
                                                       QStringLiteral("FindUserById"));
    find << qlonglong(::getuid());
    auto *w = new QDBusPendingCallWatcher(system.asyncCall(find, 5000), context);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, context, [system, context, then](QDBusPendingCallWatcher *w) mutable {
        w->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> path = *w;
        if (path.isError()) {
            then({});
            return;
        }
        QDBusMessage get = QDBusMessage::createMethodCall(kAccounts, path.value().path(),
                                                          QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("GetAll"));
        get << QStringLiteral("org.freedesktop.Accounts.User");
        auto *w2 = new QDBusPendingCallWatcher(system.asyncCall(get, 5000), context);
        QObject::connect(w2, &QDBusPendingCallWatcher::finished, context, [then](QDBusPendingCallWatcher *w2) {
            w2->deleteLater();
            const QDBusPendingReply<QVariantMap> props = *w2;
            then(props.isError() ? QVariantMap() : props.value());
        });
    });
}

} // namespace

void Service::getUserInformation(const QDBusMessage &m)
{
    if (badArgs(m, "ossa{sv}"))
        return;
    m.setDelayedReply(true);
    const QVariantList a = m.arguments();
    const QString appId = a[1].toString();
    const QString window = a[2].toString();
    const QString reason = vardict(a[3]).value(QStringLiteral("reason")).toString();
    readAccounts(this, [this, m, appId, window, reason](const QVariantMap &props) {
        const passwd *pw = ::getpwuid(::getuid());
        const account::User u = account::pick(props, pw ? QString::fromLocal8Bit(pw->pw_name) : QString(),
                                              pw ? QString::fromLocal8Bit(pw->pw_gecos) : QString(), QDir::homePath());
        const apps::Entry app = appId.isEmpty() ? apps::Entry{} : apps::lookup(appId);
        const QVariantMap req{{QStringLiteral("kind"), QStringLiteral("account")},
                              {QStringLiteral("appName"), app.name},
                              {QStringLiteral("appIcon"), app.icon},
                              {QStringLiteral("reason"), reason},
                              {QStringLiteral("id"), u.id},
                              {QStringLiteral("name"), u.name},
                              {QStringLiteral("image"), u.image.isEmpty() ? QString() : QUrl::fromLocalFile(u.image).toString()}};
        auto answer = [u](const QVariantList &args) {
            return account::results(u, args.value(0).toString(), args.value(1).toBool());
        };
        ask(m, QStringLiteral("AccountDialog"), req, answer, window);
    });
}

} // namespace uqportal
