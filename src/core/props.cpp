#include "props.h"

#include "folderloader.h"
#include "mounts.h"
#include "places.h"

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
        {QStringLiteral("icon"), it.icon},
        {QStringLiteral("size"), double(it.dir ? -1 : fi.size())},
        {QStringLiteral("modified"), ms(fi.lastModified())},
        {QStringLiteral("created"), ms(fi.birthTime())},
        {QStringLiteral("owner"), fi.owner()},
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
}

} // namespace uqportal
