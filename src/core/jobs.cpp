#include "jobs.h"

#include "fileops.h"
#include "journal.h"
#include "places.h"
#include "trash.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>

namespace uqportal {

using transfer::Step;

namespace {

constexpr int kUndoDepth = 30;

QString countOf(qsizetype n, const QString &one)
{
    return n == 1 ? QStringLiteral("“%1”").arg(one) : QStringLiteral("%1 items").arg(n);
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
    if (paths.isEmpty())
        return;
    m_queue.append({paths, folder, move});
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
        m_label.clear();
        emit busyChanged();
        emit progressChanged();
        return;
    }
    const Plan plan = m_queue.takeFirst();
    m_running = true;
    m_cancel = false;
    m_progress = -1;
    m_label = (plan.move ? QStringLiteral("Moving ") : QStringLiteral("Copying "))
        + countOf(plan.paths.size(), QFileInfo(plan.paths.first()).fileName());
    emit busyChanged();
    emit progressChanged();

    m_future = QtConcurrent::run([this, plan] {
        transfer::Hooks hooks;
        hooks.cancelled = [this] { return m_cancel.load(); };
        hooks.ask = [this](const transfer::Conflict &c) { return ask(c); };
        QElapsedTimer since;
        since.start();
        const QString verb = plan.move ? QStringLiteral("Moving ") : QStringLiteral("Copying ");
        hooks.progress = [this, &since, verb](qint64 done, qint64 total, const QString &name) {
            // Ten times a second is as often as a bar needs to move.
            if (since.elapsed() < 100 && done < total)
                return;
            since.restart();
            const double p = total > 0 ? double(done) / double(total) : -1;
            QMetaObject::invokeMethod(this, [this, p, label = verb + QStringLiteral("“%1”").arg(name)] {
                m_progress = p;
                m_label = label;
                emit progressChanged();
            }, Qt::QueuedConnection);
        };
        const transfer::Result r = transfer::run(plan.paths, plan.folder, plan.move, hooks);
        QMetaObject::invokeMethod(this, [this, r, plan] {
            if (!r.steps.isEmpty()) {
                qsizetype made = 0;
                QString first;
                for (const Step &s : r.steps) {
                    if (s.kind == Step::Trashed)
                        continue;
                    if (made++ == 0)
                        first = QFileInfo(s.to).fileName();
                }
                remember((plan.move ? QStringLiteral("Move of ") : QStringLiteral("Copy of ")) + countOf(made, first),
                         r.steps);
            }
            QString note;
            if (r.cancelled)
                note = r.steps.isEmpty() ? QStringLiteral("Stopped. Nothing was changed.")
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
                                            : transfer::Action::KeepBoth;
    m_hasAnswer = true;
    m_answered.wakeAll();
}

void Jobs::cancel()
{
    m_cancel = true;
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

void Jobs::remember(const QString &label, const QList<Step> &steps)
{
    m_undo.append({label, steps});
    while (m_undo.size() > kUndoDepth)
        m_undo.removeFirst();
    emit undoChanged();
}

QString Jobs::rename(const QString &path, const QString &name)
{
    const QFileInfo fi(path);
    const QString err = FileOps().rename(path, name);
    if (err.isEmpty() && fi.fileName() != name)
        remember(QStringLiteral("Rename of “%1”").arg(fi.fileName()),
                 {{Step::Moved, path, fi.absolutePath() + QLatin1Char('/') + name, -1, {}}});
    return err;
}

QString Jobs::renameMany(const QStringList &paths, const QStringList &names)
{
    if (paths.size() != names.size())
        return QStringLiteral("Couldn't rename: the list changed meanwhile.");
    // Every new name must be good and free before anything moves.
    QSet<QString> targets;
    for (int i = 0; i < paths.size(); ++i) {
        const QFileInfo fi(paths.at(i));
        const QString bad = nameProblem(names.at(i));
        if (!bad.isEmpty())
            return bad;
        const QString dest = fi.absolutePath() + QLatin1Char('/') + names.at(i);
        if (targets.contains(dest))
            return QStringLiteral("Two of them would be called “%1”.").arg(names.at(i));
        targets.insert(dest);
        if (dest != fi.absoluteFilePath() && QFileInfo::exists(dest))
            return QStringLiteral("“%1” is already here.").arg(names.at(i));
    }
    QList<Step> steps;
    QString err;
    for (int i = 0; i < paths.size() && err.isEmpty(); ++i) {
        const QFileInfo fi(paths.at(i));
        if (fi.fileName() == names.at(i))
            continue;
        err = FileOps().rename(paths.at(i), names.at(i));
        if (err.isEmpty())
            steps << Step{Step::Moved, paths.at(i), fi.absolutePath() + QLatin1Char('/') + names.at(i), -1, {}};
    }
    if (!steps.isEmpty())
        remember(QStringLiteral("Rename of ") + countOf(steps.size(), QFileInfo(steps.first().from).fileName()), steps);
    return err;
}

QString Jobs::newFile(const QString &folder, const QString &name, const QString &from)
{
    const QString err = FileOps().newFile(folder, name, from);
    if (err.isEmpty())
        remember(QStringLiteral("New file “%1”").arg(name), {{Step::Created, QString(), QDir(folder).filePath(name), -1, {}}});
    return err;
}

QString Jobs::newFolder(const QString &folder, const QString &name)
{
    const QString err = Fs().makeFolder(folder, name);
    if (err.isEmpty())
        remember(QStringLiteral("New folder “%1”").arg(name),
                 {{Step::Created, QString(), QDir(folder).filePath(name), -1, {}}});
    return err;
}

QString Jobs::trash(const QStringList &paths)
{
    QList<Step> steps;
    QStringList failed;
    for (const QString &p : paths) {
        if (!journal::trash(p, &steps))
            failed << QFileInfo(p).fileName();
    }
    if (!steps.isEmpty())
        remember(QStringLiteral("Move to trash of ") + countOf(steps.size(), QFileInfo(steps.first().from).fileName()),
                 steps);
    if (failed.isEmpty())
        return QString();
    return QStringLiteral("Couldn't move %1 to the trash.").arg(countOf(failed.size(), failed.first()));
}

QString Jobs::restore(const QStringList &inTrash)
{
    QStringList taken, lost;
    for (const QString &p : inTrash) {
        const QString original = trash::originalOf(p);
        if (original.isEmpty())
            lost << QFileInfo(p).fileName();
        else if (!journal::restore(p, original))
            taken << QFileInfo(original).fileName();
    }
    if (!taken.isEmpty())
        return QStringLiteral("%1 wasn't put back: something else has its name now. Move that away and try again.")
            .arg(countOf(taken.size(), taken.first()));
    if (!lost.isEmpty())
        return QStringLiteral("The trash no longer knows where %1 came from. Cut it and paste it where you want it.")
            .arg(countOf(lost.size(), lost.first()));
    return QString();
}

QString Jobs::erase(const QStringList &inTrash)
{
    QStringList failed;
    for (const QString &p : inTrash)
        if (!trash::erase(p))
            failed << QFileInfo(p).fileName();
    return failed.isEmpty() ? QString()
                            : QStringLiteral("Couldn't delete %1.").arg(countOf(failed.size(), failed.first()));
}

QString Jobs::emptyTrash()
{
    const int left = trash::emptyAll();
    return left == 0 ? QString() : QStringLiteral("Couldn't delete %1 from the trash.").arg(countOf(left, QStringLiteral("one item")));
}

QString Jobs::undo()
{
    if (m_undo.isEmpty())
        return QStringLiteral("There's nothing to undo.");
    if (m_running)
        return QStringLiteral("Wait for the copy to finish, or stop it, before undoing.");
    const Done last = m_undo.takeLast();
    emit undoChanged();
    return journal::undo(last.steps);
}

} // namespace uqportal
