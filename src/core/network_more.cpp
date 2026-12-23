// GIO first: its headers use `signals` as a name, which Qt turns into a keyword.
#include <gio/gio.h>

// More of Network (network.h): the folders connected before (servers.h) and what the network
// itself announces, which gvfs lists under network:/// (computers found by mDNS, Windows
// shares). Asking is asynchronous and quiet: with nothing there, or without that part of gvfs,
// the list is empty.
#include "network.h"

#include <QPointer>
#include <QUrl>

#include "servers.h"

namespace uqportal {

namespace {

struct Look {
    QPointer<Network> self;
    QVariantList found;
};

void onFiles(GObject *source, GAsyncResult *result, gpointer data)
{
    auto *look = static_cast<Look *>(data);
    GFileEnumerator *e = G_FILE_ENUMERATOR(source);
    GList *files = g_file_enumerator_next_files_finish(e, result, nullptr);
    for (GList *l = files; l; l = l->next) {
        GFileInfo *info = G_FILE_INFO(l->data);
        const char *target = g_file_info_get_attribute_string(info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI);
        const QString address = QString::fromUtf8(target ? target : "");
        // Only what can be connected as it stands: an address with a computer in it.
        if (!QUrl(address).host().isEmpty() && look->found.size() < 50)
            look->found << QVariantMap{{QStringLiteral("address"), address},
                                       {QStringLiteral("name"), QString::fromUtf8(g_file_info_get_display_name(info))},
                                       {QStringLiteral("kind"), servers::kind(address)},
                                       {QStringLiteral("icon"), QStringLiteral("network-server")}};
    }
    const bool more = files != nullptr;
    g_list_free_full(files, g_object_unref);
    if (more && look->self) {
        g_file_enumerator_next_files_async(e, 32, G_PRIORITY_DEFAULT, nullptr, onFiles, look);
        return;
    }
    if (look->self)
        look->self->foundNearby(look->found);
    g_object_unref(e);
    delete look;
}

void onEnumerate(GObject *source, GAsyncResult *result, gpointer data)
{
    auto *look = static_cast<Look *>(data);
    GFileEnumerator *e = g_file_enumerate_children_finish(G_FILE(source), result, nullptr);
    if (!e) {
        if (look->self)
            look->self->foundNearby({});
        delete look;
        return;
    }
    g_file_enumerator_next_files_async(e, 32, G_PRIORITY_DEFAULT, nullptr, onFiles, look);
}

} // namespace

QVariantList Network::servers() const
{
    return servers::rows(servers::read());
}

void Network::forget(const QString &address)
{
    servers::forget(address);
    emit serversChanged();
}

void Network::lookNearby()
{
    if (m_looking)
        return;
    m_looking = true;
    GFile *root = g_file_new_for_uri("network:///");
    g_file_enumerate_children_async(root, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME "," G_FILE_ATTRIBUTE_STANDARD_TARGET_URI,
                                    G_FILE_QUERY_INFO_NONE, G_PRIORITY_DEFAULT, nullptr, onEnumerate, new Look{this, {}});
    g_object_unref(root);
}

void Network::foundNearby(const QVariantList &found)
{
    m_looking = false;
    if (found == m_nearby)
        return;
    m_nearby = found;
    emit nearbyChanged();
}

} // namespace uqportal
