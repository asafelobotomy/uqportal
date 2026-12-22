// uqportal: `uqportal [folder…]` is the file manager, `uqportal --daemon` the same started by D-Bus
// for "Show in folder", `uqportal service` the portal backend D-Bus starts, and every other subcommand (status, enable, disable, config) runs without a window
// (cli.cpp). launch.h tells them apart.
#include "uqwheel.h"
#include "cli.h"
#include "dialogs.h"
#include "execline.h"
#include "launch.h"
#include "launcher.h"
#include "manager.h"
#include "request.h"
#include "service.h"
#include "uqdiag.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QGuiApplication>
#include <QQuickStyle>
#include <QTextStream>
#include <QTimer>

#include <unistd.h>

#include <cstdio>

namespace {

/// At the end of a session the compositor is gone but WAYLAND_DISPLAY is still set, and
/// QGuiApplication would abort (qFatal), which uQ records as a crash. systemd restarts the
/// service when its Wayland connection breaks, and D-Bus may start it for one last request:
/// either way there is no screen to show a window on, so leave quietly (0 stops the restart).
bool noDisplay()
{
    // offscreen, minimal, vnc… (tests, the smoke run) need no compositor.
    const QString platform = qEnvironmentVariable("QT_QPA_PLATFORM");
    if (!platform.isEmpty() && !platform.startsWith(QLatin1String("wayland")) && !platform.startsWith(QLatin1String("xcb")))
        return false;
    if (uqportal::launch::displayReachable(qEnvironmentVariable("WAYLAND_DISPLAY"),
                                           qEnvironmentVariable("XDG_RUNTIME_DIR"),
                                           qEnvironmentVariable("DISPLAY")))
        return false;
    qInfo("no screen to show a window on (the session has ended); not starting");
    return true;
}

/// uqdiag's handler, which every message still goes through.
QtMessageHandler diagHandler = nullptr;
/// While QGuiApplication starts its window system, the code to leave with when it can't (-1: not
/// starting). The socket can still take a connection while the compositor is closing at logout;
/// Qt then fails to set up its platform plugin and calls qFatal.
int noScreenExit = -1;
/// Started by systemd or D-Bus, not by a person.
bool inService = false;

void onMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (type == QtFatalMsg && noScreenExit >= 0) {
        diagHandler(QtInfoMsg, context,
                    QStringLiteral("the window system didn't start (%1); not starting")
                        .arg(message.section(QLatin1Char('\n'), 0, 0)));
        std::fflush(stderr);
        // Not exit(): this runs inside QGuiApplication's constructor, with Qt half set up.
        ::_exit(noScreenExit);
    }
    // The compositor went away under a running service, at every logout: Qt says so and leaves
    // with 255, which systemd counts as a failure and answers with a start that has no screen.
    if (inService && message.startsWith(QLatin1String("The Wayland connection broke"))) {
        diagHandler(QtInfoMsg, context, QStringLiteral("the session has ended; stopping"));
        std::fflush(stderr);
        ::_exit(0);
    }
    diagHandler(type, context, message);
}

void setUpGui(const char *appId)
{
    // The mouse wheel only scrolls: it never changes a drop-down box, slider or number box the
    // pointer is over (uQ's uq-wheel kit).
    uqwheel::guardQuick();
    QGuiApplication::setApplicationName(QStringLiteral("uqportal"));
    QGuiApplication::setApplicationVersion(QStringLiteral(UQPORTAL_VERSION));
    QGuiApplication::setDesktopFileName(QString::fromLatin1(appId));
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("Basic"));
}

/// The file manager: this window, or the paths handed to the uqportal that already shows files.
/// As `daemon` (D-Bus started it for FileManager1) it opens no window until a call asks for one.
int showFiles(int argc, char **argv, const QStringList &paths, bool select, bool daemon)
{
    const int quietExit = daemon ? 0 : 1;
    if (noDisplay())
        return quietExit;
    noScreenExit = quietExit;
    inService = daemon;
    QGuiApplication gui(argc, argv);
    noScreenExit = -1;
    // Its own app id: uQ floats the picker's (…uqportal), and a file manager window is tiled.
    setUpGui("io.github.asafelobotomy.uqportal.files");
    QGuiApplication::setApplicationDisplayName(QStringLiteral("uQportal"));
    QDBusConnection bus = QDBusConnection::sessionBus();
    uqportal::Dialogs dialogs;
    uqportal::Manager manager(&dialogs);
    if (daemon) {
        // Another uqportal (or file manager) already answers: the waiting call goes to it.
        if (!bus.isConnected() || !manager.listen(bus) || !manager.answersShowInFolder(bus))
            return 0;
        // The call that started it comes at once; without one there is nothing to wait for.
        QTimer::singleShot(30000, &gui, [&manager] {
            if (!manager.hasWindow())
                QCoreApplication::quit();
        });
        return QGuiApplication::exec();
    }
    // Without a session bus there is one window per run and no "Show in folder".
    if (bus.isConnected() && !manager.listen(bus))
        return uqportal::Manager::forward(bus, paths, select) ? 0 : 1;
    if (!manager.show(paths, select))
        return 1;
    return QGuiApplication::exec();
}

int serve(int argc, char **argv, bool replace)
{
    // The backend must not ask the portal frontend about itself (Qt's app registration would
    // start xdg-desktop-portal from inside one of its own backends).
    // Only for itself: the apps it starts (Open with, Actions, the mail app) keep their portals.
    if (!qEnvironmentVariableIsSet("QT_NO_XDG_DESKTOP_PORTAL"))
        uqportal::execline::keepToSelf(QStringLiteral("QT_NO_XDG_DESKTOP_PORTAL"));
    qputenv("QT_NO_XDG_DESKTOP_PORTAL", "1");
    if (noDisplay())
        return 0;
    noScreenExit = 0;
    inService = true;
    QGuiApplication gui(argc, argv);
    noScreenExit = -1;
    // The Wayland app id, which uQ's window rules float and centre.
    setUpGui("io.github.asafelobotomy.uqportal");
    QGuiApplication::setApplicationDisplayName(QStringLiteral("uQ"));
    // Closing the last dialog doesn't end the service.
    QGuiApplication::setQuitOnLastWindowClosed(false);

    uqportal::registerDBusTypes();
    uqportal::launcher::registerDBusTypes();
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCritical("[UQPORTAL-001] no session bus: %s", qPrintable(bus.lastError().message()));
        return 1;
    }
    uqportal::Dialogs dialogs;
    uqportal::Service service(&dialogs, bus);
    if (!bus.registerVirtualObject(QString::fromLatin1(uqportal::Service::objectPath), &service,
                                   QDBusConnection::SubPath)) {
        qCritical("[UQPORTAL-001] couldn't take the portal object path: %s", qPrintable(bus.lastError().message()));
        return 1;
    }
    const auto reply = bus.interface()->registerService(
        QString::fromLatin1(uqportal::Service::busName),
        replace ? QDBusConnectionInterface::ReplaceExistingService : QDBusConnectionInterface::DontQueueService,
        QDBusConnectionInterface::AllowReplacement);
    if (!reply.isValid() || reply.value() != QDBusConnectionInterface::ServiceRegistered) {
        qCritical("[UQPORTAL-001] couldn't take the bus name %s: another uqportal runs (use --replace)",
                  uqportal::Service::busName);
        return 1;
    }
    // Another uqportal started with --replace takes the name: this one leaves.
    QObject::connect(bus.interface(), &QDBusConnectionInterface::serviceUnregistered, &gui, [](const QString &name) {
        if (name == QLatin1String(uqportal::Service::busName))
            QCoreApplication::quit();
    });
    return QGuiApplication::exec();
}

} // namespace

int main(int argc, char **argv)
{
    // uQ's log format and crash records (uQ's native/uq-diag).
    uqdiag::init("uqportal", UQPORTAL_VERSION);
    diagHandler = qInstallMessageHandler(onMessage);
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args.append(QString::fromLocal8Bit(argv[i]));

    using uqportal::launch::Kind;
    const auto launch = uqportal::launch::parse(args, QDir::currentPath(), QDir::homePath());
    if (launch.kind == Kind::Files || launch.kind == Kind::Daemon)
        return showFiles(argc, argv, launch.paths, launch.select, launch.kind == Kind::Daemon);
    if (launch.kind == Kind::Service)
        return serve(argc, argv, args.contains(QStringLiteral("--replace")));

    QCoreApplication core(argc, argv);
    QTextStream out(stdout), err(stderr);
    if (launch.kind == Kind::Unknown) {
        err << "uqportal: “" << launch.paths.value(0) << "” is neither a command nor a file or folder\n";
        uqportal::runCli({QStringLiteral("--help")}, err, err);
        return 2;
    }
    return uqportal::runCli(args, out, err);
}
