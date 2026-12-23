// "Send to" in the right-click menu: files go to the mail app as attachments of a new message,
// or to another of the person's devices over Tailscale's Taildrop (`tailscale file cp`).
// Nothing here blocks the window: the device list and a send run as child processes.
// UQPORTAL_TAILSCALE names another program, for tests. Qt Core only.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

namespace uqportal {

namespace sendto {

/// The devices files can be sent to, from `tailscale status --json`: the person's own other
/// devices that are online, by name: [{name, host, os, icon}]. `host` is what `file cp` takes.
QVariantList devices(const QByteArray &statusJson);

/// tailscale's words when a send fails, as a sentence about the device called `name`.
QString problem(const QString &tailscaleSaid, const QString &name);

} // namespace sendto

class Sender : public QObject {
    Q_OBJECT
    /// sendto::devices, after look(). Empty without Tailscale, or when it isn't connected.
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    /// Whether a mail app is set (x-scheme-handler/mailto).
    Q_PROPERTY(bool canEmail READ canEmail CONSTANT)

public:
    explicit Sender(QObject *parent = nullptr);

    QVariantList devices() const { return m_devices; }
    bool canEmail() const;
    /// Asks Tailscale which devices there are; cheap, and at most one asks at a time.
    Q_INVOKABLE void look();
    /// Opens a new message in the mail app with `paths` attached. False when no mail app
    /// is set or it didn't start.
    Q_INVOKABLE bool email(const QStringList &paths) const;
    /// Sends `paths` to the device `host` (called `name`); `sent` or `failed` follows.
    Q_INVOKABLE void taildrop(const QStringList &paths, const QString &host, const QString &name);

signals:
    void devicesChanged();
    void sent(const QString &text);
    void failed(const QString &text);

private:
    QString m_program;
    QVariantList m_devices;
    bool m_looking = false;
};

} // namespace uqportal
