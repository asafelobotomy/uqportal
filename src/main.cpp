// uqportal: `uqportal service` is the portal backend D-Bus starts; every other subcommand
// (status, enable, disable, config) runs without a window (cli.cpp).
#include "uqwheel.h"
#include "cli.h"
#include "dialogs.h"
#include "request.h"
#include "service.h"
#include "uqdiag.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QGuiApplication>
#include <QQuickStyle>
#include <QTextStream>

int main(int argc, char **argv)
{
    // uQ's log format and crash records (uQ's native/uq-diag).
    uqdiag::init("uqportal", UQPORTAL_VERSION);
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args.append(QString::fromLocal8Bit(argv[i]));

    if (args.isEmpty() || uqportal::isCliCommand(args) || args.first() != QLatin1String("service")) {
        QCoreApplication core(argc, argv);
        QTextStream out(stdout), err(stderr);
        if (args.isEmpty() || !uqportal::isCliCommand(args)) {
            if (!args.isEmpty())
                err << "uqportal: unknown command “" << args.first() << "”\n";
            uqportal::runCli({QStringLiteral("--help")}, args.isEmpty() ? out : err, err);
            return args.isEmpty() ? 0 : 2;
        }
        return uqportal::runCli(args, out, err);
    }
    const bool replace = args.contains(QStringLiteral("--replace"));

    // The backend must not ask the portal frontend about itself (Qt's app registration would
    // start xdg-desktop-portal from inside one of its own backends).
    qputenv("QT_NO_XDG_DESKTOP_PORTAL", "1");
    QGuiApplication gui(argc, argv);
    // The mouse wheel only scrolls: it never changes a drop-down box, slider or number box the
    // pointer is over (uQ's uq-wheel kit).
    uqwheel::guardQuick();
    QGuiApplication::setApplicationName(QStringLiteral("uqportal"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("uQ"));
    QGuiApplication::setApplicationVersion(QStringLiteral(UQPORTAL_VERSION));
    // The Wayland app id, which uQ's window rules float and centre.
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.asafelobotomy.uqportal"));
    // Closing the last dialog doesn't end the service.
    QGuiApplication::setQuitOnLastWindowClosed(false);
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("Basic"));

    uqportal::registerDBusTypes();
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
