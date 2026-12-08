// The file manager window (Manager.qml) and the D-Bus side of it. One uqportal shows files at a
// time: it holds the bus name below, and a second `uqportal ~/Music` hands its folders to the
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
    bool show(const QStringList &paths, bool items = false, bool properties = false);
    bool hasWindow() const { return !m_window.isNull(); }

private:
    bool ensureWindow();
    Dialogs *m_dialogs;
    QPointer<QQuickWindow> m_window;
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
