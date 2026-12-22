#include "jobs.h"

#include "archivefs.h"
#include "packing.h"
#include "fileops.h"
#include "journal.h"
#include "places.h"
#include "trash.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QSet>
#include <QTemporaryDir>
#include <QtConcurrent/QtConcurrentRun>

namespace uqportal {

using transfer::Step;

namespace {

constexpr int kUndoDepth = 30;

QString countOf(qsizetype n, const QString &one)
{
    return n == 1 ? QStringLiteral("“%1”").arg(one) : QStringLiteral("%1 items").arg(n);
}

/// "Copying ", and for the undo list "Copy of ".
QString doing(int kind)
{
    static const char *const verbs[] = {"Copying ", "Moving ", "Unpacking ", "Packing ", "Opening ", "Putting back "};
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
        remember(QStringLiteral("Link to ") + countOf(r.steps.size(), QFileInfo(r.steps.first().from).fileName()), r.steps);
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
        m_label.clear();
        emit busyChanged();
        emit progressChanged();
        return;
    }
    const Plan plan = m_queue.takeFirst();
    m_running = true;
    m_cancel = false;
    m_progress = -1;
    m_label = doing(plan.kind) + (plan.kind == Plan::Pack ? QStringLiteral("“%1”").arg(plan.name)
                                  : plan.kind == Plan::Open ? QStringLiteral("“%1”").arg(plan.picked.first().section(QLatin1Char('/'), -1))
                                      : countOf(plan.paths.size(), QFileInfo(plan.paths.first()).fileName()));
    emit busyChanged();
    emit progressChanged();

    m_future = QtConcurrent::run([this, plan] {
        transfer::Hooks hooks;
        hooks.cancelled = [this] { return m_cancel.load(); };
        hooks.ask = [this](const transfer::Conflict &c) { return ask(c); };
        QElapsedTimer since;
        since.start();
        const QString verb = doing(plan.kind);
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
                remember(didIt(plan.kind) + countOf(made, first), r.steps);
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

QString Jobs::removeForGood(const QStringList &paths)
{
    const QString home = QDir::cleanPath(QDir::homePath());
    for (const QString &p : paths) {
        const QString clean = QDir::cleanPath(p);
        if (!QDir::isAbsolutePath(clean) || clean == home || clean.lastIndexOf(QLatin1Char('/')) == 0)
            return QStringLiteral("uQportal doesn't delete “%1” for good.").arg(clean);
    }
    QStringList failed;
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        const bool ok = fi.isDir() && !fi.isSymLink() ? QDir(p).removeRecursively() : QFile::remove(p);
        if (!ok)
            failed << fi.fileName();
    }
    emit undoChanged(); // nothing new to undo, but the folder changed: views of it read it again
    return failed.isEmpty() ? QString()
                            : QStringLiteral("Couldn't delete %1.").arg(countOf(failed.size(), failed.first()));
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
