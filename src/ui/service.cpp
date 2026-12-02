#include "service.h"

#include "apps.h"
#include "config.h"
#include "dialogs.h"
#include "request.h"

#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QFileInfo>
#include <QMimeDatabase>

namespace uqportal {

namespace {

const QString kFile = QStringLiteral("org.freedesktop.impl.portal.FileChooser");
const QString kApp = QStringLiteral("org.freedesktop.impl.portal.AppChooser");
const QString kRequest = QStringLiteral("org.freedesktop.impl.portal.Request");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

// The versions of the interfaces this backend speaks.
constexpr uint kFileVersion = 4;
constexpr uint kAppVersion = 2;

const char *kXml = R"(
  <interface name="org.freedesktop.impl.portal.FileChooser">
    <method name="OpenFile"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <method name="SaveFile"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <method name="SaveFiles"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <property name="version" type="u" access="read"/>
  </interface>
  <interface name="org.freedesktop.impl.portal.AppChooser">
    <method name="ChooseApplication"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <method name="UpdateChoices"><arg type="o" direction="in"/><arg type="as" direction="in"/></method>
    <property name="version" type="u" access="read"/>
  </interface>
)";

const char *kRequestXml = R"(
  <interface name="org.freedesktop.impl.portal.Request"><method name="Close"/></interface>
)";

QVariantMap reqToMap(const Request &r)
{
    static const char *kinds[] = {"open", "save", "savemany"};
    QVariantList filters;
    for (const Filter &f : r.filters)
        filters << QVariantMap{{QStringLiteral("name"), f.name}, {QStringLiteral("globs"), f.globs}};
    QVariantList choices;
    for (const DBusChoice &c : r.choices) {
        QVariantList opts;
        for (const DBusPair &o : c.options)
            opts << QVariantMap{{QStringLiteral("id"), o.first}, {QStringLiteral("label"), o.second}};
        choices << QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("label"), c.label},
                               {QStringLiteral("options"), opts}, {QStringLiteral("initial"), c.initial}};
    }
    const QVariantMap cfg = config::load();
    const apps::Entry app = r.appId.isEmpty() ? apps::Entry{} : apps::lookup(r.appId);
    return {{QStringLiteral("kind"), QString::fromLatin1(kinds[r.kind])},
            {QStringLiteral("title"), r.title},
            {QStringLiteral("acceptLabel"), r.acceptLabel},
            {QStringLiteral("multiple"), r.multiple},
            {QStringLiteral("directory"), r.directory},
            {QStringLiteral("filters"), filters},
            {QStringLiteral("currentFilter"), r.currentFilter},
            {QStringLiteral("choices"), choices},
            {QStringLiteral("currentName"), r.currentName},
            {QStringLiteral("files"), r.files},
            {QStringLiteral("startFolder"), config::startFolder(r.appId, r.currentFolder, cfg)},
            {QStringLiteral("appName"), app.name},
            {QStringLiteral("appIcon"), app.icon}};
}

QVariantList appMaps(const QStringList &ids)
{
    QVariantList out;
    for (const QString &id : ids)
        out << apps::toMap(apps::lookup(id));
    return out;
}

} // namespace

Service::Service(Dialogs *dialogs, QDBusConnection bus, QObject *parent)
    : QDBusVirtualObject(parent), m_dialogs(dialogs), m_bus(std::move(bus))
{
}

QString Service::introspect(const QString &path) const
{
    if (path == QLatin1String(objectPath))
        return QString::fromLatin1(kXml);
    if (m_requests.contains(path))
        return QString::fromLatin1(kRequestXml);
    return QString();
}

bool Service::handleMessage(const QDBusMessage &m, const QDBusConnection &)
{
    const QString iface = m.interface();
    const QString member = m.member();
    if (m.path() != QLatin1String(objectPath)) {
        if (iface == kRequest && member == QLatin1String("Close")) {
            closeRequest(m);
            return true;
        }
        return false;
    }
    if (iface == kFile && (member == QLatin1String("OpenFile") || member == QLatin1String("SaveFile") ||
                           member == QLatin1String("SaveFiles"))) {
        fileChooser(m);
        return true;
    }
    if (iface == kApp && member == QLatin1String("ChooseApplication")) {
        chooseApp(m);
        return true;
    }
    if (iface == kApp && member == QLatin1String("UpdateChoices")) {
        updateChoices(m);
        return true;
    }
    if (iface == kProps) {
        properties(m);
        return true;
    }
    return false;
}

void Service::track(const QString &handle, Ctl *ctl)
{
    m_requests.insert(handle, ctl);
    connect(ctl, &Ctl::finished, this, [this, handle] { m_requests.remove(handle); });
}

void Service::fileChooser(const QDBusMessage &m)
{
    const QVariantList a = m.arguments();
    if (a.size() != 5 || m.signature() != QLatin1String("osssa{sv}")) {
        m_bus.send(m.createErrorReply(QDBusError::InvalidArgs, QStringLiteral("expected (osssa{sv})")));
        return;
    }
    const QString handle = a[0].value<QDBusObjectPath>().path();
    const Request::Kind kind = m.member() == QLatin1String("OpenFile") ? Request::Open
                               : m.member() == QLatin1String("SaveFile") ? Request::Save : Request::SaveMany;
    const Request req = parseRequest(kind, a[1].toString(), a[2].toString(), a[3].toString(),
                                     vardict(a[4]));
    m.setDelayedReply(true);
    const QDBusMessage call = m;
    QDBusConnection bus = m_bus;
    auto answer = [req](const QVariantList &args) {
        QStringList paths = args.value(0).toStringList();
        if (req.kind == Request::SaveMany)
            paths = saveManyPaths(paths.value(0), req.files);
        DBusPairs choices;
        for (const QVariant &c : args.value(1).toList()) {
            const QVariantList p = c.toList();
            choices << DBusPair{p.value(0).toString(), p.value(1).toString()};
        }
        if (!paths.isEmpty()) {
            const QString first = paths.first();
            const bool folder = req.kind == Request::SaveMany || (req.directory && QFileInfo(first).isDir());
            config::rememberFolder(req.appId, folder ? (req.kind == Request::SaveMany ? QFileInfo(first).absolutePath() : first)
                                                     : QFileInfo(first).absolutePath());
        }
        return results(req, paths, choices, args.value(2, -1).toInt());
    };
    auto *ctl = new Ctl(reqToMap(req), answer, [call, bus](uint response, const QVariantMap &res) mutable {
        bus.send(call.createReply({response, res}));
    });
    track(handle, ctl);
    m_dialogs->open(QStringLiteral("FileDialog"), ctl, req.parentWindow);
}

void Service::chooseApp(const QDBusMessage &m)
{
    const QVariantList a = m.arguments();
    if (a.size() != 5 || m.signature() != QLatin1String("ossasa{sv}")) {
        m_bus.send(m.createErrorReply(QDBusError::InvalidArgs, QStringLiteral("expected (ossasa{sv})")));
        return;
    }
    const QString handle = a[0].value<QDBusObjectPath>().path();
    const QVariantMap o = vardict(a[4]);
    const QString contentType = o.value(QStringLiteral("content_type")).toString();
    const QString token = o.value(QStringLiteral("activation_token")).toString();
    const QString appId = a[1].toString();
    QVariantMap req{{QStringLiteral("kind"), QStringLiteral("app")},
                    {QStringLiteral("choices"), appMaps(a[3].toStringList())},
                    {QStringLiteral("lastChoice"), o.value(QStringLiteral("last_choice")).toString()},
                    {QStringLiteral("contentType"), contentType},
                    {QStringLiteral("contentLabel"), QMimeDatabase().mimeTypeForName(contentType).comment()},
                    {QStringLiteral("filename"), o.value(QStringLiteral("filename")).toString()},
                    {QStringLiteral("uri"), o.value(QStringLiteral("uri")).toString()},
                    {QStringLiteral("appName"), appId.isEmpty() ? QString() : apps::lookup(appId).name}};
    m.setDelayedReply(true);
    const QDBusMessage call = m;
    QDBusConnection bus = m_bus;
    auto answer = [token](const QVariantList &args) {
        QVariantMap r{{QStringLiteral("choice"), args.value(0).toString()}};
        if (!token.isEmpty())
            r.insert(QStringLiteral("activation_token"), token);
        return r;
    };
    auto *ctl = new Ctl(req, answer, [call, bus](uint response, const QVariantMap &res) mutable {
        bus.send(call.createReply({response, res}));
    });
    track(handle, ctl);
    m_dialogs->open(QStringLiteral("AppDialog"), ctl, a[2].toString());
}

void Service::updateChoices(const QDBusMessage &m)
{
    const QVariantList a = m.arguments();
    if (a.size() == 2) {
        const QPointer<Ctl> ctl = m_requests.value(a[0].value<QDBusObjectPath>().path());
        if (ctl)
            ctl->setChoices(appMaps(a[1].toStringList()));
    }
    m_bus.send(m.createReply());
}

void Service::closeRequest(const QDBusMessage &m)
{
    const QPointer<Ctl> ctl = m_requests.value(m.path());
    if (ctl)
        ctl->close();
    m_bus.send(m.createReply());
}

void Service::properties(const QDBusMessage &m)
{
    const QVariantList a = m.arguments();
    const QString iface = a.value(0).toString();
    const uint version = iface == kFile ? kFileVersion : iface == kApp ? kAppVersion : 0;
    if (m.member() == QLatin1String("GetAll")) {
        QVariantMap all;
        if (version)
            all.insert(QStringLiteral("version"), version);
        m_bus.send(m.createReply(QVariant::fromValue(all)));
    } else if (m.member() == QLatin1String("Get") && version && a.value(1).toString() == QLatin1String("version")) {
        m_bus.send(m.createReply(QVariant::fromValue(QDBusVariant(version))));
    } else {
        m_bus.send(m.createErrorReply(QDBusError::UnknownProperty, QStringLiteral("no such property")));
    }
}

} // namespace uqportal
