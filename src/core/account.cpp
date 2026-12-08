#include "account.h"

#include <QFileInfo>
#include <QUrl>

namespace uqportal::account {

namespace {

bool isPicture(const QString &path) { return !path.isEmpty() && QFileInfo(path).isFile(); }

} // namespace

User pick(const QVariantMap &accounts, const QString &login, const QString &gecos, const QString &home)
{
    User u;
    u.id = accounts.value(QStringLiteral("UserName")).toString();
    if (u.id.isEmpty())
        u.id = login;
    u.name = accounts.value(QStringLiteral("RealName")).toString().trimmed();
    if (u.name.isEmpty())
        u.name = gecos.section(QLatin1Char(','), 0, 0).trimmed();
    if (u.name.isEmpty())
        u.name = u.id;
    const QString icon = accounts.value(QStringLiteral("IconFile")).toString();
    const QString face = home + QStringLiteral("/.face");
    u.image = isPicture(icon) ? icon : isPicture(face) ? face : QString();
    return u;
}

QVariantMap results(const User &u, const QString &name, bool withImage)
{
    const QString n = name.trimmed();
    return {{QStringLiteral("id"), u.id},
            {QStringLiteral("name"), n.isEmpty() ? u.name : n},
            {QStringLiteral("image"),
             withImage && !u.image.isEmpty() ? QString::fromLatin1(QUrl::fromLocalFile(u.image).toEncoded()) : QString()}};
}

} // namespace uqportal::account
