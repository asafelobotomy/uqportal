// The drives in the side list, worked out from what UDisks2 says about block devices: which
// ones to show (not the system's own partitions), what to call them, and what can be done with
// each (open, mount, unlock, eject). Plain data in and out, so the tests need no D-Bus
// (drives.h talks to UDisks2). Qt Core only.
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace uqportal::drivelist {

/// A block device (org.freedesktop.UDisks2.Block and what else is on its object).
struct Block {
    QString path;        // the object path: its id
    QString label;       // IdLabel
    QString usage;       // IdUsage: "filesystem", "crypto", "other" (swap), …
    QString type;        // IdType: "ext4", "vfat", "crypto_LUKS", …
    quint64 size = 0;
    bool ignore = false; // HintIgnore
    bool system = false; // HintSystem
    QString drive;       // the Drive object it is on, or "/"
    QString backing;     // CryptoBackingDevice: the locked device this one is the inside of, or "/"
    bool filesystem = false; // has the Filesystem interface
    bool encrypted = false;  // has the Encrypted interface
    QStringList mounts;  // Filesystem.MountPoints
};

/// The disk a block is on (org.freedesktop.UDisks2.Drive).
struct Disk {
    bool removable = false; // Removable or MediaRemovable
    bool ejectable = false;
    bool canPowerOff = false;
    QString bus; // ConnectionBus: "usb", "sdio", ""
    QString name; // "Vendor Model"
};

/// The rows for the side list, removable drives first, then by name:
/// {id, name, path ("" until mounted), icon, section: "drives", mounted, locked, canEject,
/// detail ("32 GB, ext4")}.
QVariantList rows(const QList<Block> &blocks, const QHash<QString, Disk> &disks);

/// 31914983424 → "32 GB" (drive makers' decimal units, as printed on the drive).
QString sizeText(quint64 bytes);

/// A UDisks2 error as a sentence about the drive called `name`.
QString errorText(const QString &dbusError, const QString &message, const QString &name, const QString &doing);

} // namespace uqportal::drivelist
