#include "manager.h"

#include "archivefs.h"
#include "config.h"
#include "dialogs.h"
#include "launch.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFileInfo>
#include <QQmlComponent>
#include <QUrl>

namespace uqportal {

namespace {

QStringList toPaths(const QStringList &uris)
{
    QStringList paths;
    for (const QString &u : uris) {
        const QString p = launch::toPath(u, QDir::homePath(), QDir::homePath());
        if (!p.isEmpty())
            paths << p;
    }
    return paths;
}

} // namespace

Manager::Manager(Dialogs *dialogs, QObject *parent) : QObject(parent), m_dialogs(dialogs)
{
    new FileManager1(this);
}

bool Manager::listen(QDBusConnection &bus)
{
    if (!bus.interface()->registerService(QString::fromLatin1(busName), QDBusConnectionInterface::DontQueueService).isValid()
        || bus.interface()->serviceOwner(QString::fromLatin1(busName)).value() != bus.baseService())
        return false;
    bus.registerObject(QString::fromLatin1(objectPath), this);
    // "Show in folder" from other apps comes here while no other file manager answers it.
    bus.interface()->registerService(QString::fromLatin1(sharedName), QDBusConnectionInterface::DontQueueService,
                                     QDBusConnectionInterface::AllowReplacement);
    return true;
}

bool Manager::answersShowInFolder(QDBusConnection &bus)
{
    return bus.interface()->serviceOwner(QString::fromLatin1(sharedName)).value() == bus.baseService();
}

bool Manager::forward(QDBusConnection &bus, const QStringList &paths, bool select)
{
    QStringList folders, items;
    for (const QString &p : paths) {
        if (archivefs::isAddress(p))
            folders << p;
        else
            (QFileInfo(p).isDir() && !select ? folders : items) << QUrl::fromLocalFile(p).toString();
    }
    if (paths.isEmpty())
        folders << QUrl::fromLocalFile(QDir::homePath()).toString();
    bool ok = true;
    const auto call = [&](const char *method, const QStringList &uris) {
        if (uris.isEmpty())
            return;
        QDBusMessage m = QDBusMessage::createMethodCall(QString::fromLatin1(busName), QString::fromLatin1(objectPath),
                                                        QString::fromLatin1(interface), QString::fromLatin1(method));
        m << uris << QString();
        ok = ok && bus.call(m, QDBus::Block, 5000).type() == QDBusMessage::ReplyMessage;
    };
    call("ShowFolders", folders);
    call("ShowItems", items);
    return ok;
}

bool Manager::ensureWindow()
{
    if (m_window)
        return true;
    m_dialogs->app()->reloadConfig();
    QQmlComponent comp(m_dialogs->engine(), QStringLiteral("UqPortal"), QStringLiteral("Manager"));
    QObject *obj = comp.create();
    m_window = qobject_cast<QQuickWindow *>(obj);
    if (!m_window) {
        qWarning("[UQPORTAL-003] couldn't open the file manager window: %s", qPrintable(comp.errorString()));
        delete obj;
        return false;
    }
    m_window->resize(config::windowSize(QStringLiteral("files")));
    QQuickWindow *win = m_window;
    connect(win, &QWindow::visibleChanged, win, [win](bool visible) {
        if (visible)
            return;
        config::rememberWindowSize(win->size(), QStringLiteral("files"));
        win->deleteLater();
    });
    return true;
}

bool Manager::show(const QStringList &paths, bool items, bool properties)
{
    if (!ensureWindow())
        return false;
    QStringList list = paths;
    if (list.isEmpty())
        list << QDir::homePath();
    for (const QString &p : list) {
        const QFileInfo fi(p);
        const bool folder = archivefs::isAddress(p) || (fi.isDir() && !items);
        QMetaObject::invokeMethod(m_window, "openTab", Q_ARG(QVariant, folder ? p : fi.absolutePath()),
                                  Q_ARG(QVariant, folder ? QString() : p));
    }
    if (properties && !paths.isEmpty())
        QMetaObject::invokeMethod(m_window, "showProperties", Q_ARG(QVariant, paths.last()));
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
    return true;
}

void FileManager1::ShowFolders(const QStringList &uris, const QString &) { m_manager->show(toPaths(uris)); }
void FileManager1::ShowItems(const QStringList &uris, const QString &) { m_manager->show(toPaths(uris), true); }
void FileManager1::ShowItemProperties(const QStringList &uris, const QString &)
{
    m_manager->show(toPaths(uris), true, true);
}

} // namespace uqportal
