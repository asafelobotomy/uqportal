#include "archive.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace uqportal::archive {

using transfer::Result;
using transfer::Step;

namespace {

const QStringList &readable()
{
    static const QStringList all = {
        QStringLiteral(".zip"),     QStringLiteral(".7z"),      QStringLiteral(".rar"),     QStringLiteral(".tar"),
        QStringLiteral(".tar.gz"),  QStringLiteral(".tgz"),     QStringLiteral(".tar.bz2"), QStringLiteral(".tbz2"),
        QStringLiteral(".tar.xz"),  QStringLiteral(".txz"),     QStringLiteral(".tar.zst"), QStringLiteral(".tzst"),
        QStringLiteral(".tar.lz4"), QStringLiteral(".tar.lz"),  QStringLiteral(".cab"),     QStringLiteral(".iso"),
        QStringLiteral(".cpio"),    QStringLiteral(".jar"),     QStringLiteral(".cbz"),     QStringLiteral(".cbr"),
        QStringLiteral(".cb7"),     QStringLiteral(".xar"),
    };
    return all;
}

/// The archive ending of `name` (".tar.gz" before ".gz"), or "".
QString ending(const QString &name)
{
    QString best;
    for (const QString &e : readable())
        if (name.size() > e.size() && name.endsWith(e, Qt::CaseInsensitive) && e.size() > best.size())
            best = e;
    return best;
}

QString tool() { return QStandardPaths::findExecutable(QStringLiteral("bsdtar")); }

QString quoted(const QString &name) { return QStringLiteral("“%1”").arg(name); }

/// bsdtar's last word on what went wrong, as a sentence of ours.
QString reason(const QString &err, const QString &name, bool unpacking)
{
    if (err.contains(QLatin1String("assphrase"), Qt::CaseInsensitive) || err.contains(QLatin1String("ncrypt")))
        return QStringLiteral("%1 is locked with a password, which uQportal can't open yet.").arg(quoted(name));
    if (err.contains(QLatin1String("No space left")))
        return QStringLiteral("There isn't enough room here for %1.").arg(quoted(name));
    if (err.contains(QLatin1String("Unrecognized archive format")))
        return QStringLiteral("%1 isn't an archive uQportal can read, or it is damaged.").arg(quoted(name));
    QString last;
    for (const QString &line : err.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        if (line.startsWith(QLatin1String("bsdtar: ")) && !line.contains(QLatin1String("Error exit delayed")))
            last = line.mid(8);
    const QString what = unpacking ? QStringLiteral("Couldn't unpack %1") : QStringLiteral("Couldn't make %1");
    return what.arg(quoted(name)) + (last.isEmpty() ? QStringLiteral(".") : QStringLiteral(": ") + last);
}

struct Ran {
    bool ok = false;
    bool cancelled = false;
    QString err;
};

/// Runs bsdtar; with -v it names each thing it handles on its error stream, which is counted
/// for `hooks.progress` against `total`.
Ran run(const QStringList &args, qint64 total, const QString &name, const transfer::Hooks &hooks)
{
    Ran r;
    const QString exe = tool();
    if (exe.isEmpty()) {
        r.err = QStringLiteral("bsdtar");
        return r;
    }
    QProcess p;
    p.setProgram(exe);
    p.setArguments(args);
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setReadChannel(QProcess::StandardError);
    p.start();
    qint64 done = 0;
    QByteArray tail;
    while (p.state() != QProcess::NotRunning || p.bytesAvailable() > 0) {
        if (hooks.cancelled && hooks.cancelled()) {
            p.kill();
            p.waitForFinished(5000);
            r.cancelled = true;
            return r;
        }
        if (p.bytesAvailable() == 0 && !p.waitForReadyRead(100))
            continue;
        const QByteArray out = p.readAllStandardError();
        done += out.count('\n');
        tail = (tail + out).right(4000);
        if (hooks.progress)
            hooks.progress(qMin(done, total), total, name);
    }
    tail = (tail + p.readAllStandardError()).right(4000);
    r.ok = p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    // The lines that aren't "x name" / "a name" are what it had to say.
    r.err = QString::fromLocal8Bit(tail);
    return r;
}

/// How many things `archive` holds, or 0 when it can't be listed.
qint64 countIn(const QString &archive, const transfer::Hooks &hooks)
{
    QProcess p;
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(tool(), {QStringLiteral("--passphrase"), QStringLiteral("-"), QStringLiteral("-tf"), archive});
    qint64 n = 0;
    while (p.state() != QProcess::NotRunning || p.bytesAvailable() > 0) {
        if (hooks.cancelled && hooks.cancelled()) {
            p.kill();
            p.waitForFinished(5000);
            return 0;
        }
        if (p.bytesAvailable() > 0 || p.waitForReadyRead(100))
            n += p.readAllStandardOutput().count('\n');
    }
    return n;
}

qint64 countOf(const QStringList &paths)
{
    qint64 n = 0;
    for (const QString &p : paths) {
        ++n;
        const QFileInfo fi(p);
        if (!fi.isDir() || fi.isSymLink())
            continue;
        QDirIterator it(p, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            ++n;
        }
    }
    return n;
}

/// A hidden name beside where the result will be, free.
QString partFor(const QString &folder, const QString &name)
{
    const QString base = QDir(folder).filePath(QStringLiteral(".") + name + QStringLiteral(".uqpart"));
    QString part = base;
    for (int n = 2; (QFileInfo::exists(part) || QFileInfo(part).isSymLink()) && n < 1000; ++n)
        part = base + QString::number(n);
    return part;
}

/// Removes a folder that bsdtar filled, read-only folders in it included.
void discard(const QString &dir)
{
    QDirIterator it(dir, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext())
        QFile::setPermissions(it.next(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QDir(dir).removeRecursively();
}

Result failed(const QString &error)
{
    Result r;
    r.error = error;
    return r;
}

} // namespace

bool handles(const QString &path) { return !ending(QFileInfo(path).fileName()).isEmpty(); }

QStringList formats()
{
    return {QStringLiteral("zip"), QStringLiteral("tar.gz"), QStringLiteral("tar.zst"), QStringLiteral("tar.xz"),
            QStringLiteral("7z")};
}

QString stem(const QString &name)
{
    const QString e = ending(name);
    return e.isEmpty() ? name : name.left(name.size() - e.size());
}

Result extract(const QString &archive, const QString &folder, const transfer::Hooks &hooks)
{
    const QString name = QFileInfo(archive).fileName();
    if (tool().isEmpty())
        return failed(QStringLiteral("Unpacking needs bsdtar (the libarchive package), which isn't installed."));
    if (!QFileInfo(folder).isWritable())
        return failed(QStringLiteral("Nothing can be unpacked here: this folder can't be changed."));
    const qint64 total = countIn(archive, hooks);
    const QString part = partFor(folder, stem(name));
    if (!QDir().mkdir(part))
        return failed(QStringLiteral("Couldn't unpack %1: this folder can't be written to.").arg(quoted(name)));
    // bsdtar itself refuses "..", absolute paths and writing through links (no -P here). A dash
    // as the password keeps it from asking on a terminal: a locked archive fails instead.
    const Ran ran = run({QStringLiteral("--passphrase"), QStringLiteral("-"), QStringLiteral("-xvf"), archive,
                         QStringLiteral("-C"), part},
                        total, name, hooks);
    Result r;
    if (!ran.ok) {
        discard(part);
        r.cancelled = ran.cancelled;
        if (!ran.cancelled)
            r.error = reason(ran.err, name, true);
        return r;
    }
    const QDir got(part);
    const QStringList tops = got.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    if (tops.isEmpty()) {
        discard(part);
        return failed(QStringLiteral("%1 is empty.").arg(quoted(name)));
    }
    // One thing at the top comes out as itself; several stay together in a folder.
    const bool single = tops.size() == 1;
    const QString to = QDir(folder).filePath(transfer::freeName(folder, single ? tops.first() : stem(name)));
    if (!QFile::rename(single ? got.filePath(tops.first()) : part, to)) {
        discard(part);
        return failed(QStringLiteral("Couldn't unpack %1: its contents couldn't be given a name here.").arg(quoted(name)));
    }
    if (single)
        QDir().rmdir(part);
    r.steps << Step{Step::Created, QString(), to, -1, {}};
    return r;
}

Result pack(const QStringList &paths, const QString &folder, const QString &name, const transfer::Hooks &hooks)
{
    if (tool().isEmpty())
        return failed(QStringLiteral("Making an archive needs bsdtar (the libarchive package), which isn't installed."));
    QStringList args = {QStringLiteral("-cvf")};
    const QString part = partFor(folder, name);
    args << part;
    const QString lower = name.toLower();
    if (lower.endsWith(QLatin1String(".zip")))
        args << QStringLiteral("--format") << QStringLiteral("zip");
    else if (lower.endsWith(QLatin1String(".7z")))
        args << QStringLiteral("--format") << QStringLiteral("7zip");
    else if (lower.endsWith(QLatin1String(".tar.gz")))
        args << QStringLiteral("-z");
    else if (lower.endsWith(QLatin1String(".tar.zst")))
        args << QStringLiteral("--zstd");
    else if (lower.endsWith(QLatin1String(".tar.xz")))
        args << QStringLiteral("-J");
    else
        return failed(QStringLiteral("%1 doesn't end in a kind of archive uQportal can make.").arg(quoted(name)));
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        QString item = fi.fileName();
        // A leading - would read as an option and a leading @ as "take from this archive".
        if (item.startsWith(QLatin1Char('-')) || item.startsWith(QLatin1Char('@')))
            item.prepend(QStringLiteral("./"));
        args << QStringLiteral("-C") << fi.absolutePath() << item;
    }
    const Ran ran = run(args, countOf(paths), name, hooks);
    Result r;
    const QString to = QDir(folder).filePath(transfer::freeName(folder, name));
    if (!ran.ok || !QFile::rename(part, to)) {
        QFile::remove(part);
        r.cancelled = ran.cancelled;
        if (!ran.cancelled)
            r.error = reason(ran.err, name, false);
        return r;
    }
    const QFileInfo made(to);
    r.steps << Step{Step::Copied, QString(), to, made.size(), made.lastModified()};
    return r;
}

} // namespace uqportal::archive
