// The portal backend on the session bus: org.freedesktop.impl.portal.desktop.uq at
// /org/freedesktop/portal/desktop, answering FileChooser (OpenFile, SaveFile, SaveFiles) and
// AppChooser (ChooseApplication, UpdateChoices), with a Request object at each call's handle so
// the app can close it. Replies wait until the user answers the window.
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QHash>
#include <QPointer>

namespace uqportal {

class Ctl;
class Dialogs;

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
    void closeRequest(const QDBusMessage &m);
    void properties(const QDBusMessage &m);
    void track(const QString &handle, Ctl *ctl);
    Dialogs *m_dialogs;
    QDBusConnection m_bus;
    QHash<QString, QPointer<Ctl>> m_requests; // by handle
};

} // namespace uqportal
