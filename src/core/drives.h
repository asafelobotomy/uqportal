// The drives UDisks2 knows (USB sticks, cards, other disks and partitions, encrypted ones):
// listed for the side list and kept current as they come and go, and mounted, unlocked,
// unmounted and ejected on request. Every call is asynchronous: a slow or dying drive never
// holds up a window. Without UDisks2 running `available` is false and the side list falls back
// to what is mounted under /run/media. Qt Core and DBus only.
#pragma once

#include "drivelist.h"

#include <QDBusConnection>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class QDBusPendingCall;

namespace uqportal {

class Drives : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// drivelist::rows.
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    /// The id of the drive being mounted, unlocked or ejected, or "".
    Q_PROPERTY(QString working READ working NOTIFY workingChanged)

public:
    /// `bus` is the system bus, except in tests.
    explicit Drives(QObject *parent = nullptr, const QDBusConnection &bus = QDBusConnection::systemBus());

    bool available() const { return m_available; }
    QVariantList list() const { return m_list; }
    QString working() const { return m_working; }

    /// Mounts the drive; `mounted` carries where.
    Q_INVOKABLE void mount(const QString &id);
    /// Opens an encrypted drive with `passphrase`, then mounts what is inside.
    Q_INVOKABLE void unlock(const QString &id, const QString &passphrase);
    /// Unmounts it and, when it is a removable drive, makes it safe to pull out. `ejected` or
    /// `failed` follows.
    Q_INVOKABLE void eject(const QString &id);
    Q_INVOKABLE void refresh();

signals:
    void changed();
    void workingChanged();
    void mounted(const QString &id, const QString &path);
    /// `safe` when the drive can be pulled out now.
    void ejected(const QString &name, bool safe);
    /// "" when the person dismissed the password prompt: nothing to say.
    void failed(const QString &id, const QString &error);

private:
    QVariantMap row(const QString &id) const;
    void setWorking(const QString &id);
    void fail(const QString &id, const QString &doing, const QDBusPendingCall &call);
    void lockOrOff(const QString &id, const QString &name);

    QDBusConnection m_bus;
    bool m_available = false;
    QVariantList m_list;
    QList<drivelist::Block> m_blocks;
    QHash<QString, drivelist::Disk> m_disks;
    QString m_working;
    QTimer m_soon;

private slots:
    void soon() { m_soon.start(); }
};

} // namespace uqportal
