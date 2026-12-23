// The drives UDisks2 knows (USB sticks, cards, other disks and partitions, encrypted ones):
// listed for the side list and kept current as they come and go, and mounted, unlocked,
// unmounted and ejected on request. Every call is asynchronous: a slow or dying drive never
// holds up a window. Without UDisks2 running `available` is false and the side list falls back
// to what is mounted under /run/media. Rename, Format and Check and repair are in drivetools.cpp.
// Qt Core and DBus only.
#pragma once

#include "drivelist.h"

#include <QDBusConnection>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <functional>

class QDBusPendingCall;

namespace uqportal {

class Drives : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    /// drivelist::rows.
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    /// The id of the drive being mounted, unlocked or ejected, or "".
    Q_PROPERTY(QString working READ working NOTIFY workingChanged)
    /// drivelist::formats, each with `available` and `needs` (the package that adds it).
    Q_PROPERTY(QVariantList formats READ formats NOTIFY toolsChanged)

public:
    /// `bus` is the system bus, except in tests.
    explicit Drives(QObject *parent = nullptr, const QDBusConnection &bus = QDBusConnection::systemBus());

    bool available() const { return m_available; }
    QVariantList list() const { return m_list; }
    QString working() const { return m_working; }
    QVariantList formats() const { return m_formats; }

    /// Mounts the drive; `mounted` carries where.
    Q_INVOKABLE void mount(const QString &id);
    /// Opens an encrypted drive with `passphrase`, then mounts what is inside.
    Q_INVOKABLE void unlock(const QString &id, const QString &passphrase);
    /// Unmounts it and, when it is a removable drive, makes it safe to pull out. `ejected` or
    /// `failed` follows.
    Q_INVOKABLE void eject(const QString &id);
    Q_INVOKABLE void refresh();
    /// Gives the drive a new name. A drive that must be unmounted for it is mounted again after.
    Q_INVOKABLE void rename(const QString &id, const QString &label);
    /// Erases the drive and makes a new, empty `type` filesystem called `label` on it, then
    /// mounts it. Whatever is mounted or unlocked on it is closed first.
    Q_INVOKABLE void format(const QString &id, const QString &type, const QString &label);
    /// Checks the drive's filesystem and fixes what its tools can (unmounted while it runs).
    Q_INVOKABLE void repair(const QString &id);
    /// Opens a disc image (.iso, .img) as a read-only drive: it joins the list and is mounted;
    /// `mounted` or `failed` follows. Eject takes it away again. `working` is its path meanwhile.
    Q_INVOKABLE void openImage(const QString &path);
    /// drivelist::labelProblem, for the name fields.
    Q_INVOKABLE QString labelProblem(const QString &type, const QString &label) const { return drivelist::labelProblem(type, label); }
    /// "" when this computer can check and repair `type` drives, else the package that adds it.
    Q_INVOKABLE QString repairNeeds(const QString &type) const { return m_repairNeeds.value(type, QStringLiteral("?")); }

signals:
    void changed();
    void workingChanged();
    void toolsChanged();
    /// Something done that is worth saying ("“STICK” is now exFAT."), or a read-only note.
    void said(const QString &id, const QString &text);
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
    void readTools();
    /// Mounts without first asking the list, which may be from before an unmount. `note` is said
    /// once it is open (opening a folder would hide anything said before).
    void mountNow(const QString &id, const QString &note = QString());
    void waitForImage(const QString &loop, const QString &name, int tries);
    /// Unmounts `id` when `need` and it is mounted, then runs `next(wasMounted)`.
    void unmountThen(const QString &id, bool need, const QString &doing, const std::function<void(bool)> &next);
    /// The drive's mount point is read-only though nobody asked: tell the person why.
    void noteReadOnly(const QString &id, const QString &path);

    QDBusConnection m_bus;
    bool m_available = false;
    QVariantList m_list;
    QList<drivelist::Block> m_blocks;
    QHash<QString, drivelist::Disk> m_disks;
    QString m_working;
    QTimer m_soon;
    QVariantList m_formats;
    QHash<QString, QString> m_repairNeeds;

private slots:
    void soon() { m_soon.start(); }
};

} // namespace uqportal
