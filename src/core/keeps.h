// What the person keeps to come back to: starred files and folders (the Starred place, GNOME
// Files' and Finder's favourites) and saved searches. Both are plain files in
// $XDG_STATE_HOME/uqportal (UQPORTAL_KEEPS names another folder, for tests): `starred` has one
// path a line, newest first; `searches` one search a line, its fields split by tabs. Qt Core only.
#pragma once

#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace uqportal {

struct FileItem;

namespace starred {

inline const QString kPlace = QStringLiteral("starred:");

/// The file the stars are kept in.
QString statePath();
/// The starred paths, newest first.
QStringList paths();
/// The starred things that are still there, as the list shows them (`where` is their folder).
QList<FileItem> items();

} // namespace starred

namespace searches {

/// A search to run again: the folder it looks in, the words, and the narrowing (narrow.h).
struct Saved {
    QString name, folder, text, kind, when, size;
    bool operator==(const Saved &o) const = default;
};

QList<Saved> parse(const QString &text);
QString format(const QList<Saved> &all);
/// "report in Documents, pictures, this week": what a search is called when it is saved.
QString nameFor(const Saved &s, const QString &home);

} // namespace searches

/// Both, for the windows (App.keeps): `revision` goes up when either changes, also from
/// another window or the file picker.
class Keeps : public QObject {
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int stars READ stars NOTIFY changed)

public:
    explicit Keeps(QObject *parent = nullptr);

    int revision() const { return m_revision; }
    int stars() const { return int(m_starred.size()); }
    Q_INVOKABLE bool starred(const QString &path) const { return m_starred.contains(path); }
    /// Stars (or takes the star off) each path; "" or why it couldn't be kept.
    Q_INVOKABLE QString star(const QStringList &paths, bool on);
    /// [{name, folder, text, kind, when, size}], newest first.
    Q_INVOKABLE QVariantList searches() const;
    /// Keeps a search ({folder, text, kind, when, size}) under the name it gets; one of the same
    /// name is replaced. Returns the name, or "" when it couldn't be kept.
    Q_INVOKABLE QString saveSearch(const QVariantMap &search);
    Q_INVOKABLE void forgetSearch(const QString &name);

signals:
    void changed();

private:
    void read();
    QSet<QString> m_starred;
    QList<searches::Saved> m_searches;
    QFileSystemWatcher m_watch;
    int m_revision = 0;
};

} // namespace uqportal
