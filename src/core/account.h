// Who the user is, for org.freedesktop.impl.portal.Account (GetUserInformation): an app asks for
// the name and picture, the window shows them and shares what the person agrees to. Pure: the
// facts come in from org.freedesktop.Accounts and the password database.
#pragma once

#include <QString>
#include <QVariantMap>

namespace uqportal::account {

struct User {
    QString id;    // the login name
    QString name;  // the real name, or the login name
    QString image; // an absolute path to the picture, or empty
};

/// The user from org.freedesktop.Accounts' User properties (UserName, RealName, IconFile; empty
/// when AccountsService isn't there), else the login, the first field of the GECOS `gecos`, and
/// ~/.face in `home`. Pictures that don't exist are left out.
User pick(const QVariantMap &accounts, const QString &login, const QString &gecos, const QString &home);

/// The results vardict: id, the name as the person left it (the real name when they emptied it)
/// and the picture's file:// URI when `withImage` (else "").
QVariantMap results(const User &u, const QString &name, bool withImage);

} // namespace uqportal::account
