// The portal backend on the session bus: org.freedesktop.impl.portal.desktop.uq at
// /org/freedesktop/portal/desktop, answering FileChooser (OpenFile, SaveFile, SaveFiles),
// AppChooser (ChooseApplication, UpdateChoices), Access (AccessDialog), Email (ComposeEmail),
// Account (GetUserInformation), DynamicLauncher (PrepareInstall, RequestInstallToken) and Print
// (PreparePrint, Print), with a
// Request object at each call's handle so the app can close it. Replies wait until the user
// answers the window. Each interface past the first two has its own service_<interface>.cpp.
#pragma once

#include "dialogs.h"
#include "printsettings.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QHash>
#include <QPointer>

namespace uqportal {

class Service : public QDBusVirtualObject {
    Q_OBJECT

public:
    static constexpr const char *busName = "org.freedesktop.impl.portal.desktop.uq";
    static constexpr const char *objectPath = "/org/freedesktop/portal/desktop";

    Service(Dialogs *dialogs, QDBusConnection bus, QObject *parent = nullptr);
    QString introspect(const QString &path) const override;
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override;

private:
    void fileChooser(const QDBusMessage &m);
    void chooseApp(const QDBusMessage &m);
    void updateChoices(const QDBusMessage &m);
    void accessDialog(const QDBusMessage &m);
    void composeEmail(const QDBusMessage &m);
    void getUserInformation(const QDBusMessage &m);
    void prepareInstall(const QDBusMessage &m);
    void requestInstallToken(const QDBusMessage &m);
    void preparePrint(const QDBusMessage &m);
    void print(const QDBusMessage &m);
    /// Lists the printers off this thread, then opens the print window for the request at `m`
    /// starting from `settings` and `pageSetup`; `done` gets its answer as the PreparePrint results.
    void printWindow(const QDBusMessage &m, const QString &title, const QVariantMap &settings,
                     const QVariantMap &pageSetup, const QVariantMap &options, Ctl::Done done);
    void closeRequest(const QDBusMessage &m);
    void properties(const QDBusMessage &m);
    void track(const QString &handle, Ctl *ctl);
    /// Sends InvalidArgs and returns true when `m`'s arguments aren't `signature`.
    bool badArgs(const QDBusMessage &m, const char *signature);
    /// Opens the `type` window for the request at `m`'s first argument (its handle); `m` is
    /// answered when the window is: (response, answer(window's args) or {}).
    void ask(const QDBusMessage &m, const QString &type, const QVariantMap &req, Ctl::Answer answer,
             const QString &parentWindow);
    Dialogs *m_dialogs;
    QDBusConnection m_bus;
    QHash<QString, QPointer<Ctl>> m_requests; // by handle
    printing::Tokens m_printTokens;
};

} // namespace uqportal
