// Network folders and phones, through gvfs (the service Nautilus and Thunar use): an address
// such as sftp://me@host/srv or smb://nas/photos is connected, and from then on is a plain
// folder (gvfs keeps them under $XDG_RUNTIME_DIR/gvfs) that the rest of uQportal reads like any other. The
// password and the "do you trust this computer" questions come here to be asked in our own
// window; a saved password lives in the keyring. Everything is asynchronous. Without gvfs
// installed `open` fails with a sentence that says so. Qt Core and GIO only.
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

typedef struct _GMountOperation GMountOperation;
typedef struct _GVolumeMonitor GVolumeMonitor;
typedef struct _GCancellable GCancellable;

namespace uqportal {

namespace network {

/// What was typed, as an address gvfs takes: "ssh://" becomes "sftp://", "\\nas\photos" and
/// "//nas/photos" become "smb://nas/photos". "" when it isn't a network address.
QString address(const QString &typed);

} // namespace network

class Network : public QObject {
    Q_OBJECT
    /// What is connected, and phones that could be: [{id, name, path, icon, section: "network",
    /// mounted, canEject}], for the side list.
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    /// The id (address) being connected, or "".
    Q_PROPERTY(QString working READ working NOTIFY workingChanged)
    /// The question waiting for answer(): {kind: "password", message, user, domain, needUser,
    /// needDomain, canSave} or {kind: "choice", message, choices: [text]}; empty when none.
    Q_PROPERTY(QVariantMap question READ question NOTIFY questionChanged)
    /// The folders connected before, newest first (servers.h): [{address, name, kind, icon}].
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    /// What the network announces, after lookNearby(): the same shape.
    Q_PROPERTY(QVariantList nearby READ nearby NOTIFY nearbyChanged)

public:
    explicit Network(QObject *parent = nullptr);
    ~Network() override;

    QVariantList list() const { return m_list; }
    QString working() const { return m_working; }
    QVariantMap question() const { return m_question; }
    QVariantList servers() const;
    QVariantList nearby() const { return m_nearby; }
    Q_INVOKABLE void forget(const QString &address);
    /// Asks gvfs what is on the network (network:///); `nearby` changes when it has answered.
    Q_INVOKABLE void lookNearby();
    void foundNearby(const QVariantList &found);

    /// Connects `address` (see network::address; or a row's id); `opened` carries the folder.
    Q_INVOKABLE void open(const QString &address);
    /// Answers `question`: {password, user, domain, save} or {choice: n}; an empty map cancels.
    Q_INVOKABLE void answer(const QVariantMap &with);
    Q_INVOKABLE void disconnect(const QString &id);
    Q_INVOKABLE QString addressOf(const QString &typed) const { return network::address(typed); }
    /// The connection `path` is in: {top: its folder, name}, or empty when it isn't in one.
    Q_INVOKABLE QVariantMap placeFor(const QString &path) const;

    // For the GIO callbacks.
    void asked(GMountOperation *op, const QVariantMap &question);
    void finished(const QString &address, const QString &path, const QString &error);
    void refresh();

signals:
    void changed();
    void workingChanged();
    void questionChanged();
    void serversChanged();
    void nearbyChanged();
    void opened(const QString &address, const QString &path);
    /// `error` is "" when the person cancelled a question: nothing to say.
    void failed(const QString &address, const QString &error);
    void disconnected(const QString &name);

private:
    void setWorking(const QString &id);

    GVolumeMonitor *m_monitor = nullptr;
    GMountOperation *m_op = nullptr; // the one that asked `question`
    GCancellable *m_cancel = nullptr;
    QVariantList m_list;
    QString m_working;
    QVariantMap m_question;
    QVariantList m_nearby;
    bool m_looking = false;
};

} // namespace uqportal
