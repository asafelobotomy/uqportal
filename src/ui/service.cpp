#include "service.h"

#include "apps.h"
#include "config.h"
#include "dialogs.h"
#include "launcher.h"
#include "request.h"

#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QFileInfo>
#include <QMimeDatabase>

namespace uqportal {

namespace {

const QString kFile = QStringLiteral("org.freedesktop.impl.portal.FileChooser");
const QString kApp = QStringLiteral("org.freedesktop.impl.portal.AppChooser");
const QString kAccess = QStringLiteral("org.freedesktop.impl.portal.Access");
const QString kEmail = QStringLiteral("org.freedesktop.impl.portal.Email");
const QString kAccount = QStringLiteral("org.freedesktop.impl.portal.Account");
const QString kLauncher = QStringLiteral("org.freedesktop.impl.portal.DynamicLauncher");
const QString kPrint = QStringLiteral("org.freedesktop.impl.portal.Print");
const QString kRequest = QStringLiteral("org.freedesktop.impl.portal.Request");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

// The properties of each interface: the version this backend speaks, and DynamicLauncher's types.
QVariantMap propertiesOf(const QString &iface)
{
    if (iface == kFile)
        return {{QStringLiteral("version"), 4u}};
    if (iface == kApp)
        return {{QStringLiteral("version"), 2u}};
    if (iface == kLauncher)
        return {{QStringLiteral("version"), 1u}, {QStringLiteral("SupportedLauncherTypes"), launcher::kSupportedTypes}};
    return {};
}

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
  <interface name="org.freedesktop.impl.portal.Email">
    <method name="ComposeEmail"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
  </interface>
  <interface name="org.freedesktop.impl.portal.Account">
    <method name="GetUserInformation"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
  </interface>
  <interface name="org.freedesktop.impl.portal.DynamicLauncher">
    <method name="PrepareInstall"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="v" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <method name="RequestInstallToken"><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/></method>
    <property name="SupportedLauncherTypes" type="u" access="read"/>
    <property name="version" type="u" access="read"/>
  </interface>
  <interface name="org.freedesktop.impl.portal.Print">
    <method name="PreparePrint"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="a{sv}" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
    <method name="Print"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="h" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
  </interface>
  <interface name="org.freedesktop.impl.portal.Access">
    <method name="AccessDialog"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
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
    const QVariantMap cfg = config::load();
    const apps::Entry app = r.appId.isEmpty() ? apps::Entry{} : apps::lookup(r.appId);
    return {{QStringLiteral("kind"), QString::fromLatin1(kinds[r.kind])},
            {QStringLiteral("title"), r.title},
            {QStringLiteral("acceptLabel"), r.acceptLabel},
            {QStringLiteral("multiple"), r.multiple},
            {QStringLiteral("directory"), r.directory},
            {QStringLiteral("filters"), filters},
            {QStringLiteral("currentFilter"), r.currentFilter},
            {QStringLiteral("choices"), choiceMaps(r.choices)},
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
    if (iface == kAccess && member == QLatin1String("AccessDialog")) {
        accessDialog(m);
        return true;
    }
    if (iface == kEmail && member == QLatin1String("ComposeEmail")) {
        composeEmail(m);
        return true;
    }
    if (iface == kAccount && member == QLatin1String("GetUserInformation")) {
        getUserInformation(m);
        return true;
    }
    if (iface == kLauncher && member == QLatin1String("PrepareInstall")) {
        prepareInstall(m);
        return true;
    }
    if (iface == kLauncher && member == QLatin1String("RequestInstallToken")) {
        requestInstallToken(m);
        return true;
    }
    if (iface == kPrint && member == QLatin1String("PreparePrint")) {
        preparePrint(m);
        return true;
    }
    if (iface == kPrint && member == QLatin1String("Print")) {
        print(m);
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

bool Service::badArgs(const QDBusMessage &m, const char *signature)
{
    if (m.signature() == QLatin1String(signature))
        return false;
    m_bus.send(m.createErrorReply(QDBusError::InvalidArgs, QStringLiteral("expected (%1)").arg(QLatin1String(signature))));
    return true;
}

void Service::ask(const QDBusMessage &m, const QString &type, const QVariantMap &req, Ctl::Answer answer,
                  const QString &parentWindow)
{
    m.setDelayedReply(true);
    const QDBusMessage call = m;
    QDBusConnection bus = m_bus;
    auto *ctl = new Ctl(req, std::move(answer), [call, bus](uint response, const QVariantMap &res) mutable {
        bus.send(call.createReply({response, res}));
    });
    track(m.arguments().value(0).value<QDBusObjectPath>().path(), ctl);
    m_dialogs->open(type, ctl, parentWindow);
}

void Service::fileChooser(const QDBusMessage &m)
{
    if (badArgs(m, "osssa{sv}"))
        return;
    const QVariantList a = m.arguments();
    const Request::Kind kind = m.member() == QLatin1String("OpenFile") ? Request::Open
                               : m.member() == QLatin1String("SaveFile") ? Request::Save : Request::SaveMany;
    const Request req = parseRequest(kind, a[1].toString(), a[2].toString(), a[3].toString(),
                                     vardict(a[4]));
    auto answer = [req](const QVariantList &args) {
        QStringList paths = args.value(0).toStringList();
        if (req.kind == Request::SaveMany)
            paths = saveManyPaths(paths.value(0), req.files);
        const DBusPairs choices = choicePairs(args.value(1).toList());
        if (!paths.isEmpty()) {
            const QString first = paths.first();
            const bool folder = req.kind == Request::SaveMany || (req.directory && QFileInfo(first).isDir());
            config::rememberFolder(req.appId, folder ? (req.kind == Request::SaveMany ? QFileInfo(first).absolutePath() : first)
                                                     : QFileInfo(first).absolutePath());
        }
        return results(req, paths, choices, args.value(2, -1).toInt());
    };
    ask(m, QStringLiteral("FileDialog"), reqToMap(req), answer, req.parentWindow);
}

void Service::chooseApp(const QDBusMessage &m)
{
    if (badArgs(m, "ossasa{sv}"))
        return;
    const QVariantList a = m.arguments();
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
    auto answer = [token](const QVariantList &args) {
        QVariantMap r{{QStringLiteral("choice"), args.value(0).toString()}};
        if (!token.isEmpty())
            r.insert(QStringLiteral("activation_token"), token);
        return r;
    };
    ask(m, QStringLiteral("AppDialog"), req, answer, a[2].toString());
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
    const QVariantMap all = propertiesOf(a.value(0).toString());
    const QString name = a.value(1).toString();
    if (m.member() == QLatin1String("GetAll"))
        m_bus.send(m.createReply(QVariant::fromValue(all)));
    else if (m.member() == QLatin1String("Get") && all.contains(name))
        m_bus.send(m.createReply(QVariant::fromValue(QDBusVariant(all.value(name)))));
    else
        m_bus.send(m.createErrorReply(QDBusError::UnknownProperty, QStringLiteral("no such property")));
}

} // namespace uqportal
