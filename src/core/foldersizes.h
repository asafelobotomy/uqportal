// How much each folder holds, for the file manager's Size column, the grid and the preview on
// hover (`folder_sizes`: off, a number of levels, or all). A size is worked out only when a row
// asks for it, on idle threads, and kept in memory; nothing is asked of a network drive, and a
// count never crosses into another file system (a drive, a snapshot, /proc). QML reads it as
// `App.sizes` and reads `revision` so its bindings follow. Qt Core only.
#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>

#include <atomic>
#include <memory>

namespace uqportal {

namespace foldersizes {

struct Sum {
    qint64 bytes = 0;
    bool whole = true; // false: folders deeper than `levels`, or closed to us, were left out
};

/// The files in `folder` and in the folders below it, `levels` folders down with `folder` itself
/// as the first (0: all the way). Links count as nothing; paths in `skip` are not looked at.
Sum measure(const QString &folder, int levels, const QSet<QString> &skip, const std::atomic_bool &stop);

/// The levels a `folder_sizes` value asks for: -1 for off, 0 for all.
int levelsOf(const QString &setting);

} // namespace foldersizes

class FolderSizes : public QObject {
    Q_OBJECT
    /// Goes up when sizes come in, or are to be asked for again.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(bool on READ on NOTIFY changed)

public:
    explicit FolderSizes(QObject *parent = nullptr);
    ~FolderSizes() override;
    int revision() const { return m_revision; }
    bool on() const { return m_levels >= 0; }
    void setSetting(const QString &value);

    /// {known, bytes, whole} for `folder`; a size not known (or out of date) is worked out in
    /// the background, and an out-of-date one is given until then.
    Q_INVOKABLE QVariantMap of(const QString &folder);
    /// The bytes known for `folder` now, or -1; asks for them when they aren't.
    qint64 bytesOf(const QString &folder);
    /// Another folder is on show: sizes nobody looks at any more are dropped from the queue.
    Q_INVOKABLE void moved();
    /// Files changed (a job ended): every size is worked out again when next asked for.
    Q_INVOKABLE void outdate();

signals:
    void changed();
    /// Everything asked for has been worked out: the time to sort by it.
    void settled();

private:
    struct Known {
        foldersizes::Sum sum;
        int round = 0;
    };
    void next();
    void done(const QString &folder, int round, foldersizes::Sum sum);
    void dropWork();
    int m_levels = -1;
    int m_round = 1; // sizes from an earlier round are out of date
    int m_revision = 0;
    qint64 m_roundAt = 0;
    QHash<QString, Known> m_known;
    QStringList m_queue;
    QSet<QString> m_asked; // queued or being worked out
    int m_running = 0;
    std::shared_ptr<std::atomic_bool> m_stop;
    QThreadPool m_pool;
    QTimer m_tell; // changes told together
};

} // namespace uqportal
