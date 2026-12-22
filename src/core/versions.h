// Earlier versions of a file or folder, from the snapshots the computer already takes: snapper's
// (a `.snapshots` folder at the top of a Btrfs subvolume) and ZFS's (`.zfs/snapshot`). They are
// only read here; putting one back is an ordinary copy job (jobs.h), so it can be undone. Qt Core
// and Concurrent only.
#pragma once

#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <atomic>
#include <memory>

namespace uqportal {

namespace versions {

/// Where a drive keeps its snapshots: `folder` holds one folder per snapshot, and what was at
/// `top`/x is at `folder`/<name><inside>/x in each.
struct Store {
    QString folder;
    QString top;
    QString inside;      // "/snapshot" (snapper) or "" (ZFS)
    bool locked = false; // there, but only the administrator may look in it
};

struct Version {
    QString path;       // the thing as it was, in the snapshot
    QString snapshot;   // the snapshot's name ("142")
    QString note;       // what the snapshot was made for, when it says ("timeline", "pacman -Syu")
    QDateTime taken;    // when the snapshot was made; invalid when unknown
    QDateTime modified; // when the thing was last changed
    qint64 size = 0;    // of a file
    bool dir = false;
};

/// The store for `path`: looked for from its folder up to the top of its own drive or subvolume,
/// since a snapshot never holds what is on another one. An empty `folder` when there is none.
Store storeFor(const QString &path);

/// The earlier versions of `path`, newest first. A file's snapshots with the same content count
/// as one version (the newest), and the ones the same as the file now are left out; a folder has
/// one per snapshot. Stops soon after `stop` is set.
QList<Version> list(const QString &path, const Store &store, const std::atomic_bool &stop);

/// Where `path`, a path inside a snapshot, was; "" for any other path.
QString originalOf(const QString &path);

/// "report (20 Dec 2026 10.05).txt": the name a version is copied out under.
QString datedName(const QString &name, bool dir, const QDateTime &when);

} // namespace versions

class Versions : public QObject {
    Q_OBJECT
    /// What look() found: {path, done, state, store, rows}. `state` is "ok", "same" (snapshots,
    /// but nothing in them is different), "locked" (only the administrator may look) or "none" (the
    /// drive has no snapshots). A row: {path, snapshot, note, taken, modified, size, dir}, times in ms.
    Q_PROPERTY(QVariantMap found READ found NOTIFY foundChanged)

public:
    explicit Versions(QObject *parent = nullptr);
    ~Versions() override;
    QVariantMap found() const { return m_found; }

    /// Looks for earlier versions of `path` on another thread; `found` follows.
    Q_INVOKABLE void look(const QString &path);
    Q_INVOKABLE void stop();
    /// versions::originalOf.
    Q_INVOKABLE QString originalOf(const QString &path) const { return versions::originalOf(path); }
    /// versions::datedName, `ms` since 1970.
    Q_INVOKABLE QString datedName(const QString &name, bool dir, double ms) const;

signals:
    void foundChanged();

private:
    QVariantMap m_found;
    std::shared_ptr<std::atomic_bool> m_stop;
    int m_run = 0;
};

} // namespace uqportal
