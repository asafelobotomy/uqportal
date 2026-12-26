// The file jobs a window asks for, one after another and away from its thread: copy and move
// (transfer.h) with progress, a question for every name clash and Cancel; rename, new file, new
// folder and trash; and Undo for the lot (journal.h). One Jobs serves every window, so a copy
// started in one dialog shows its progress in the next. Unpacking and packing archives
// (packing.h) wait in the same line. Qt Core and Concurrent only.
#pragma once

#include "transfer.h"

#include <QFuture>
#include <QMutex>
#include <QObject>
#include <QVariantMap>
#include <QWaitCondition>
#include <atomic>
#include <functional>

namespace uqportal {

class Jobs : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int waiting READ waiting NOTIFY busyChanged)
    /// 0…1, or -1 while the size isn't known.
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    /// "Copying “x.iso”".
    Q_PROPERTY(QString label READ label NOTIFY progressChanged)
    /// The name clash waiting for answer(): name, dir, sourceSize, targetSize, sourceTime (ms),
    /// targetTime, left; empty when there is none.
    Q_PROPERTY(QVariantMap conflict READ conflict NOTIFY conflictChanged)
    /// What Undo would take back ("Move of 3 items"), or "".
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY undoChanged)
    /// What Redo would do again (the last thing undone), or "".
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY undoChanged)
    /// Bytes a second the running job writes (smoothed; 0 while not known), and the seconds it
    /// still needs at that pace (-1 while not known).
    Q_PROPERTY(double rate READ rate NOTIFY progressChanged)
    Q_PROPERTY(int secondsLeft READ secondsLeft NOTIFY progressChanged)
    /// The running job waits after the block it is writing until this is false again.
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)

public:
    explicit Jobs(QObject *parent = nullptr);
    ~Jobs() override;

    bool busy() const { return m_running; }
    int waiting() const { return int(m_queue.size()); }
    double progress() const { return m_progress; }
    QString label() const { return m_label; }
    QVariantMap conflict() const { return m_conflict; }
    QString undoLabel() const { return m_undo.isEmpty() ? QString() : m_undo.last().label; }
    QString redoLabel() const { return m_redo.isEmpty() ? QString() : m_redo.last().label; }
    double rate() const { return m_rate; }
    int secondsLeft() const { return m_left; }
    bool paused() const { return m_paused; }
    void setPaused(bool on);

    /// Queues a copy (or, with `move`, a move) of `paths` into `folder`; `finished` says how
    /// it went.
    Q_INVOKABLE void transfer(const QStringList &paths, const QString &folder, bool move);
    /// A copy of each beside it, under a free name ("x (copy).txt"): nothing is asked.
    Q_INVOKABLE void duplicate(const QStringList &paths);
    /// An earlier version (versions.h) back into `folder`, where it was: what has its name now goes
    /// to the trash first, without asking. Undo brings that back.
    Q_INVOKABLE void putBack(const QString &path, const QString &folder) { add({{path}, folder, Plan::PutBack, {}, {}}); }
    /// A copy of `path` in `folder` called `name`, or "name (copy)" when that is taken.
    Q_INVOKABLE void copyAs(const QString &path, const QString &folder, const QString &name)
    {
        add({{path}, folder, Plan::Copy, name, {}});
    }
    /// A symbolic link to each in `folder` (transfer::link); "" or the problem. Ctrl+Z takes them away.
    Q_INVOKABLE QString link(const QStringList &paths, const QString &folder);
    /// Queues the unpacking of each archive in `paths` into `folder` (packing.h).
    Q_INVOKABLE void extract(const QStringList &paths, const QString &folder);
    /// Queues taking `picked` (addresses in one archive, archivefs.h) out into `folder`, each
    /// under its own name; the archive's top address takes out all of it. `folder` is made
    /// when it isn't there.
    Q_INVOKABLE void extractPicked(const QStringList &picked, const QString &folder);
    /// Takes the file at `address` (in an archive) out into a folder of its own in /tmp, and
    /// then says so with unpackedToOpen(). Nothing to undo.
    Q_INVOKABLE void openFromArchive(const QString &address);
    /// The password for `archive` (needsPassword): what waited for it is queued again. The
    /// password stays in memory for this run only (archivefs::setPassword).
    Q_INVOKABLE void unlock(const QString &archive, const QString &password);
    /// What waited for the password of `archive` is dropped (the question was closed).
    Q_INVOKABLE void dropLocked(const QString &archive);
    /// Whether a password was given for `archive` already (so a "locked" means a wrong one).
    Q_INVOKABLE bool triedPassword(const QString &archive) const;
    /// Queues the packing of `paths` into a new archive `name` ("x.zip", "x.tar.gz", …) in `folder`.
    Q_INVOKABLE void pack(const QStringList &paths, const QString &folder, const QString &name);
    /// Whether `path` is named like an archive extract() can unpack.
    Q_INVOKABLE bool unpacks(const QString &path) const;
    /// The archive endings pack() writes: "zip", "tar.gz", …
    Q_INVOKABLE QStringList packFormats() const;
    /// Stops the running job after the block it is writing; what it finished stays (and can be
    /// undone), the half-written item is removed.
    Q_INVOKABLE void cancel();
    /// Answers `conflict`: "replace", "keep", "skip" or "cancel"; `all` for the rest of the job.
    Q_INVOKABLE void answer(const QString &action, bool all);

    /// These four return "" on success, else why not, and can be undone.
    Q_INVOKABLE QString rename(const QString &path, const QString &name);
    /// Renames each of `paths` to the name at its place in `names`, as one thing to undo.
    /// Nothing is renamed unless every name is free; it stops at the first that fails.
    Q_INVOKABLE QString renameMany(const QStringList &paths, const QStringList &names);
    /// `from`: a template file to start as a copy of.
    Q_INVOKABLE QString newFile(const QString &folder, const QString &name, const QString &from = QString());
    Q_INVOKABLE QString newFolder(const QString &folder, const QString &name);
    /// A new file holding `data` (a copied picture or text, pasted), under `name` or, when that
    /// is taken, "name (copy)". "" on success; `made` names it.
    Q_INVOKABLE QString newFileWith(const QString &folder, const QString &name, const QByteArray &data);
    Q_INVOKABLE QString trash(const QStringList &paths);

    /// From the trash (paths under its files/): back to where each was. "" on success. A thing
    /// whose old place is taken, or whose record is lost, stays in the trash and is named.
    Q_INVOKABLE QString restore(const QStringList &inTrash);
    /// Deletes things in the trash for good, as a job like a copy (it shows, and can be stopped;
    /// finished() says what couldn't be deleted). These three can't be undone.
    Q_INVOKABLE QString erase(const QStringList &inTrash);
    Q_INVOKABLE QString emptyTrash();
    /// Deletes `paths` for good (Shift+Delete, or Delete in a network folder, which has no trash).
    /// A link goes, never what it points to. Refuses everything when one of them is "/", right
    /// under "/" or the home folder: that is the "" or the reason it returns at once.
    Q_INVOKABLE QString removeForGood(const QStringList &paths);

    /// Takes back the last thing done here. "" on success, else what couldn't be taken back.
    Q_INVOKABLE QString undo();
    /// Does the last thing undone again, as it was asked for then (a copy asks again about a
    /// name that is taken). "" on success. Anything new done since drops what could be redone.
    Q_INVOKABLE QString redo();

signals:
    void busyChanged();
    void progressChanged();
    void conflictChanged();
    void undoChanged();
    void pausedChanged();
    /// What a job or a change just put into `folder` (copies, moved things, what was unpacked,
    /// a new archive): the views of that folder pick them.
    void made(const QStringList &paths, const QString &folder);
    /// `error` is "" when everything was copied or moved; `note` says what was skipped or that
    /// it was cancelled.
    void finished(const QString &error, const QString &folder, const QString &note);
    /// Unpacking `archive` stopped at its password; unlock() goes on, dropLocked() gives up.
    /// `wrong` when the one given didn't open it.
    void needsPassword(const QString &archive, bool wrong);
    /// openFromArchive(`address`)'s file is ready at `path`.
    void unpackedToOpen(const QString &address, const QString &path, const QString &mime);

private:
    struct Plan {
        enum Kind { Copy, Move, Extract, Pack, Open, PutBack, Remove, Erase, Empty };
        QStringList paths;
        QString folder; // Open: the address the file has in the archive
        Kind kind = Copy;
        QString name;       // Pack: the archive to make; Copy: the copy's name, or its own
        QStringList picked; // Extract, Open: the things in the archive (archivefs.h), or all of it
        bool again = false; // asked for by redo()
    };
    struct Done {
        QString label;
        QList<transfer::Step> steps;
        std::function<QString()> again; // how redo() does it once more
    };
    void add(const Plan &plan);
    void startNext();
    void remember(const QString &label, const QList<transfer::Step> &steps, const std::function<QString()> &again);
    static QString countOf(qsizetype n, const QString &one);
    transfer::Choice ask(const transfer::Conflict &c);

    QList<Plan> m_queue;
    QList<Plan> m_locked; // waiting for a password
    QList<Done> m_undo;
    QList<Done> m_redo;
    bool m_redoing = false; // remember() is being called for something redo() started
    double m_rate = 0;
    int m_left = -1;
    std::atomic_bool m_paused{false};
    QFuture<void> m_future;
    bool m_running = false;
    double m_progress = -1;
    QString m_label;
    QVariantMap m_conflict;
    std::atomic_bool m_cancel{false};
    // The job's thread waits here for answer().
    QMutex m_lock;
    QWaitCondition m_answered;
    bool m_hasAnswer = false;
    transfer::Choice m_answer;
};

} // namespace uqportal
