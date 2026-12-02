// Copy, Cut and Paste of files through the system clipboard, in the forms Dolphin, Nautilus and
// Thunar read and write (text/uri-list, x-special/gnome-copied-files and KDE's cut marker), so
// files copied in the picker paste in a file manager and the other way round. Also Copy path
// and Open in the default app.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>

namespace uqportal {

class Clipboard : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasFiles READ hasFiles NOTIFY changed)

public:
    explicit Clipboard(QObject *parent = nullptr);
    bool hasFiles() const;

    Q_INVOKABLE void copyFiles(const QStringList &paths, bool cut);
    /// {paths: [...], cut: bool}; no paths when the clipboard holds no files.
    Q_INVOKABLE QVariantMap files() const;
    /// After a cut is pasted, the clipboard no longer offers the moved files.
    Q_INVOKABLE void clear();
    Q_INVOKABLE void copyText(const QString &text);
    /// Opens `path` in the app the desktop opens it with (xdg-open's choice).
    Q_INVOKABLE bool openExternally(const QString &path);

signals:
    void changed();
};

} // namespace uqportal
