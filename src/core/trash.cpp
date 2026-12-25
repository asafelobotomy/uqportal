#include "trash.h"

#include "mounts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

#include <unistd.h>

namespace uqportal::trash {

namespace {

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 64 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

QString infoFor(const QString &inTrash)
{
    const QFileInfo fi(inTrash);
    return fi.absolutePath() + QStringLiteral("/../info/") + fi.fileName() + QStringLiteral(".trashinfo");
}

bool inFiles(const QString &inTrash)
{
    const QFileInfo fi(inTrash);
    return QDir(fi.absolutePath()).dirName() == QLatin1String("files") && !fi.fileName().isEmpty()
        && fi.fileName() != QLatin1String(".") && fi.fileName() != QLatin1String("..");
}

} // namespace

QString homeDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Trash");
}

QStringList dirsUnder(const QStringList &tops, uint uid)
{
    QStringList out;
    const QString id = QString::number(uid);
    for (const QString &top : tops) {
        // The shared one an administrator made (it must be a real folder, not a link), then
        // the user's own.
        const QFileInfo shared(top + QStringLiteral("/.Trash"));
        const QString mine[] = {shared.isDir() && !shared.isSymLink() ? shared.filePath() + QLatin1Char('/') + id : QString(),
                                top + QStringLiteral("/.Trash-") + id};
        for (const QString &d : mine)
            if (!d.isEmpty() && QFileInfo(d + QStringLiteral("/files")).isDir())
                out << d;
    }
    return out;
}

// Filesystems no trash lives on (the kernel's own, a container's layers): not looked at, as
// there may be dozens of them and this runs after every job.
static bool isVirtual(const QString &type)
{
    static const QStringList kinds = {QStringLiteral("proc"),       QStringLiteral("sysfs"),     QStringLiteral("cgroup"),
                                      QStringLiteral("cgroup2"),    QStringLiteral("devtmpfs"),  QStringLiteral("devpts"),
                                      QStringLiteral("mqueue"),     QStringLiteral("debugfs"),   QStringLiteral("tracefs"),
                                      QStringLiteral("securityfs"), QStringLiteral("pstore"),    QStringLiteral("bpf"),
                                      QStringLiteral("configfs"),   QStringLiteral("fusectl"),   QStringLiteral("hugetlbfs"),
                                      QStringLiteral("efivarfs"),   QStringLiteral("binfmt_misc"), QStringLiteral("autofs"),
                                      QStringLiteral("nsfs"),       QStringLiteral("overlay"),   QStringLiteral("squashfs"),
                                      QStringLiteral("ramfs"),      QStringLiteral("rpc_pipefs")};
    return kinds.contains(type);
}

QStringList dirs()
{
    QStringList tops;
    QFile table(QStringLiteral("/proc/self/mountinfo"));
    if (table.open(QIODevice::ReadOnly)) {
        for (const mounts::Mount &m : mounts::parse(QString::fromUtf8(table.readAll())))
            if (m.point != QLatin1String("/") && !mounts::isSlowType(m.type) && !isVirtual(m.type) && !tops.contains(m.point))
                tops << m.point;
    }
    QStringList out{homeDir()};
    for (const QString &d : dirsUnder(tops, uint(getuid())))
        if (!out.contains(d))
            out << d;
    return out;
}

QString topOf(const QString &dir)
{
    const QFileInfo fi(dir);
    if (fi.fileName().startsWith(QLatin1String(".Trash-")))
        return fi.absolutePath();
    const QFileInfo parent(fi.absolutePath());
    return parent.fileName() == QLatin1String(".Trash") ? parent.absolutePath() : QString();
}

Entry parseInfo(const QString &text, const QString &topDir)
{
    Entry e;
    bool inGroup = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inGroup = line == QLatin1String("[Trash Info]");
            continue;
        }
        if (!inGroup)
            continue;
        if (line.startsWith(QLatin1String("Path=")) && e.original.isEmpty()) {
            QString p = QUrl::fromPercentEncoding(line.mid(5).toUtf8());
            if (!p.isEmpty() && !p.startsWith(QLatin1Char('/')) && !topDir.isEmpty())
                p = topDir + QLatin1Char('/') + p;
            e.original = p.startsWith(QLatin1Char('/')) ? QDir::cleanPath(p) : QString();
        } else if (line.startsWith(QLatin1String("DeletionDate=")) && !e.deleted.isValid()) {
            e.deleted = QDateTime::fromString(line.mid(13), Qt::ISODate);
        }
    }
    return e;
}

QList<Entry> list(const QString &dir)
{
    QList<Entry> out;
    const QDir files(dir + QStringLiteral("/files"));
    const auto names = files.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QString &name : names) {
        Entry e = parseInfo(readSmall(dir + QStringLiteral("/info/") + name + QStringLiteral(".trashinfo")), topOf(dir));
        e.inTrash = files.filePath(name);
        out << e;
    }
    return out;
}

QList<Entry> listAll()
{
    QList<Entry> out;
    for (const QString &d : dirs())
        out << list(d);
    return out;
}

QString originalOf(const QString &inTrash)
{
    if (!inFiles(inTrash))
        return QString();
    const QString dir = QFileInfo(QFileInfo(inTrash).absolutePath()).absolutePath();
    return parseInfo(readSmall(infoFor(inTrash)), topOf(dir)).original;
}

bool erase(const QString &inTrash, const Remover &remove)
{
    if (!inFiles(inTrash))
        return false;
    const QFileInfo fi(inTrash);
    if (!fi.exists() && !fi.isSymLink())
        return false;
    const bool ok = remove ? remove(inTrash)
                           : fi.isDir() && !fi.isSymLink() ? QDir(inTrash).removeRecursively() : QFile::remove(inTrash);
    if (ok)
        QFile::remove(infoFor(inTrash));
    return ok;
}

int empty(const QString &dir, const Remover &remove)
{
    int left = 0;
    for (const Entry &e : list(dir))
        if (!erase(e.inTrash, remove))
            ++left;
    // Records whose file is gone (another file manager crashed half way) go too.
    const QDir info(dir + QStringLiteral("/info"));
    for (const QString &name : info.entryList({QStringLiteral("*.trashinfo")}, QDir::Files | QDir::Hidden)) {
        if (!QFileInfo::exists(dir + QStringLiteral("/files/") + name.chopped(10)))
            QFile::remove(info.filePath(name));
    }
    return left;
}

int emptyAll(const Remover &remove)
{
    int left = 0;
    for (const QString &d : dirs())
        left += empty(d, remove);
    return left;
}

} // namespace uqportal::trash
