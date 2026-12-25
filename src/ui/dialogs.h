// The dialog windows. One QML engine for the whole service; each portal request gets a window
// (FileDialog.qml or AppDialog.qml) and a Ctl, the object that window answers through. When the
// window answers or closes, `done` runs once with the portal response (0 chose, 1 cancelled,
// 2 closed by the app) and the results vardict.
#pragma once

#include "uqtheme.h"

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QVariantMap>
#include <functional>

namespace uqportal {

class Fs;
class Views;
class FolderSizes;

class Ctl : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap req READ req CONSTANT)
    Q_PROPERTY(QVariantList choices READ choices NOTIFY choicesChanged)

public:
    using Done = std::function<void(uint response, const QVariantMap &results)>;
    using Answer = std::function<QVariantMap(const QVariantList &args)>;
    Ctl(QVariantMap req, Answer answer, Done done, QObject *parent = nullptr);

    QVariantMap req() const { return m_req; }
    QVariantList choices() const { return m_choices; }
    void setChoices(const QVariantList &c);

    /// The window's answer, passed to the Answer function that makes the results vardict.
    Q_INVOKABLE void accept(const QVariantList &args);
    Q_INVOKABLE void cancel();
    /// The app closed the request (Request.Close): response 2.
    void close();

signals:
    void choicesChanged();
    void finished();

private:
    void finish(uint response, const QVariantMap &results);
    QVariantMap m_req;
    QVariantList m_choices;
    Answer m_answer;
    Done m_done;
    bool m_finished = false;
};

/// The QML singleton `App`: the theme, the file helpers and the settings.
class AppState : public QObject {
    Q_OBJECT
    Q_PROPERTY(uqtheme::Watcher *theme READ theme CONSTANT)
    Q_PROPERTY(QObject *fs READ fs CONSTANT)
    Q_PROPERTY(QObject *ops READ ops CONSTANT)
    Q_PROPERTY(QObject *jobs READ jobs CONSTANT)
    Q_PROPERTY(QObject *drives READ drives CONSTANT)
    Q_PROPERTY(QObject *network READ network CONSTANT)
    Q_PROPERTY(QObject *admin READ admin CONSTANT)
    /// Earlier versions of a file or folder, from snapshots (versions.h).
    Q_PROPERTY(QObject *versions READ versions CONSTANT)
    /// What oysterAV says about the folders on show (core/scan.h).
    Q_PROPERTY(QObject *scan READ scan CONSTANT)
    /// uQexec's entries on the right-click menu (winapps.h).
    Q_PROPERTY(QObject *windows READ windows CONSTANT)
    Q_PROPERTY(QObject *menus READ menus CONSTANT)
    Q_PROPERTY(QObject *props READ props CONSTANT)
    Q_PROPERTY(QObject *opener READ opener CONSTANT)
    Q_PROPERTY(QObject *clipboard READ clipboard CONSTANT)
    Q_PROPERTY(QVariantMap config READ config NOTIFY configChanged)
    /// Each folder's view settings, or the config's (core/views.h).
    Q_PROPERTY(QObject *views READ views CONSTANT)
    /// How much each folder holds (core/foldersizes.h).
    Q_PROPERTY(QObject *sizes READ sizes CONSTANT)
    /// Starred things and saved searches (core/keeps.h).
    Q_PROPERTY(QObject *keeps READ keeps CONSTANT)
    /// "Send to": the mail app and Taildrop (core/sendto.h).
    Q_PROPERTY(QObject *sender READ sender CONSTANT)

public:
    explicit AppState(QObject *parent = nullptr);
    uqtheme::Watcher *theme() { return &m_theme; }
    QObject *fs();
    QObject *ops();
    QObject *jobs();
    QObject *drives();
    QObject *network();
    QObject *admin();
    QObject *versions();
    QObject *scan();
    QObject *windows();
    QObject *menus();
    QObject *props();
    QObject *opener();
    QObject *clipboard();
    QObject *views();
    QObject *sizes();
    QObject *keeps();
    QObject *sender();
    QVariantMap config() const { return m_config; }
    /// Every setting's default (config::keys()), for the marks in Settings.
    Q_INVOKABLE QVariantMap defaults() const;
    void reloadConfig();
    /// Saves one setting from the dialog (Ctrl+H, the sort menu) so the next dialog keeps it.
    Q_INVOKABLE void setConfig(const QString &key, const QString &value);

signals:
    void configChanged();

private:
    void applyIconTheme();
    uqtheme::Watcher m_theme;
    Fs *m_fs = nullptr;
    QObject *m_ops = nullptr;
    QObject *m_jobs = nullptr;
    QObject *m_drives = nullptr;
    QObject *m_network = nullptr;
    QObject *m_admin = nullptr;
    QObject *m_versions = nullptr;
    QObject *m_scan = nullptr;
    QObject *m_windows = nullptr;
    QObject *m_menus = nullptr;
    QObject *m_props = nullptr;
    QObject *m_opener = nullptr;
    QObject *m_clipboard = nullptr;
    Views *m_views = nullptr;
    FolderSizes *m_sizes = nullptr;
    QObject *m_keeps = nullptr;
    QObject *m_sender = nullptr;
    QVariantMap m_config;
};

class Dialogs : public QObject {
    Q_OBJECT

public:
    explicit Dialogs(QObject *parent = nullptr);
    /// Opens `type` ("FileDialog" or "AppDialog") for `ctl`, which it takes ownership of.
    /// `parentWindow` is the portal's window identifier ("x11:1a2b"; Wayland handles are left
    /// to the compositor's rules).
    bool open(const QString &type, Ctl *ctl, const QString &parentWindow);
    int openCount() const { return m_open; }
    AppState *app() { return m_app; }
    QQmlEngine *engine() { return &m_engine; }

private:
    QQmlEngine m_engine;
    AppState *m_app;
    int m_open = 0;
};

} // namespace uqportal
