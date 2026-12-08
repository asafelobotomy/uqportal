// "Install as an app" from org.freedesktop.impl.portal.DynamicLauncher: PrepareInstall asks the
// person to confirm a launcher's name and icon; RequestInstallToken says which apps may install
// without asking. xdg-desktop-portal itself writes and removes the .desktop files (Install,
// Uninstall); the backend never touches them. Pure: the request read, the icon's preview, the
// token policy and the results.
#pragma once

#include <QByteArray>
#include <QDBusArgument>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

namespace uqportal::launcher {

/// The launcher types this backend can confirm (SupportedLauncherTypes): Application and Webapp.
inline constexpr uint kApplication = 1;
inline constexpr uint kWebapp = 2;
inline constexpr uint kSupportedTypes = kApplication | kWebapp;

/// A serialized GBytesIcon as g_icon_serialize() makes it: ("bytes", <ay>).
struct Icon {
    QString kind;
    QByteArray bytes;
};

struct Prepare {
    QString appId;
    QString name;
    Icon icon;
    uint type = kApplication;
    QString target; // Webapp: the address
    bool editableName = true;
    bool modal = true;
};

/// Registers Icon with QtDBus. Call once before the first message.
void registerDBusTypes();

/// The icon in PrepareInstall's icon_v: an Icon, a QDBusArgument holding (sv) off the bus, or
/// either inside a QDBusVariant. Empty bytes when it is anything else.
Icon iconIn(const QVariant &v);

/// Reads PrepareInstall's arguments. Wrongly typed options are ignored.
Prepare parse(const QString &appId, const QString &name, const QVariant &iconV, const QVariantMap &options);

/// The icon as a data: URL the window can show (PNG, JPEG or SVG, as xdg-desktop-portal allows);
/// empty for anything else.
QString previewUrl(const QByteArray &bytes);

/// What the window reads as `ctl.req`.
QVariantMap toMap(const Prepare &p);

/// The results vardict: the name as the person left it (the offered one when it can't be
/// edited or was emptied) and the icon unchanged, as a variant.
QVariantMap results(const Prepare &p, const QString &name);

/// RequestInstallToken's answer for `appId`: 0 (may install without asking) only for the apps
/// whose own window already asks about each launcher, GNOME Software and GNOME Web (Epiphany);
/// 2 for every other app, which must ask through PrepareInstall.
uint tokenResponse(const QString &appId);

} // namespace uqportal::launcher

Q_DECLARE_METATYPE(uqportal::launcher::Icon)

QDBusArgument &operator<<(QDBusArgument &a, const uqportal::launcher::Icon &i);
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::launcher::Icon &i);
