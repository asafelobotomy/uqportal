// GIO first: its headers use `signals` as a name, which Qt turns into a keyword.
#include <gio/gio.h>

#include "network.h"

#include "servers.h"

#include <QDir>
#include <QPointer>
#include <QUrl>

namespace uqportal {

namespace network {

QString address(const QString &typed)
{
    QString t = typed.trimmed();
    if (t.startsWith(QLatin1String("\\\\")))
        t = QStringLiteral("smb:") + QString(t).replace(QLatin1Char('\\'), QLatin1Char('/'));
    else if (t.startsWith(QLatin1String("//")) && t.size() > 2 && t.at(2) != QLatin1Char('/'))
        t.prepend(QStringLiteral("smb:"));
    const qsizetype sep = t.indexOf(QLatin1String("://"));
    if (sep <= 0)
        return QString();
    QString scheme = t.left(sep).toLower();
    for (const QChar c : std::as_const(scheme))
        if (!c.isLetterOrNumber() && c != QLatin1Char('+') && c != QLatin1Char('-') && c != QLatin1Char('.'))
            return QString();
    if (scheme == QLatin1String("file") || scheme == QLatin1String("recent") || scheme == QLatin1String("trash"))
        return QString();
    if (scheme == QLatin1String("ssh") || scheme == QLatin1String("fish"))
        scheme = QStringLiteral("sftp");
    if (sep + 3 >= t.size())
        return QString(); // no host
    return scheme + t.mid(sep);
}

} // namespace network

namespace {

QString take(char *s)
{
    const QString out = QString::fromUtf8(s);
    g_free(s);
    return out;
}

/// The address without its password, for messages.
QString shown(const QString &address)
{
    const QUrl u(address);
    return u.isValid() ? u.toString(QUrl::RemovePassword) : address;
}

struct Call {
    QPointer<Network> self;
    QString address;
};

// Both stop the signal there: GIO's own handler, which runs last, answers "nobody is asking".
void onAskPassword(GMountOperation *op, char *message, char *user, char *domain, GAskPasswordFlags flags, gpointer self)
{
    g_signal_stop_emission_by_name(op, "ask-password");
    static_cast<Network *>(self)->asked(op, {
        {QStringLiteral("kind"), QStringLiteral("password")},
        {QStringLiteral("message"), QString::fromUtf8(message)},
        {QStringLiteral("user"), QString::fromUtf8(user)},
        {QStringLiteral("domain"), QString::fromUtf8(domain)},
        {QStringLiteral("needUser"), bool(flags & G_ASK_PASSWORD_NEED_USERNAME)},
        {QStringLiteral("needDomain"), bool(flags & G_ASK_PASSWORD_NEED_DOMAIN)},
        {QStringLiteral("needPassword"), bool(flags & G_ASK_PASSWORD_NEED_PASSWORD)},
        {QStringLiteral("canSave"), bool(flags & G_ASK_PASSWORD_SAVING_SUPPORTED)},
    });
}

void onAskQuestion(GMountOperation *op, char *message, char **choices, gpointer self)
{
    g_signal_stop_emission_by_name(op, "ask-question");
    QStringList list;
    for (char **c = choices; c && *c; ++c)
        list << QString::fromUtf8(*c);
    static_cast<Network *>(self)->asked(op, {{QStringLiteral("kind"), QStringLiteral("choice")},
                                             {QStringLiteral("message"), QString::fromUtf8(message)},
                                             {QStringLiteral("choices"), list}});
}

void onMounted(GObject *source, GAsyncResult *result, gpointer data)
{
    Call *call = static_cast<Call *>(data);
    GError *err = nullptr;
    g_file_mount_enclosing_volume_finish(G_FILE(source), result, &err);
    QString path, error;
    if (err && !g_error_matches(err, G_IO_ERROR, G_IO_ERROR_ALREADY_MOUNTED)) {
        if (g_error_matches(err, G_IO_ERROR, G_IO_ERROR_FAILED_HANDLED) || g_error_matches(err, G_IO_ERROR, G_IO_ERROR_CANCELLED))
            error = QString(); // the person said no
        else if (g_error_matches(err, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED))
            error = QStringLiteral("Network folders need the gvfs package (gvfs-smb for Windows shares, gvfs-mtp for phones), "
                                   "or “%1” isn't a kind of address it knows.").arg(shown(call->address));
        else
            error = QStringLiteral("Couldn't connect to “%1”: %2").arg(shown(call->address), QString::fromUtf8(err->message));
    } else {
        path = take(g_file_get_path(G_FILE(source)));
        if (path.isEmpty())
            error = QStringLiteral("“%1” is connected, but its files can't be reached as a folder: gvfs's FUSE part isn't running.")
                        .arg(shown(call->address));
    }
    g_clear_error(&err);
    if (call->self)
        call->self->finished(call->address, path, error);
    delete call;
}

void onUnmounted(GObject *source, GAsyncResult *result, gpointer data)
{
    Call *call = static_cast<Call *>(data);
    GError *err = nullptr;
    const bool ok = g_mount_unmount_with_operation_finish(G_MOUNT(source), result, &err);
    if (call->self) {
        if (ok)
            emit call->self->disconnected(call->address);
        else
            emit call->self->failed(call->address, QStringLiteral("Couldn't disconnect “%1”: %2")
                                                       .arg(call->address, QString::fromUtf8(err ? err->message : "")));
        call->self->refresh();
    }
    g_clear_error(&err);
    delete call;
}

void onMonitorChanged(gpointer self) { static_cast<Network *>(self)->refresh(); }

} // namespace

Network::Network(QObject *parent) : QObject(parent)
{
    m_monitor = g_volume_monitor_get();
    for (const char *sig : {"mount-added", "mount-removed", "mount-changed", "volume-added", "volume-removed"})
        g_signal_connect_swapped(m_monitor, sig, G_CALLBACK(onMonitorChanged), this);
    refresh();
}

Network::~Network()
{
    if (m_cancel) {
        g_cancellable_cancel(m_cancel);
        g_object_unref(m_cancel);
    }
    if (m_op)
        g_object_unref(m_op);
    g_signal_handlers_disconnect_by_data(m_monitor, this);
    g_object_unref(m_monitor);
}

QVariantMap Network::placeFor(const QString &path) const
{
    for (const QVariant &v : m_list) {
        const QVariantMap row = v.toMap();
        const QString top = row.value(QStringLiteral("path")).toString();
        if (!top.isEmpty() && (path == top || path.startsWith(top + QLatin1Char('/'))))
            return {{QStringLiteral("top"), top}, {QStringLiteral("name"), row.value(QStringLiteral("name"))}};
    }
    return {};
}

void Network::setWorking(const QString &id)
{
    if (m_working == id)
        return;
    m_working = id;
    emit workingChanged();
}

void Network::open(const QString &typed)
{
    const QString address = network::address(typed);
    if (address.isEmpty()) {
        emit failed(typed, QStringLiteral("“%1” isn't a network address. Try sftp://name@computer/folder or smb://computer/share.").arg(typed));
        return;
    }
    if (!m_working.isEmpty()) {
        emit failed(address, QStringLiteral("Still connecting to “%1”. Wait for it, or cancel it first.").arg(shown(m_working)));
        return;
    }
    setWorking(address);
    if (m_cancel)
        g_object_unref(m_cancel);
    m_cancel = g_cancellable_new();
    GMountOperation *op = g_mount_operation_new();
    g_signal_connect(op, "ask-password", G_CALLBACK(onAskPassword), this);
    g_signal_connect(op, "ask-question", G_CALLBACK(onAskQuestion), this);
    GFile *file = g_file_new_for_uri(address.toUtf8().constData());
    g_file_mount_enclosing_volume(file, G_MOUNT_MOUNT_NONE, op, m_cancel, onMounted, new Call{this, address});
    g_object_unref(file);
    g_object_unref(op); // the mount keeps it while it runs
}

void Network::asked(GMountOperation *op, const QVariantMap &question)
{
    if (m_op)
        g_object_unref(m_op);
    m_op = G_MOUNT_OPERATION(g_object_ref(op));
    m_question = question;
    emit questionChanged();
}

void Network::answer(const QVariantMap &with)
{
    if (!m_op)
        return;
    GMountOperation *op = m_op;
    m_op = nullptr;
    const QVariantMap asked = m_question;
    m_question.clear();
    emit questionChanged();
    if (with.isEmpty()) {
        g_mount_operation_reply(op, G_MOUNT_OPERATION_ABORTED);
    } else if (asked.value(QStringLiteral("kind")) == QLatin1String("choice")) {
        g_mount_operation_set_choice(op, with.value(QStringLiteral("choice")).toInt());
        g_mount_operation_reply(op, G_MOUNT_OPERATION_HANDLED);
    } else {
        if (asked.value(QStringLiteral("needUser")).toBool())
            g_mount_operation_set_username(op, with.value(QStringLiteral("user")).toString().toUtf8().constData());
        if (asked.value(QStringLiteral("needDomain")).toBool())
            g_mount_operation_set_domain(op, with.value(QStringLiteral("domain")).toString().toUtf8().constData());
        g_mount_operation_set_password(op, with.value(QStringLiteral("password")).toString().toUtf8().constData());
        g_mount_operation_set_password_save(op, with.value(QStringLiteral("save")).toBool() ? G_PASSWORD_SAVE_PERMANENTLY
                                                                                           : G_PASSWORD_SAVE_NEVER);
        g_mount_operation_reply(op, G_MOUNT_OPERATION_HANDLED);
    }
    g_object_unref(op);
}

void Network::finished(const QString &address, const QString &path, const QString &error)
{
    setWorking(QString());
    if (!m_question.isEmpty()) {
        m_question.clear();
        emit questionChanged();
    }
    refresh();
    if (path.isEmpty())
        emit failed(address, error);
    else {
        if (servers::remember(address))
            emit serversChanged();
        emit opened(address, path);
    }
}

void Network::disconnect(const QString &id)
{
    GList *mounts = g_volume_monitor_get_mounts(m_monitor);
    for (GList *l = mounts; l; l = l->next) {
        GMount *mount = G_MOUNT(l->data);
        GFile *rootFile = g_mount_get_root(mount);
        const QString uri = take(g_file_get_uri(rootFile));
        g_object_unref(rootFile);
        if (uri == id)
            g_mount_unmount_with_operation(mount, G_MOUNT_UNMOUNT_NONE, nullptr, nullptr, onUnmounted,
                                           new Call{this, take(g_mount_get_name(mount))});
    }
    g_list_free_full(mounts, g_object_unref);
}

void Network::refresh()
{
    QVariantList rows;
    QStringList seen;
    const auto add = [&](GFile *rootFile, const QString &name, bool mounted, bool canEject) {
        if (!rootFile || g_file_is_native(rootFile))
            return; // a disk: those are Drives' (drives.h)
        const QString uri = take(g_file_get_uri(rootFile));
        if (seen.contains(uri))
            return;
        seen << uri;
        const bool phone = uri.startsWith(QLatin1String("mtp:")) || uri.startsWith(QLatin1String("gphoto2:"));
        rows << QVariantMap{{QStringLiteral("id"), uri},
                            {QStringLiteral("name"), name},
                            {QStringLiteral("path"), mounted ? take(g_file_get_path(rootFile)) : QString()},
                            {QStringLiteral("icon"), phone ? QStringLiteral("phone") : QStringLiteral("folder-remote")},
                            {QStringLiteral("section"), QStringLiteral("network")},
                            {QStringLiteral("network"), true},
                            {QStringLiteral("mounted"), mounted},
                            {QStringLiteral("canEject"), canEject},
                            {QStringLiteral("removable"), false}};
    };
    GList *mounts = g_volume_monitor_get_mounts(m_monitor);
    for (GList *l = mounts; l; l = l->next) {
        GMount *mount = G_MOUNT(l->data);
        GFile *rootFile = g_mount_get_root(mount);
        add(rootFile, take(g_mount_get_name(mount)), true, g_mount_can_unmount(mount));
        g_object_unref(rootFile);
    }
    g_list_free_full(mounts, g_object_unref);
    // A phone that is plugged in but not opened yet.
    GList *volumes = g_volume_monitor_get_volumes(m_monitor);
    for (GList *l = volumes; l; l = l->next) {
        GVolume *volume = G_VOLUME(l->data);
        GFile *rootFile = g_volume_get_activation_root(volume);
        add(rootFile, take(g_volume_get_name(volume)), false, false);
        if (rootFile)
            g_object_unref(rootFile);
    }
    g_list_free_full(volumes, g_object_unref);
    if (rows != m_list) {
        m_list = rows;
        emit changed();
    }
}

} // namespace uqportal
