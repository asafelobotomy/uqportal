#include "mounts.h"

#include <QFile>
#include <QFileInfo>
#include <QSemaphore>
#include <QStringList>
#include <QThreadPool>
#include <memory>

namespace uqportal::mounts {

namespace {

// "\040" → " " (mountinfo escapes space, tab, newline and backslash).
QString unescape(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (qsizetype i = 0; i < s.size(); ++i) {
        if (s[i] == QLatin1Char('\\') && i + 3 < s.size()) {
            bool ok = false;
            const int c = s.mid(i + 1, 3).toInt(&ok, 8);
            if (ok) {
                out += QChar(c);
                i += 3;
                continue;
            }
        }
        out += s[i];
    }
    return out;
}

// Probes run here, apart from the folder loads, so a few hung stats can't hold up a listing.
QThreadPool *probePool()
{
    static QThreadPool *pool = [] {
        auto *p = new QThreadPool;
        p->setMaxThreadCount(4);
        return p;
    }();
    return pool;
}

} // namespace

QList<Mount> parse(const QString &mountinfo)
{
    QList<Mount> out;
    for (const QString &line : mountinfo.split(QLatin1Char('\n'))) {
        // id parent major:minor root point options [optional…] - type source super
        const QStringList f = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const qsizetype dash = f.indexOf(QStringLiteral("-"));
        if (f.size() < 5 || dash < 6 || dash + 1 >= f.size())
            continue;
        const auto ro = [](const QString &opts) { return opts.split(QLatin1Char(',')).contains(QStringLiteral("ro")); };
        // A filesystem the kernel opened read-only on its own (Windows hibernated) says so only
        // in its super options, the last field.
        out << Mount{unescape(f[4]), f[dash + 1], ro(f[5]) || (dash + 3 < f.size() && ro(f[dash + 3])),
                     dash + 2 < f.size() ? unescape(f[dash + 2]) : QString()};
    }
    return out;
}

bool isSlowType(const QString &type)
{
    static const QStringList slow = {
        QStringLiteral("nfs"),       QStringLiteral("nfs4"),       QStringLiteral("cifs"),
        QStringLiteral("smb3"),      QStringLiteral("smbfs"),      QStringLiteral("ncpfs"),
        QStringLiteral("9p"),        QStringLiteral("afs"),        QStringLiteral("ceph"),
        QStringLiteral("glusterfs"), QStringLiteral("davfs"),      QStringLiteral("sshfs"),
        QStringLiteral("autofs"),    QStringLiteral("fuse.sshfs"), QStringLiteral("fuse.rclone"),
        QStringLiteral("fuse.kio-fuse"), QStringLiteral("fuse.gvfsd-fuse"), QStringLiteral("fuse.s3fs"),
        QStringLiteral("fuse.curlftpfs"), QStringLiteral("fuse.davfs2"), QStringLiteral("fuse.glusterfs"),
    };
    return slow.contains(type);
}

Mount of(const QString &path, const QList<Mount> &table)
{
    Mount best;
    bool found = false;
    for (const Mount &m : table) {
        const bool holds = path == m.point || m.point == QLatin1String("/")
                           || path.startsWith(m.point + QLatin1Char('/'));
        // Later lines win a tie: a mount over another one at the same point hides it.
        if (holds && (!found || m.point.size() >= best.point.size())) {
            best = m;
            found = true;
        }
    }
    return best;
}

QString typeOf(const QString &path, const QList<Mount> &table)
{
    return of(path, table).type;
}

bool leavesNoTrace(const QString &path, const QString &home, const QList<Mount> &table)
{
    const Mount m = of(path, table);
    if (m.point.isEmpty() || m.point == of(home, table).point)
        return false;
    const bool plugged = m.point.startsWith(QLatin1String("/run/media/")) || m.point.startsWith(QLatin1String("/media/"));
    const bool sealed = m.source.startsWith(QLatin1String("/dev/mapper/")) || m.source.startsWith(QLatin1String("/dev/dm-"));
    return plugged || sealed;
}

namespace {
QList<Mount> table()
{
    QFile f(QStringLiteral("/proc/self/mountinfo"));
    return f.open(QIODevice::ReadOnly) ? parse(QString::fromUtf8(f.readAll())) : QList<Mount>();
}
} // namespace

bool isSlow(const QString &path)
{
    return isSlowType(typeOf(path, table()));
}

QStringList slowPoints()
{
    QStringList out;
    for (const Mount &m : table())
        if (isSlowType(m.type))
            out << m.point;
    return out;
}

bool leavesNoTrace(const QString &path, const QString &home)
{
    return leavesNoTrace(path, home, table());
}

Probe probe(const QString &path, int ms)
{
    auto look = [](const QString &p) {
        const QFileInfo fi(p);
        return Probe{true, fi.exists(), fi.isDir(), fi.isWritable()};
    };
    if (path.isEmpty())
        return Probe{true};
    if (!isSlow(path))
        return look(path);
    struct State {
        QSemaphore done;
        Probe result;
    };
    auto st = std::make_shared<State>();
    probePool()->start([st, path, look] {
        st->result = look(path);
        st->done.release();
    });
    if (!st->done.tryAcquire(1, ms))
        return Probe{};
    return st->result;
}

bool isDirWithin(const QString &path, int ms)
{
    const Probe p = probe(path, ms);
    return p.answered && p.dir;
}

} // namespace uqportal::mounts
