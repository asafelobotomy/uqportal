// The UDisks2 names drives.cpp and drivetools.cpp both use, and a method call to it.
#pragma once

#include <QDBusMessage>
#include <QString>
#include <QVariantList>

namespace uqportal::udisks {

inline const QString kService = QStringLiteral("org.freedesktop.UDisks2");
inline const QString kRoot = QStringLiteral("/org/freedesktop/UDisks2");
inline const QString kManagerPath = QStringLiteral("/org/freedesktop/UDisks2/Manager");
inline const QString kObjects = QStringLiteral("org.freedesktop.DBus.ObjectManager");
inline const QString kManager = QStringLiteral("org.freedesktop.UDisks2.Manager");
inline const QString kBlock = QStringLiteral("org.freedesktop.UDisks2.Block");
inline const QString kFs = QStringLiteral("org.freedesktop.UDisks2.Filesystem");
inline const QString kCrypt = QStringLiteral("org.freedesktop.UDisks2.Encrypted");
inline const QString kDrive = QStringLiteral("org.freedesktop.UDisks2.Drive");

inline QDBusMessage call(const QString &path, const QString &iface, const QString &method, const QVariantList &args)
{
    QDBusMessage m = QDBusMessage::createMethodCall(kService, path, iface, method);
    m.setArguments(args);
    return m;
}

} // namespace uqportal::udisks
