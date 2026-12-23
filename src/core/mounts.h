// What is mounted where, read from /proc/self/mountinfo (which never blocks), so the dialog can
// tell a network folder from a local one before it touches it. A stat on a network mount whose
// server has gone (VPN off, Wi-Fi changed) can hang for minutes; KDE's and GTK's pickers freeze
// on exactly that (KDE bugs 519205, 363185). Qt Core only.
#pragma once

#include <QList>
#include <QString>

namespace uqportal::mounts {

struct Mount {
    QString point; // "/mnt/nas"
    QString type;  // "nfs4", "fuse.sshfs", "ext4"
    bool readOnly = false; // mounted read-only, or the filesystem itself went read-only
    QString source; // "/dev/sdb1", "/dev/mapper/luks-…", "server:/share"
};

/// The mounts in mountinfo text (proc(5)): mount point, filesystem type and whether it is
/// read-only (the mount's options or the filesystem's own), octal escapes such as "\040" decoded.
QList<Mount> parse(const QString &mountinfo);

/// Whether a filesystem type reaches over the network (NFS, SMB, sshfs, rclone, kio-fuse, …)
/// or mounts on first touch (autofs), either of which can keep a stat waiting.
bool isSlowType(const QString &type);

/// The type of the mount `path` is on, from `table` (the longest mount point that holds it).
QString typeOf(const QString &path, const QList<Mount> &table);

/// Whether `path` is on a network or automounted filesystem, by this process's mount table.
bool isSlow(const QString &path);
/// Where network and automount filesystems are mounted now (one read of the mount table).
QStringList slowPoints();

/// The mount `path` is on, from `table` (the longest mount point that holds it); {} for none.
Mount of(const QString &path, const QList<Mount> &table);

/// Whether what is on `path`'s drive should leave no trace on `home`'s drive: `path` is on a
/// different mount that is a drive plugged in (mounted under /run/media or /media) or opened
/// from an encrypted one (a device-mapper source such as /dev/mapper/luks-…). Thumbnails of its
/// files are then kept in memory only, so they don't outlive the drive being locked or pulled out.
bool leavesNoTrace(const QString &path, const QString &home, const QList<Mount> &table);
/// The same, by this process's mount table.
bool leavesNoTrace(const QString &path, const QString &home);

/// A look at a path that may not answer: `answered` is false when it took longer than allowed.
struct Probe {
    bool answered = false;
    bool exists = false;
    bool dir = false;
    bool writable = false;
};

/// Looks at `path`, waiting at most `ms` when it is on a slow filesystem. Local paths are looked
/// at directly (and always answer).
Probe probe(const QString &path, int ms);

/// Whether `path` is a folder, waiting at most `ms` when it is on a slow filesystem (then a
/// folder that doesn't answer in time counts as not there). Local paths are checked directly.
bool isDirWithin(const QString &path, int ms);

} // namespace uqportal::mounts
