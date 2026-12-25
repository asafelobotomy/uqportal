#include "jobs.h"

#include "archivefs.h"
#include "packing.h"
#include "fileops.h"
#include "journal.h"
#include "places.h"
#include "removal.h"
#include "trash.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QSet>
#include <QTemporaryDir>
#include <QThread>
#include <QtConcurrent/QtConcurrentRun>

namespace uqportal {

using transfer::Step;

namespace {

constexpr int kUndoDepth = 30;

/// How fast a job writes: bytes a second over the last few seconds, evened out so the time left
/// doesn't jump with every block. Time spent paused doesn't count.
class Pace {
public:
    Pace() { m_clock.start(); }
    void rested() { m_clock.restart(); m_fresh = true; }
    double at(qint64 done)
    {
        const qint64 ms = m_clock.elapsed();
        if (m_fresh) {
            m_fresh = false;
            m_last = done;
            m_clock.restart();
            return m_rate;
        }
        if (ms < 400)
            return m_rate;
        const double now = double(done - m_last) * 1000.0 / double(ms);
        m_rate = m_rate <= 0 ? now : m_rate * 0.7 + now * 0.3;
        m_last = done;
        m_clock.restart();
        return m_rate;
    }

private:
    QElapsedTimer m_clock;
    qint64 m_last = 0;
    double m_rate = 0;
    bool m_fresh = true;
};

/// "Copying ", and for the undo list "Copy of ".
QString doing(int kind)
{
    static const char *const verbs[] = {"Copying ", "Moving ", "Unpacking ", "Packing ", "Opening ", "Putting back ", "Deleting ", "Deleting ", "Emptying the trash"};
    return QString::fromLatin1(verbs[kind]);
}

QString didIt(int kind)
{
    static const char *const nouns[] = {"Copy of ", "Move of ", "Unpacking of ", "Packing of ", "Opening of ", "Putting back "};
    return QString::fromLatin1(nouns[kind]);
}

} // namespace

Jobs::Jobs(QObject *parent) : QObject(parent) {}

Jobs::~Jobs()
{
    m_queue.clear();
    cancel();
    m_future.waitForFinished();
}

void Jobs::transfer(const QStringList &paths, const QString &folder, bool move)
{
    if (!paths.isEmpty())
        add({paths, folder, move ? Plan::Move : Plan::Copy, {}, {}});
}

void Jobs::duplicate(const QStringList &paths)
{
    if (!paths.isEmpty())
        add({paths, QFileInfo(paths.first()).absolutePath(), Plan::Copy, {}, {}}); // beside itself: both kept, nothing asked
}

QString Jobs::link(const QStringList &paths, const QString &folder)
{
    const transfer::Result r = transfer::link(paths, folder);
    if (!r.steps.isEmpty())
        remember(QStringLiteral("Link to ") + countOf(r.steps.size(), QFileInfo(r.steps.first().from).fileName()), r.steps,
                 [this, paths, folder] { return link(paths, folder); });
    QStringList links;
    for (const Step &s : r.steps)
        links << s.to;
    if (!links.isEmpty())
        emit made(links, folder);
    return r.error;
}

void Jobs::extract(const QStringList &paths, const QString &folder)
{
    for (const QString &p : paths)
        add({{p}, folder, Plan::Extract, {}, {}});
}

void Jobs::extractPicked(const QStringList &picked, const QString &folder)
{
    std::optional<archivefs::Address> first = archivefs::parse(picked.value(0));
    if (!first)
        return;
    Plan plan{{first->archive}, folder, Plan::Extract, {}, {}};
    for (const QString &p : picked) {
        const std::optional<archivefs::Address> a = archivefs::parse(p);
        if (a && a->archive == first->archive && !a->inner.isEmpty())
            plan.picked << a->inner;
        else if (a && a->archive == first->archive) {
            plan.picked.clear(); // the top: all of it
            break;
        }
    }
    add(plan);
}

void Jobs::openFromArchive(const QString &address)
{
    const std::optional<archivefs::Address> a = archivefs::parse(address);
    if (a && !a->inner.isEmpty())
        add({{a->archive}, address, Plan::Open, {}, {a->inner}});
}

void Jobs::unlock(const QString &archive, const QString &password)
{
    archivefs::setPassword(archive, password);
    const QList<Plan> waiting = std::exchange(m_locked, {});
    for (const Plan &p : waiting) {
        if (p.paths.value(0) == archive)
            add(p);
        else
            m_locked << p;
    }
}

void Jobs::dropLocked(const QString &archive)
{
    m_locked.removeIf([&](const Plan &p) { return p.paths.value(0) == archive; });
}

bool Jobs::triedPassword(const QString &archive) const { return archivefs::hasPassword(archive); }

void Jobs::pack(const QStringList &paths, const QString &folder, const QString &name)
{
    if (!paths.isEmpty())
        add({paths, folder, Plan::Pack, name, {}});
}

bool Jobs::unpacks(const QString &path) const { return archive::handles(path); }
QStringList Jobs::packFormats() const { return archive::formats(); }

void Jobs::add(const Plan &plan)
{
    m_queue.append(plan);
    if (m_running)
        emit busyChanged(); // one more waiting
    else
        startNext();
}

void Jobs::startNext()
{
    if (m_queue.isEmpty()) {
        m_running = false;
        m_progress = -1;
        m_rate = 0;
        m_left = -1;
        m_label.clear();
        setPaused(false);
        emit busyChanged();
        emit progressChanged();
        return;
    }
    const Plan plan = m_queue.takeFirst();
    m_running = true;
    m_cancel = false;
    m_progress = -1;
    m_rate = 0;
    m_left = -1;
    m_label = doing(plan.kind) + (plan.kind == Plan::Empty ? QString() : plan.kind == Plan::Pack ? QStringLiteral("“%1”").arg(plan.name)
                                  : plan.kind == Plan::Open ? QStringLiteral("“%1”").arg(plan.picked.first().section(QLatin1Char('/'), -1))
                                      : countOf(plan.paths.size(), QFileInfo(plan.paths.first()).fileName()));
    emit busyChanged();
    emit progressChanged();

    m_future = QtConcurrent::run([this, plan] {
        transfer::Hooks hooks;
        Pace pace;
        // Paused: the job waits here, between two blocks, until it may go on or is stopped.
        hooks.cancelled = [this, &pace] {
            while (m_paused && !m_cancel) {
                pace.rested();
                QThread::msleep(60);
            }
            return m_cancel.load();
        };
        hooks.ask = [this](const transfer::Conflict &c) { return ask(c); };
        QElapsedTimer since;
        since.start();
        const QString verb = doing(plan.kind);
        hooks.progress = [this, &since, &pace, verb](qint64 done, qint64 total, const QString &name) {
            // Ten times a second is as often as a bar needs to move.
            if (since.elapsed() < 100 && (done < total || total == 0))
                return;
            since.restart();
            const double p = total > 0 ? double(done) / double(total) : -1;
            const double rate = pace.at(done);
            const int left = rate > 0 && total > done ? int((double(total - done) / rate) + 0.5) : -1;
            QMetaObject::invokeMethod(this, [this, p, rate, left, label = verb.endsWith(QLatin1Char(' ')) ? verb + QStringLiteral("“%1”").arg(name) : verb] {
                m_progress = p;
                m_rate = rate;
                m_left = left;
                m_label = label;
                emit progressChanged();
            }, Qt::QueuedConnection);
        };
        transfer::Result r;
        QString opened;
        bool locked = false;
        if (plan.kind == Plan::Open) {
            QTemporaryDir tmp(QDir::tempPath() + QStringLiteral("/uqportal-XXXXXX"));
            tmp.setAutoRemove(false);
            r = tmp.isValid() ? archivefs::unpack(plan.paths.first(), plan.picked, tmp.path(), hooks, &locked)
                              : transfer::Result{QStringLiteral("Couldn't make a folder in %1 to open it from.").arg(QDir::tempPath()), {}, false, 0};
            if (!r.steps.isEmpty())
                opened = r.steps.first().to;
            else if (tmp.isValid())
                QDir(tmp.path()).removeRecursively();
            r.steps.clear();
        } else if (plan.kind == Plan::Extract) {
            r = archivefs::unpack(plan.paths.first(), plan.picked, plan.folder, hooks, &locked);
        } else if (plan.kind == Plan::Pack) {
            r = archive::pack(plan.paths, plan.folder, plan.name, hooks);
        } else if (plan.kind >= Plan::Remove) {
            r = removal::run(plan.kind == Plan::Remove ? removal::What::Paths
                             : plan.kind == Plan::Erase ? removal::What::FromTrash : removal::What::WholeTrash, plan.paths, hooks);
        } else if (plan.kind == Plan::Copy && !plan.name.isEmpty()) {
            r = transfer::copyAs(plan.paths.first(), plan.folder, plan.name, hooks);
        } else {
            if (plan.kind == Plan::PutBack)
                hooks.ask = [](const transfer::Conflict &) { return transfer::Choice{transfer::Action::Replace, true}; };
            r = transfer::run(plan.paths, plan.folder, plan.kind == Plan::Move, hooks);
        }
        QMetaObject::invokeMethod(this, [this, r, plan, opened, locked] {
            if (locked) {
                m_locked << plan;
                emit needsPassword(plan.paths.first(), archivefs::hasPassword(plan.paths.first()));
                emit finished(QString(), plan.folder, QString());
                startNext();
                return;
            }
            if (!opened.isEmpty())
                emit unpackedToOpen(plan.folder, opened, QMimeDatabase().mimeTypeForFile(opened).name());
            if (!r.steps.isEmpty()) {
                qsizetype made = 0;
                QString first;
                for (const Step &s : r.steps) {
                    if (s.kind == Step::Trashed)
                        continue;
                    if (made++ == 0)
                        first = QFileInfo(s.to).fileName();
                }
                m_redoing = plan.again;
                remember(didIt(plan.kind) + countOf(made, first), r.steps, [this, plan] {
                    Plan p = plan;
                    p.again = true;
                    add(p);
                    return QString();
                });
                m_redoing = false;
                QStringList paths;
                for (const Step &s : r.steps)
                    if (s.kind != Step::Trashed)
                        paths << s.to;
                if (plan.kind != Plan::Open && !paths.isEmpty())
                    emit this->made(paths, plan.folder);
            }
            QString note;
            if (r.cancelled)
                note = plan.kind >= Plan::Remove ? QStringLiteral("Stopped. What was already deleted is gone.")
                       : r.steps.isEmpty() ? QStringLiteral("Stopped. Nothing was changed.")
                                        : QStringLiteral("Stopped. What was already done stays; Ctrl+Z takes it back.");
            else if (r.skipped > 0)
                note = QStringLiteral("Skipped %1.").arg(r.skipped == 1 ? QStringLiteral("1 item")
                                                                         : QStringLiteral("%1 items").arg(r.skipped));
            emit finished(r.error, plan.folder, note);
            startNext();
        }, Qt::QueuedConnection);
    });
}

transfer::Choice Jobs::ask(const transfer::Conflict &c)
{
    QMutexLocker lock(&m_lock);
    m_hasAnswer = false;
    QMetaObject::invokeMethod(this, [this, c] {
        if (m_cancel) // stopped before the question could show
            return;
        m_conflict = {{QStringLiteral("name"), c.name},
                      {QStringLiteral("dir"), c.dir},
                      {QStringLiteral("merge"), c.merge},
                      {QStringLiteral("sourceSize"), c.sourceSize},
                      {QStringLiteral("targetSize"), c.targetSize},
                      {QStringLiteral("sourceTime"), c.sourceTime.toMSecsSinceEpoch()},
                      {QStringLiteral("targetTime"), c.targetTime.toMSecsSinceEpoch()},
                      {QStringLiteral("left"), c.left}};
        emit conflictChanged();
    }, Qt::QueuedConnection);
    while (!m_hasAnswer)
        m_answered.wait(&m_lock);
    return m_answer;
}

void Jobs::answer(const QString &action, bool all)
{
    if (m_conflict.isEmpty())
        return;
    m_conflict.clear();
    emit conflictChanged();
    QMutexLocker lock(&m_lock);
    m_answer.all = all;
    m_answer.action = action == QLatin1String("replace") ? transfer::Action::Replace
        : action == QLatin1String("skip") ? transfer::Action::Skip
        : action == QLatin1String("cancel") ? transfer::Action::Cancel
        : action == QLatin1String("merge") ? transfer::Action::Merge
                                            : transfer::Action::KeepBoth;
    m_hasAnswer = true;
    m_answered.wakeAll();
}

void Jobs::setPaused(bool on)
{
    if (m_paused.exchange(on) != on)
        emit pausedChanged();
}

void Jobs::cancel()
{
    m_cancel = true;
    setPaused(false);
    // A job waiting on a question is answered with Cancel.
    {
        QMutexLocker lock(&m_lock);
        m_answer = {transfer::Action::Cancel, false};
        m_hasAnswer = true;
        m_answered.wakeAll();
    }
    if (!m_conflict.isEmpty()) {
        m_conflict.clear();
        emit conflictChanged();
    }
}

void Jobs::remember(const QString &label, const QList<Step> &steps, const std::function<QString()> &again)
{
    // Something new was done: what was undone before it can no longer be done again.
    if (!m_redoing)
        m_redo.clear();
    m_undo.append({label, steps, again});
    while (m_undo.size() > kUndoDepth)
        m_undo.removeFirst();
    emit undoChanged();
}

QString Jobs::undo()
{
    if (m_undo.isEmpty())
        return QStringLiteral("There's nothing to undo.");
    if (m_running)
        return QStringLiteral("Wait for the copy to finish, or stop it, before undoing.");
    const Done last = m_undo.takeLast();
    if (last.again)
        m_redo.append(last);
    emit undoChanged();
    return journal::undo(last.steps);
}

QString Jobs::redo()
{
    if (m_redo.isEmpty())
        return QStringLiteral("There's nothing to redo.");
    if (m_running)
        return QStringLiteral("Wait for the copy to finish, or stop it, before redoing.");
    const Done next = m_redo.takeLast();
    emit undoChanged();
    m_redoing = true;
    const QString err = next.again();
    m_redoing = false;
    return err;
}

} // namespace uqportal
