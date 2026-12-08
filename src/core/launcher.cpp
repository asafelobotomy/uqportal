#include "launcher.h"

#include <QDBusMetaType>
#include <QDBusVariant>
#include <QStringList>

QDBusArgument &operator<<(QDBusArgument &a, const uqportal::launcher::Icon &i)
{
    a.beginStructure();
    a << i.kind << QDBusVariant(i.bytes);
    a.endStructure();
    return a;
}

const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::launcher::Icon &i)
{
    QDBusVariant data;
    a.beginStructure();
    a >> i.kind >> data;
    a.endStructure();
    i.bytes = data.variant().toByteArray();
    return a;
}

namespace uqportal::launcher {

namespace {

bool isBool(const QVariant &v) { return v.userType() == QMetaType::Bool; }

} // namespace

void registerDBusTypes() { qDBusRegisterMetaType<Icon>(); }

Icon iconIn(const QVariant &v)
{
    if (v.userType() == qMetaTypeId<QDBusVariant>())
        return iconIn(v.value<QDBusVariant>().variant());
    Icon i;
    if (v.userType() == qMetaTypeId<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        if (arg.currentSignature() == QLatin1String("(sv)"))
            arg >> i;
    } else if (v.userType() == qMetaTypeId<Icon>()) {
        i = v.value<Icon>();
    }
    if (i.kind != QLatin1String("bytes"))
        i.bytes.clear();
    return i;
}

Prepare parse(const QString &appId, const QString &name, const QVariant &iconV, const QVariantMap &o)
{
    Prepare p;
    p.appId = appId;
    p.name = name;
    p.icon = iconIn(iconV);
    const QVariant type = o.value(QStringLiteral("launcher_type"));
    if (type.userType() == QMetaType::UInt && (type.toUInt() == kApplication || type.toUInt() == kWebapp))
        p.type = type.toUInt();
    if (p.type == kWebapp && o.value(QStringLiteral("target")).userType() == QMetaType::QString)
        p.target = o.value(QStringLiteral("target")).toString();
    if (isBool(o.value(QStringLiteral("editable_name"))))
        p.editableName = o.value(QStringLiteral("editable_name")).toBool();
    if (isBool(o.value(QStringLiteral("modal"))))
        p.modal = o.value(QStringLiteral("modal")).toBool();
    return p;
}

QString previewUrl(const QByteArray &bytes)
{
    const char *mime = nullptr;
    if (bytes.startsWith("\x89PNG\r\n\x1a\n"))
        mime = "image/png";
    else if (bytes.startsWith("\xff\xd8\xff"))
        mime = "image/jpeg";
    else if (bytes.left(512).contains("<svg"))
        mime = "image/svg+xml";
    if (!mime)
        return QString();
    return QStringLiteral("data:%1;base64,%2").arg(QLatin1String(mime), QString::fromLatin1(bytes.toBase64()));
}

QVariantMap toMap(const Prepare &p)
{
    return {{QStringLiteral("kind"), QStringLiteral("launcher")},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("icon"), previewUrl(p.icon.bytes)},
            {QStringLiteral("webapp"), p.type == kWebapp},
            {QStringLiteral("target"), p.target},
            {QStringLiteral("editableName"), p.editableName},
            {QStringLiteral("modal"), p.modal}};
}

QVariantMap results(const Prepare &p, const QString &name)
{
    const QString n = name.trimmed();
    return {{QStringLiteral("name"), p.editableName && !n.isEmpty() ? n : p.name},
            {QStringLiteral("icon"), QVariant::fromValue(QDBusVariant(QVariant::fromValue(p.icon)))}};
}

uint tokenResponse(const QString &appId)
{
    static const QStringList managers = {QStringLiteral("org.gnome.Software"), QStringLiteral("org.gnome.Epiphany"),
                                         QStringLiteral("org.gnome.Epiphany.Devel"), QStringLiteral("org.gnome.Epiphany.Canary")};
    return managers.contains(appId) ? 0 : 2;
}

} // namespace uqportal::launcher
