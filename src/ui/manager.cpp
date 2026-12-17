#include "manager.h"

#include "archivefs.h"
#include "config.h"
#include "dialogs.h"
#include "launch.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QUrl>

namespace uqportal {

namespace {

QString sessionFile()
{
    const QString state = qEnvironmentVariable("XDG_STATE_HOME");
    return (QDir::isAbsolutePath(state) ? state : QDir::homePath() + QStringLiteral("/.local/state"))
           + QStringLiteral("/uqportal/session");
}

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

bool Manager::hasWindow() const
{
    for (const auto &w : m_windows)
        if (w)
            return true;
    return false;
}

QQuickWindow *Manager::makeWindow()
{
    m_dialogs->app()->reloadConfig();
    QQmlComponent comp(m_dialogs->engine(), QStringLiteral("UqPortal"), QStringLiteral("Manager"));
    QObject *obj = comp.create();
    auto *win = qobject_cast<QQuickWindow *>(obj);
    if (!win) {
        qWarning("[UQPORTAL-003] couldn't open the file manager window: %s", qPrintable(comp.errorString()));
        delete obj;
        return nullptr;
    }
    win->setProperty("files", QVariant::fromValue(static_cast<QObject *>(this)));
    win->resize(config::windowSize(QStringLiteral("files")));
    m_windows.removeAll(nullptr);
    m_windows << win;
    m_last = win;
    connect(win, &QWindow::activeChanged, this, [this, win] {
        if (win->isActive())
            m_last = win;
    });
    connect(win, &QWindow::visibleChanged, win, [win](bool visible) {
        if (visible)
            return;
        config::rememberWindowSize(win->size(), QStringLiteral("files"));
        win->deleteLater();
    });
    return win;
}

namespace {

void openTabs(QQuickWindow *win, const QStringList &paths, bool items)
{
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        const bool folder = archivefs::isAddress(p) || p.endsWith(QLatin1Char(':')) || (fi.isDir() && !items);
        QMetaObject::invokeMethod(win, "openTab", Q_ARG(QVariant, folder ? p : fi.absolutePath()),
                                  Q_ARG(QVariant, folder ? QString() : p));
    }
}

void raise(QQuickWindow *win)
{
    win->show();
    win->raise();
    win->requestActivate();
}

} // namespace

bool Manager::show(const QStringList &paths, bool items, bool properties)
{
    QQuickWindow *win = m_last;
    if (!win)
        for (const auto &w : m_windows)
            if (w)
                win = w;
    const bool fresh = !win;
    if (fresh && !(win = makeWindow()))
        return false;
    QVariant restored = false;
    if (paths.isEmpty() && fresh)
        QMetaObject::invokeMethod(win, "restoreTabs", Q_RETURN_ARG(QVariant, restored));
    if (!restored.toBool())
        openTabs(win, paths.isEmpty() ? QStringList{QDir::homePath()} : paths, items);
    if (properties && !paths.isEmpty())
        QMetaObject::invokeMethod(win, "showProperties", Q_ARG(QVariant, paths.last()));
    raise(win);
    return true;
}

bool Manager::openWindow(const QStringList &folders)
{
    QQuickWindow *win = makeWindow();
    if (!win)
        return false;
    openTabs(win, folders.isEmpty() ? QStringList{QDir::homePath()} : folders, false);
    raise(win);
    return true;
}

void Manager::saveSession(const QVariantMap &session)
{
    if (!config::writeAtomically(sessionFile(), QJsonDocument(QJsonObject::fromVariantMap(session)).toJson(QJsonDocument::Compact)))
        qWarning("[UQPORTAL-002] couldn't save the open tabs in %s", qPrintable(sessionFile()));
}

QVariantMap Manager::session() const
{
    QFile f(sessionFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 256 * 1024)
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

void FileManager1::ShowFolders(const QStringList &uris, const QString &) { m_manager->show(toPaths(uris)); }
void FileManager1::ShowItems(const QStringList &uris, const QString &) { m_manager->show(toPaths(uris), true); }
void FileManager1::ShowItemProperties(const QStringList &uris, const QString &)
{
    m_manager->show(toPaths(uris), true, true);
}

} // namespace uqportal
