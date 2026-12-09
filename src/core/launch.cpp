#include "launch.h"

#include "archivefs.h"
#include "cli.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstring>

namespace uqportal::launch {

QString toPath(const QString &arg, const QString &cwd, const QString &home)
{
    QString p = arg;
    if (archivefs::isAddress(p)) {
        const std::optional<archivefs::Address> a = archivefs::parse(p);
        return a ? archivefs::address(a->archive, a->inner) : QString();
    }
    if (p.startsWith(QLatin1String("file:"))) {
        p = QUrl(p).toLocalFile();
    } else if (p == QLatin1String("~")) {
        p = home;
    } else if (p.startsWith(QLatin1String("~/"))) {
        p = home + p.mid(1);
    }
    if (p.isEmpty())
        return QString();
    if (!p.startsWith(QLatin1Char('/')))
        p = cwd + QLatin1Char('/') + p;
    return QDir::cleanPath(p);
}

bool looksLikePath(const QString &arg)
{
    return arg.startsWith(QLatin1String("file:")) || arg.startsWith(QLatin1Char('/'))
        || arg.startsWith(QLatin1Char('~')) || arg.startsWith(QLatin1Char('.')) || arg.contains(QLatin1Char('/'));
}

Launch parse(const QStringList &args, const QString &cwd, const QString &home)
{
    Launch l;
    if (args.isEmpty())
        return l;
    const QString first = args.first();
    if (first == QLatin1String("service")) {
        l.kind = Kind::Service;
        return l;
    }
    if (first == QLatin1String("--daemon")) {
        l.kind = Kind::Daemon;
        return l;
    }
    if (isCliCommand(args)) {
        l.kind = Kind::Cli;
        return l;
    }
    QStringList rest = args;
    const bool open = first == QLatin1String("open");
    if (open)
        rest.removeFirst();
    bool inside = false;
    for (const QString &a : rest) {
        if (a == QLatin1String("--select"))
            l.select = true;
        if (a == QLatin1String("--archive"))
            inside = true;
        if (a.startsWith(QLatin1String("--")))
            continue; // a launcher's own flags
        const QString p = toPath(a, cwd, home);
        if (!open && !looksLikePath(a) && !QFileInfo::exists(p)) {
            l.kind = Kind::Unknown;
            l.paths = {a};
            return l;
        }
        if (!p.isEmpty())
            l.paths << (inside && QFileInfo(p).isFile() ? archivefs::address(p) : p);
    }
    return l;
}

bool displayReachable(const QString &wayland, const QString &runtimeDir, const QString &x11)
{
    if (!wayland.isEmpty()) {
        const QString path = wayland.startsWith(QLatin1Char('/')) ? wayland
                                                                   : runtimeDir + QLatin1Char('/') + wayland;
        const QByteArray bytes = QFile::encodeName(path);
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        if (bytes.size() >= qsizetype(sizeof addr.sun_path))
            return false;
        std::memcpy(addr.sun_path, bytes.constData(), size_t(bytes.size()));
        const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0)
            return false;
        const bool ok = ::connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof addr) == 0;
        ::close(fd);
        // Qt tries Wayland first and falls back to X11 only when the platform list says so; a
        // dead Wayland socket with DISPLAY set is still the session that ended.
        return ok;
    }
    if (!x11.isEmpty())
        return true;
    // libwayland's own default when WAYLAND_DISPLAY is unset.
    return !runtimeDir.isEmpty() && displayReachable(QStringLiteral("wayland-0"), runtimeDir, QString());
}

} // namespace uqportal::launch
