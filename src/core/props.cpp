#include "props.h"

#include "folderloader.h"
#include "folderlook.h"
#include "media.h"
#include "mounts.h"
#include "places.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QtConcurrent/QtConcurrentRun>

#include <unistd.h>

namespace uqportal {

namespace props {

Total measure(const QStringList &paths, const std::atomic_bool &stop)
{
    Total t;
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        if (fi.isSymLink() || !fi.isDir()) {
            ++t.files;
            t.bytes += fi.isSymLink() ? 0 : fi.size();
            continue;
        }
        if (mounts::isSlow(p)) {
            t.whole = false;
            continue;
        }
        // Folders on a stack of our own, so a network mount met on the way is stepped over.
        QStringList todo{p};
        while (!todo.isEmpty()) {
            if (stop.load()) {
                t.whole = false;
                return t;
            }
            const QString dir = todo.takeLast();
            QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
            if (!QFileInfo(dir).isReadable())
                t.whole = false;
            while (it.hasNext()) {
                it.next();
                const QFileInfo e = it.fileInfo();
                if (e.isDir() && !e.isSymLink()) {
                    ++t.folders;
                    if (mounts::isSlow(e.absoluteFilePath()))
                        t.whole = false;
                    else
                        todo << e.absoluteFilePath();
                } else {
                    ++t.files;
                    t.bytes += e.isSymLink() ? 0 : e.size();
                }
            }
        }
    }
    return t;
}

QString accessText(bool dir, bool readable, bool writable)
{
    if (!readable)
        return dir ? QStringLiteral("You can't look inside it") : QStringLiteral("You can't open it");
    if (!writable)
        return dir ? QStringLiteral("You can look inside, but not change what is in it")
                   : QStringLiteral("You can open it, but not change it");
    return dir ? QStringLiteral("You can look inside and change what is in it")
               : QStringLiteral("You can open and change it");
}

int withAccess(int perms, bool dir, const QString &who, const QString &what, bool on)
{
    using P = QFileDevice;
    const bool owner = who == QLatin1String("owner");
    const bool group = who == QLatin1String("group");
    const bool read = what == QLatin1String("read");
    // Qt keeps the owner's bits twice (Owner and User); both move together.
    int bits = 0;
    if (read)
        bits = owner ? P::ReadOwner | P::ReadUser : group ? P::ReadGroup : P::ReadOther;
    else
        bits = owner ? P::WriteOwner | P::WriteUser : group ? P::WriteGroup : P::WriteOther;
    if (dir && read)
        bits |= owner ? P::ExeOwner | P::ExeUser : group ? P::ExeGroup : P::ExeOther;
    return on ? perms | bits : perms & ~bits;
}

Sums checksums(const QString &path, const std::atomic_bool &stop)
{
    Sums out;
    QFile f(path);
    if (mounts::isSlow(path) || !QFileInfo(path).isFile()) {
        out.error = QStringLiteral("Checksums are only worked out for files on this computer.");
        return out;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        out.error = QStringLiteral("Couldn't read “%1”.").arg(QFileInfo(path).fileName());
        return out;
    }
    QCryptographicHash md5(QCryptographicHash::Md5), sha1(QCryptographicHash::Sha1),
        sha256(QCryptographicHash::Sha256), sha512(QCryptographicHash::Sha512);
    QByteArray buf(1 << 20, Qt::Uninitialized);
    while (true) {
        if (stop.load()) {
            out.whole = false;
            return out;
        }
        const qint64 n = f.read(buf.data(), buf.size());
        if (n < 0) {
            out.error = QStringLiteral("Couldn't read all of “%1”.").arg(QFileInfo(path).fileName());
            return out;
        }
        if (n == 0)
            break;
        const QByteArrayView part(buf.constData(), n);
        md5.addData(part);
        sha1.addData(part);
        sha256.addData(part);
        sha512.addData(part);
    }
    out.md5 = QString::fromLatin1(md5.result().toHex());
    out.sha1 = QString::fromLatin1(sha1.result().toHex());
    out.sha256 = QString::fromLatin1(sha256.result().toHex());
    out.sha512 = QString::fromLatin1(sha512.result().toHex());
    return out;
}

} // namespace props

Props::Props(QObject *parent) : QObject(parent) {}

Props::~Props() { stop(); }

QVariantMap Props::info(const QString &path) const
{
    const QFileInfo fi(path);
    if (!fi.exists() && !fi.isSymLink())
        return {};
    const FileItem it = readItem(fi, false);
    const auto ms = [](const QDateTime &d) { return d.isValid() ? double(d.toMSecsSinceEpoch()) : 0.0; };
    return {
        {QStringLiteral("name"), it.name},
        {QStringLiteral("path"), fi.absoluteFilePath()},
        {QStringLiteral("folder"), fi.absolutePath()},
        {QStringLiteral("isDir"), it.dir},
        {QStringLiteral("isLink"), fi.isSymLink()},
        {QStringLiteral("linkTarget"), fi.isSymLink() ? fi.symLinkTarget() : QString()},
        {QStringLiteral("mime"), it.mime},
        {QStringLiteral("type"), Fs().typeName(it.mime)},
        {QStringLiteral("icon"), it.dir && !folderlook::iconOf(it.path).isEmpty() ? folderlook::iconOf(it.path) : it.icon},
        {QStringLiteral("look"), it.dir ? folderlook::iconOf(it.path) : QString()},
        {QStringLiteral("size"), double(it.dir ? -1 : fi.size())},
        {QStringLiteral("modified"), ms(fi.lastModified())},
        {QStringLiteral("created"), ms(fi.birthTime())},
        {QStringLiteral("owner"), fi.owner()},
        {QStringLiteral("group"), fi.group()},
        {QStringLiteral("perms"), int(fi.permissions())},
        {QStringLiteral("permsText"), permsText(int(fi.permissions()))},
        {QStringLiteral("canChange"), !fi.isSymLink() && fi.ownerId() == ::getuid()},
        {QStringLiteral("access"), props::accessText(it.dir, fi.isReadable(), fi.isWritable())},
        {QStringLiteral("executable"), !it.dir && fi.isExecutable()},
        {QStringLiteral("canRun"), !it.dir && !fi.isSymLink() && fi.isFile() && fi.ownerId() == ::getuid()},
    };
}

QString Props::setExecutable(const QString &path, bool on) const
{
    const QFileInfo fi(path);
    if (!fi.isFile() || fi.isSymLink() || fi.ownerId() != ::getuid())
        return QStringLiteral("Only a file of yours can be changed.");
    QFile::Permissions p = fi.permissions();
    using P = QFileDevice;
    p &= ~(P::ExeOwner | P::ExeUser | P::ExeGroup | P::ExeOther);
    // Like chmod +x under the usual umask: whoever may read it may run it.
    if (on) {
        p |= P::ExeOwner | P::ExeUser;
        if (p & P::ReadGroup)
            p |= P::ExeGroup;
        if (p & P::ReadOther)
            p |= P::ExeOther;
    }
    if (!QFile::setPermissions(path, p))
        return QStringLiteral("Couldn't change “%1”.").arg(fi.fileName());
    return QString();
}

QString Props::setAccess(const QString &path, const QString &who, const QString &what, bool on) const
{
    const QFileInfo fi(path);
    if (fi.isSymLink() || !fi.exists() || fi.ownerId() != ::getuid())
        return QStringLiteral("Only something of yours can be changed.");
    const int perms = props::withAccess(int(fi.permissions()), fi.isDir(), who, what, on);
    if (!QFile::setPermissions(path, QFile::Permissions(perms)))
        return QStringLiteral("Couldn't change “%1”.").arg(fi.fileName());
    return QString();
}

void Props::sum(const QString &path)
{
    ++m_sumRun;
    if (m_sumStop)
        m_sumStop->store(true);
    m_sums = {{QStringLiteral("path"), path}, {QStringLiteral("done"), false}};
    emit sumsChanged();
    const int run = m_sumRun;
    m_sumStop = std::make_shared<std::atomic_bool>(false);
    QtConcurrent::run([path, flag = m_sumStop] { return props::checksums(path, *flag); })
        .then(this, [this, run, path](const props::Sums &s) {
            if (run != m_sumRun)
                return;
            m_sums = {{QStringLiteral("path"), path}, {QStringLiteral("md5"), s.md5}, {QStringLiteral("sha1"), s.sha1},
                      {QStringLiteral("sha256"), s.sha256}, {QStringLiteral("sha512"), s.sha512},
                      {QStringLiteral("error"), s.error}, {QStringLiteral("done"), true}};
            emit sumsChanged();
        });
}

QString Props::setFolderIcon(const QString &path, const QString &icon) const
{
    return QFileInfo(path).isDir() ? folderlook::setIcon(path, icon) : QStringLiteral("That isn't a folder.");
}

void Props::look(const QString &path, const QString &mime)
{
    const int run = ++m_lookRun;
    m_media = {{QStringLiteral("path"), path}, {QStringLiteral("lines"), QVariantList()}};
    emit mediaChanged();
    // Not on a network drive: the helpers would pull the whole file over.
    if (!path.startsWith(QLatin1Char('/')) || mounts::isSlow(path))
        return;
    QtConcurrent::run([path, mime] { return media::facts(path, mime); }).then(this, [this, run, path](const QVariantList &facts) {
        if (run != m_lookRun)
            return;
        QVariantList lines;
        QVariantMap out{{QStringLiteral("path"), path}};
        for (const QVariant &f : facts) {
            const QVariantMap m = f.toMap();
            if (m.contains(QStringLiteral("raw")))
                out.insert(m.value(QStringLiteral("raw")).toMap());
            else
                lines << m;
        }
        out[QStringLiteral("lines")] = lines;
        m_media = out;
        emit mediaChanged();
    });
}

void Props::measure(const QStringList &paths)
{
    stop();
    m_total = {{QStringLiteral("done"), false}};
    emit totalChanged();
    const int run = ++m_run;
    m_stop = std::make_shared<std::atomic_bool>(false);
    QtConcurrent::run([paths, flag = m_stop] { return props::measure(paths, *flag); })
        .then(this, [this, run](const props::Total &t) {
            if (run != m_run)
                return;
            m_total = {{QStringLiteral("bytes"), double(t.bytes)}, {QStringLiteral("files"), t.files},
                       {QStringLiteral("folders"), t.folders}, {QStringLiteral("whole"), t.whole},
                       {QStringLiteral("done"), true}};
            emit totalChanged();
        });
}

void Props::stop()
{
    ++m_run;
    if (m_stop)
        m_stop->store(true);
    ++m_sumRun;
    if (m_sumStop)
        m_sumStop->store(true);
    m_sums = {};
    emit sumsChanged();
}

} // namespace uqportal
