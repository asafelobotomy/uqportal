// The network folders connected before, so they can be picked again instead of typed: the
// addresses, newest first, in $XDG_STATE_HOME/uqportal/servers (UQPORTAL_KEEPS names another
// folder, for tests). A password in an address is never kept. Qt Core only.
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

namespace uqportal::servers {

/// How many are kept.
inline constexpr int kMost = 12;

/// The address as it is kept: without a password, a trailing "/" or a default port; "" when
/// it isn't a network address.
QString tidy(const QString &address);
/// `list` with `address` first (once), at most kMost long.
QStringList with(const QStringList &list, const QString &address);
/// What a row says: "photos on nas" for smb://nas/photos, "srv/www on web (me)" for
/// sftp://me@web/srv/www, the computer alone when there is no folder.
QString label(const QString &address);
/// What its kind of connection is called: "SSH", "Windows share", "FTP", "WebDAV", "NFS".
QString kind(const QString &address);

QString statePath();
QStringList read();
/// Keeps `address` (tidied) as the newest. False when the file can't be written.
bool remember(const QString &address);
bool forget(const QString &address);
/// For QML: [{address, name, kind, icon}].
QVariantList rows(const QStringList &addresses);

} // namespace uqportal::servers
