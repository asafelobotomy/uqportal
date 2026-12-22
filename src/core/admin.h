// Changes in a folder that belongs to the administrator (/etc, /usr/share, another person's
// home): one change at a time is handed to a small program, uqportal-admin, that polkit starts
// as root once the person has typed the password (pkexec; the action is in
// data/io.github.asafelobotomy.uqportal.admin.policy). The window itself never runs as root.
// What is done this way can't be undone, and Delete skips the trash. Qt Core only.
#pragma once

#include <QObject>
#include <QStringList>

class QProcess;

namespace uqportal {

namespace admin {

/// Does one change as whoever runs this, and says "" or why not. `verb` and its `args`:
/// "copy" and "move": the folder, then what goes into it (a name that is taken keeps both);
/// "folder" and "file": the folder, then the new name; "rename": the path, then its new name;
/// "delete": the paths, for good; "snapshots": a drive's `.snapshots` folder, which the person who
/// asked may look in from then on (what is in it keeps its own rights). Every path must be whole ("/a/b", no ".." or "//").
QString perform(const QString &verb, const QStringList &args);

/// Why `path` can't be deleted, renamed or moved away here, or "" when it can: "/", the folders
/// right under it, the first three levels of folders in /usr, /etc, /boot, /efi, /var, /opt, /srv
/// and /root (/usr/lib, /etc/pam.d, /boot/EFI/Linux), and the home folders in /home.
QString staysPut(const QString &path);

/// Where uqportal-admin is: installed under lib/uqportal, or beside a fresh build. "" when
/// it is missing.
QString helper();

} // namespace admin

class Admin : public QObject {
    Q_OBJECT
    /// Whether changes as administrator can be offered: pkexec and the helper are installed.
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool working READ working NOTIFY workingChanged)

public:
    explicit Admin(QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool working() const { return m_process != nullptr; }

    /// Asks for the password, then does `verb` with `args` (admin::perform) in `folder`.
    /// `finished` says how it went. One at a time: a second one while the first runs is refused.
    Q_INVOKABLE void run(const QString &verb, const QStringList &args, const QString &folder);

signals:
    void workingChanged();
    /// `error` is "" when it was done, and also when the person closed the password question.
    void finished(const QString &error, const QString &folder);

private:
    bool m_available = false;
    QString m_via; // "pkexec", or what a test puts in its place
    QProcess *m_process = nullptr;
};

} // namespace uqportal
