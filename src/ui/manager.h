// The file manager windows (Manager.qml) and the D-Bus side of them. One uqportal shows files at a
// time (in as many windows as asked for: Ctrl+N, a tab moved to a new window): it holds the bus name below, and a second `uqportal ~/Music` hands its folders to the
// first and leaves. The same object answers org.freedesktop.FileManager1, the call browsers and
// other apps make for "Show in folder"; the well-known name of that interface is taken too when
// no other file manager has it. With no uqportal running, D-Bus starts `uqportal --daemon` for
// that name (data/io.github.asafelobotomy.uqportal.FileManager1.service).
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QStringList>
#include <QVariantMap>

namespace uqportal {

class Dialogs;

class Manager : public QObject {
    Q_OBJECT

public:
    static constexpr const char *busName = "io.github.asafelobotomy.uqportal.files";
    static constexpr const char *sharedName = "org.freedesktop.FileManager1";
    static constexpr const char *objectPath = "/org/freedesktop/FileManager1";
    static constexpr const char *interface = "org.freedesktop.FileManager1";

    explicit Manager(Dialogs *dialogs, QObject *parent = nullptr);

    /// Takes the bus name and offers FileManager1. False when another uqportal already shows
    /// files (hand the paths to it with forward()).
    bool listen(QDBusConnection &bus);
    /// Whether this process holds org.freedesktop.FileManager1 (after listen()).
    static bool answersShowInFolder(QDBusConnection &bus);
    /// Asks the uqportal that is running to show `paths`. False when it didn't answer.
    static bool forward(QDBusConnection &bus, const QStringList &paths, bool select = false);

    /// Shows each path in a tab: a folder itself, a file in its folder with the file picked.
    /// With `items`, folders too are shown picked in the folder they are in ("Show in folder").
    /// No paths: the home folder.
    /// With `properties`, the Properties of the last one open over it.
    /// Goes to the window last used. No paths and a new window: the tabs it had when it last
    /// closed (`restore_tabs`), else the home folder.
    bool show(const QStringList &paths, bool items = false, bool properties = false);
    bool hasWindow() const;
    /// A new window with a tab for each folder (Ctrl+N, "Move to a new window"). QML has it as
    /// the window's `files`.
    Q_INVOKABLE bool openWindow(const QStringList &folders);
    /// The tabs a window had (tabs, current, right), kept in $XDG_STATE_HOME/uqportal/session for
    /// the next `uqportal` with no folder. The last window to save wins.
    Q_INVOKABLE void saveSession(const QVariantMap &session);
    Q_INVOKABLE QVariantMap session() const;

private:
    QQuickWindow *makeWindow();
    Dialogs *m_dialogs;
    QList<QPointer<QQuickWindow>> m_windows;
    QPointer<QQuickWindow> m_last;
};

class FileManager1 : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.FileManager1")

public:
    explicit FileManager1(Manager *m) : QDBusAbstractAdaptor(m), m_manager(m) {}

public slots:
    void ShowFolders(const QStringList &uris, const QString &startupId);
    void ShowItems(const QStringList &uris, const QString &startupId);
    void ShowItemProperties(const QStringList &uris, const QString &startupId);

private:
    Manager *m_manager;
};

} // namespace uqportal
