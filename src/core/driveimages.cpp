// Disc images as drives: a .iso or .img file is given to the disk service as a read-only loop
// device, which then shows in the side list like a drive that was plugged in, and is mounted.
// Once mounted the device is told to go away by itself when it is unmounted (autoclear), so
// Eject is the usual one. Part of Drives (drives.h).
#include "drives.h"

#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QFileInfo>

#include <fcntl.h>
#include <unistd.h>
#include <utility>

#include "udisks.h"

namespace uqportal {

using namespace udisks;

namespace {
const QString kLoop = QStringLiteral("org.freedesktop.UDisks2.Loop");
}

void Drives::openImage(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    if (!m_available) {
        emit failed(QString(), QStringLiteral("The disk service (udisks2) isn't answering, so “%1” can't be opened as a drive.").arg(name));
        return;
    }
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        emit failed(QString(), QStringLiteral("“%1” can't be read.").arg(name));
        return;
    }
    setWorking(path);
    const QVariantMap options{{QStringLiteral("read-only"), true}};
    auto *w = new QDBusPendingCallWatcher(
        m_bus.asyncCall(call(kManagerPath, kManager, QStringLiteral("LoopSetup"),
                             {QVariant::fromValue(QDBusUnixFileDescriptor(fd)), options}), 60000), this);
    ::close(fd); // the message holds its own copy
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, name] {
        w->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> reply = *w;
        if (reply.isError()) {
            setWorking(QString());
            const QString said = drivelist::errorText(reply.error().name(), reply.error().message(), name, QStringLiteral("open"));
            if (!said.isEmpty())
                emit failed(QString(), said);
            return;
        }
        waitForImage(reply.value().path(), name, 15);
    });
}

void Drives::waitForImage(const QString &loop, const QString &name, int tries)
{
    // The kernel and udev need a moment to say what is on it; the list is read again each time.
    refresh();
    QTimer::singleShot(300, this, [this, loop, name, tries] {
        QString best;
        quint64 size = 0;
        for (const drivelist::Block &b : std::as_const(m_blocks)) {
            const bool onIt = b.path == loop || b.path.startsWith(loop + QLatin1Char('p'));
            if (onIt && b.filesystem && (best.isEmpty() || b.size > size)) {
                best = b.path;
                size = b.size;
            }
        }
        if (!best.isEmpty()) {
            // Only once it is mounted: with nothing holding it open, autoclear takes it away at once.
            // The mount failing takes the device away again, so no dead drive stays in the list.
            auto *both = new std::pair<QMetaObject::Connection, QMetaObject::Connection>;
            auto done = [this, both, best, loop](const QString &id, bool ok) {
                if (id != best)
                    return;
                m_bus.asyncCall(call(loop, kLoop, ok ? QStringLiteral("SetAutoclear") : QStringLiteral("Delete"),
                                     ok ? QVariantList{true, QVariantMap()} : QVariantList{QVariantMap()}), 10000);
                disconnect(both->first);
                disconnect(both->second);
                delete both;
            };
            both->first = connect(this, &Drives::mounted, this, [done](const QString &id) { done(id, true); });
            both->second = connect(this, &Drives::failed, this, [done](const QString &id) { done(id, false); });
            mountNow(best);
            return;
        }
        if (tries > 0) {
            waitForImage(loop, name, tries - 1);
            return;
        }
        m_bus.asyncCall(call(loop, kLoop, QStringLiteral("Delete"), {QVariantMap()}), 10000);
        setWorking(QString());
        emit failed(QString(), QStringLiteral("“%1” holds nothing this computer can open as a drive.").arg(name));
        refresh();
    });
}

} // namespace uqportal
