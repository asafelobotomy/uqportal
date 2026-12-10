// uQexec, uQ's Windows app support, on the file manager's right-click menu: what it can do
// with one Windows program (.exe, .msi, .com, .lnk) or one Wine prefix. uQportal only builds the
// entries (each a `uqexec` command, or a folder to open) and starts them; uQexec does the work.
// It knows uQexec's layout ($UQEXEC_DATA_HOME, else $XDG_DATA_HOME, else ~/.local/share, then
// uqexec/apps/<id>/{app.json,prefix/}). Qt Core only; nothing is read off a network folder.
#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantList>

namespace uqportal {

namespace winapps {

struct App {
    QString id;
    QString name;
    QString dir; // <apps>/<id>
};

/// <data>/uqexec/apps, as uQexec reads it.
QString appsRoot();
/// The installed apps (each folder with an app.json), by name; uQexec's own "run-once" left out.
QList<App> list(const QString &root);
/// The app whose folder holds `path` (its folder itself counts), or -1.
int appOf(const QString &path, const QList<App> &apps);
/// .exe, .msi or .com (what `uqexec run` takes); .lnk is a shortcut.
bool isProgram(const QString &path);
bool isShortcut(const QString &path);
/// A Wine prefix: system.reg and drive_c inside.
bool isPrefix(const QString &dir);
/// The prefix `path` is in or is (walking up, at most to `stop`), or "".
QString prefixOf(const QString &path, const QString &stop);
/// A prefix another runner owns (Proton's compatdata, a Bottles bottle): only its C: drive is
/// offered, never Arch's Wine tools (they'd update it to another Wine).
bool ownedElsewhere(const QString &prefix);

/// The entries for one picked item (`here` false) or the folder on show (`here` true): a list
/// of {name, argv} (a command to start) or {name, go} (a folder to open), plus quick: true for
/// a command that ends at once and says what it did (entry-add). [] when uQexec has nothing.
QVariantList entries(const QString &path, bool isDir, bool here, const QList<App> &apps, const QString &program,
                     const QString &home);

} // namespace winapps

class WinApps : public QObject {
    Q_OBJECT
    /// uQexec is installed (`uqexec` on the PATH; $UQPORTAL_UQEXEC for tests, "" = not).
    Q_PROPERTY(bool available READ available CONSTANT)

public:
    explicit WinApps(QObject *parent = nullptr);
    bool available() const { return !m_program.isEmpty(); }

    /// winapps::entries for `path` with the apps installed now.
    Q_INVOKABLE QVariantList entriesFor(const QString &path, bool isDir, bool here) const;
    /// Starts an entry's command. "" when it started; a sentence when it couldn't. A quick
    /// entry reports later through `finished`.
    Q_INVOKABLE QString run(const QVariantMap &entry);

signals:
    /// A quick entry ended: `error` "" and `note` what it did, or `error` set.
    void finished(const QString &error, const QString &note);

private:
    QString m_program;
};

} // namespace uqportal
