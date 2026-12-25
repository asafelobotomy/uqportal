#include "dialogs.h"

#include "clipboard.h"
#include "dirtree.h"
#include "config.h"
#include "fileops.h"
#include "drives.h"
#include "admin.h"
#include "scan.h"
#include "winapps.h"
#include "menuprovider.h"
#include "network.h"
#include "jobs.h"
#include "foldermodel.h"
#include "rowmodel.h"
#include "views.h"
#include "foldersizes.h"
#include "keeps.h"
#include "sendto.h"
#include "iconprovider.h"
#include "thumbprovider.h"
#include "places.h"
#include "props.h"
#include "versions.h"
#include "opener.h"

#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QIcon>
#include <QQmlComponent>
#include <QWindow>

namespace uqportal {

Ctl::Ctl(QVariantMap req, Answer answer, Done done, QObject *parent)
    : QObject(parent), m_req(std::move(req)), m_answer(std::move(answer)), m_done(std::move(done))
{
    m_choices = m_req.value(QStringLiteral("choices")).toList();
}

void Ctl::setChoices(const QVariantList &c)
{
    m_choices = c;
    emit choicesChanged();
}

void Ctl::accept(const QVariantList &args) { finish(0, m_answer ? m_answer(args) : QVariantMap()); }
void Ctl::cancel() { finish(1, {}); }
void Ctl::close() { finish(2, {}); }

void Ctl::finish(uint response, const QVariantMap &results)
{
    if (m_finished)
        return;
    m_finished = true;
    if (m_done)
        m_done(response, results);
    emit finished();
}

AppState::AppState(QObject *parent) : QObject(parent), m_theme(uqtheme::tokensPath("UQPORTAL_UQ_TOKENS"))
{
    m_config = config::load();
    // A change made elsewhere (uQ Settings, `uqportal config set`) reaches open windows: the
    // settings file is swapped for a new one, so it is its folder that is watched.
    const QString dir = QFileInfo(config::path()).absolutePath();
    QDir().mkpath(dir);
    auto *watch = new QFileSystemWatcher({dir}, this);
    connect(watch, &QFileSystemWatcher::directoryChanged, this, &AppState::reloadConfig);
    connect(&m_theme, &uqtheme::Watcher::tokensChanged, this, &AppState::applyIconTheme);
    applyIconTheme();
}

QObject *AppState::fs()
{
    if (!m_fs)
        m_fs = new Fs(this);
    return m_fs;
}

QObject *AppState::drives()
{
    if (!m_drives)
        m_drives = new Drives(this);
    return m_drives;
}

QObject *AppState::scan()
{
    if (!m_scan)
        m_scan = new Scan(this);
    return m_scan;
}

QObject *AppState::windows()
{
    if (!m_windows)
        m_windows = new WinApps(this);
    return m_windows;
}

QObject *AppState::menus()
{
    if (!m_menus)
        m_menus = new MenuProviders(this);
    return m_menus;
}

QObject *AppState::admin()
{
    if (!m_admin)
        m_admin = new Admin(this);
    return m_admin;
}

QObject *AppState::versions()
{
    if (!m_versions)
        m_versions = new Versions(this);
    return m_versions;
}

QObject *AppState::network()
{
    if (!m_network)
        m_network = new Network(this);
    return m_network;
}

QObject *AppState::props()
{
    if (!m_props)
        m_props = new Props(this);
    return m_props;
}

QObject *AppState::opener()
{
    if (!m_opener)
        m_opener = new Opener(this);
    return m_opener;
}

QObject *AppState::jobs()
{
    if (!m_jobs)
        m_jobs = new Jobs(this);
    return m_jobs;
}

QObject *AppState::ops()
{
    if (!m_ops)
        m_ops = new FileOps(this);
    return m_ops;
}

QObject *AppState::clipboard()
{
    if (!m_clipboard)
        m_clipboard = new Clipboard(this);
    return m_clipboard;
}

QObject *AppState::views()
{
    if (!m_views)
        m_views = new Views({}, this);
    return m_views;
}

QObject *AppState::sizes()
{
    if (!m_sizes) {
        m_sizes = new FolderSizes(this);
        // What a copy, a move or the trash changed is counted again.
        auto *work = qobject_cast<Jobs *>(jobs());
        connect(work, &Jobs::finished, m_sizes, &FolderSizes::outdate);
        connect(work, &Jobs::undoChanged, m_sizes, &FolderSizes::outdate);
        m_sizes->setSetting(m_config.value(QStringLiteral("folder_sizes")).toString());
    }
    return m_sizes;
}

QObject *AppState::sender()
{
    if (!m_sender)
        m_sender = new Sender(this);
    return m_sender;
}

QObject *AppState::keeps()
{
    if (!m_keeps)
        m_keeps = new Keeps(this);
    return m_keeps;
}

void AppState::reloadConfig()
{
    const QVariantMap now = config::load();
    if (now == m_config)
        return;
    m_config = now;
    if (m_views)
        m_views->setConfig(now);
    if (m_sizes)
        m_sizes->setSetting(now.value(QStringLiteral("folder_sizes")).toString());
    emit configChanged();
}

QVariantMap AppState::defaults() const { return config::parse({}); }

void AppState::setConfig(const QString &key, const QString &value)
{
    QString error;
    if (!config::set(key, value, &error))
        qWarning("[UQPORTAL-002] couldn't save %s: %s", qPrintable(key), qPrintable(error));
    reloadConfig();
}

void AppState::applyIconTheme()
{
    // uQ's icon theme (Papirus by default) when uQ names one; otherwise the platform's.
    const QString name = m_theme.tokens().value(QStringLiteral("iconTheme")).toString();
    if (!name.isEmpty())
        QIcon::setThemeName(name);
    else if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("Papirus"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));
}

Dialogs::Dialogs(QObject *parent) : QObject(parent), m_app(new AppState(this))
{
    m_engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    m_engine.addImageProvider(QStringLiteral("thumb"), new ThumbProvider);
    qmlRegisterSingletonInstance("UqPortal", 1, 0, "App", m_app);
    qmlRegisterType<FolderModel>("UqPortal", 1, 0, "FolderModel");
    qmlRegisterType<RowModel>("UqPortal", 1, 0, "RowModel");
    qmlRegisterType<DirTree>("UqPortal", 1, 0, "DirTree");
}

bool Dialogs::open(const QString &type, Ctl *ctl, const QString &parentWindow)
{
    m_app->reloadConfig();
    QQmlComponent comp(&m_engine, QStringLiteral("UqPortal"), type);
    QObject *obj = comp.createWithInitialProperties({{QStringLiteral("ctl"), QVariant::fromValue<QObject *>(ctl)}});
    auto *win = qobject_cast<QQuickWindow *>(obj);
    if (!win) {
        qWarning("[UQPORTAL-003] couldn't open the %s window: %s", qPrintable(type), qPrintable(comp.errorString()));
        delete obj;
        ctl->close();
        ctl->deleteLater();
        return false;
    }
    ctl->setParent(win);
    if (parentWindow.startsWith(QLatin1String("x11:"))) {
        bool ok = false;
        const WId id = parentWindow.mid(4).toULongLong(&ok, 16);
        if (ok && id)
            win->setTransientParent(QWindow::fromWinId(id));
    }
    ++m_open;
    // The file picker opens at the size it was last left at.
    const bool picker = type == QLatin1String("FileDialog");
    if (picker)
        win->resize(config::windowSize());
    connect(ctl, &Ctl::finished, win, [this, win, picker] {
        if (picker)
            config::rememberWindowSize(win->size());
        win->hide();
        win->deleteLater();
        --m_open;
    });
    // The window manager's close button is a Cancel.
    connect(win, &QWindow::visibleChanged, ctl, [ctl](bool visible) {
        if (!visible)
            ctl->cancel();
    });
    win->show();
    win->requestActivate();
    return true;
}

} // namespace uqportal
