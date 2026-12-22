#include "cli.h"

#include "config.h"
#include "portalconf.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

namespace uqportal {

namespace {

const char *kUsage =
    "uQportal " UQPORTAL_VERSION ": uQ's file manager, and its file picker and Open with dialog for\n"
    "xdg-desktop-portal\n"
    "\n"
    "  uqportal [FOLDER or FILE…]   the file manager: each folder in a tab, a file shown in its\n"
    "                               folder (`uqportal open NAME` when NAME reads like a command)\n"
    "  uqportal --select PATH…      show each file or folder picked in the folder it is in\n"
    "  uqportal --archive FILE…     show what is in each archive, like a folder\n"
    "  uqportal status              is it in use? (JSON)\n"
    "  uqportal enable              use uQ's dialogs for every app that asks the portal\n"
    "  uqportal disable             go back to the dialogs used before\n"
    "  uqportal config              the settings (JSON)\n"
    "  uqportal config set KEY VALUE\n"
    "  uqportal config reset KEY\n"
    "  uqportal service             the portal backend itself (D-Bus starts it)\n";

QString configHome()
{
    const QString v = qEnvironmentVariable("XDG_CONFIG_HOME");
    return QDir::isAbsolutePath(v) ? v : QDir::homePath() + QStringLiteral("/.config");
}

QString desktop() { return conf::desktopName(qEnvironmentVariable("XDG_CURRENT_DESKTOP")); }

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

void restartPortal(QTextStream &err)
{
    if (qEnvironmentVariableIsSet("UQPORTAL_NO_RESTART"))
        return;
    // try-restart: only when it runs; the next app that asks starts it with the new file.
    QProcess p;
    p.start(QStringLiteral("systemctl"),
            {QStringLiteral("--user"), QStringLiteral("try-restart"), QStringLiteral("xdg-desktop-portal.service")});
    if (!p.waitForFinished(15000) || p.exitCode() != 0)
        err << "Couldn't restart xdg-desktop-portal; the change applies after you log out and in.\n";
}

int status(QTextStream &out)
{
    const QString file = userConfFile();
    QString text = readSmall(file);
    if (text.isEmpty())
        text = baseConf();
    const bool enabled = conf::isEnabled(text);
    QJsonObject o{{QStringLiteral("enabled"), enabled},
                  {QStringLiteral("notRouted"), QJsonArray::fromStringList(enabled ? conf::notRouted(text) : QStringList())},
                  {QStringLiteral("desktop"), desktop()},
                  {QStringLiteral("file"), file},
                  {QStringLiteral("version"), QStringLiteral(UQPORTAL_VERSION)}};
    out << QJsonDocument(o).toJson(QJsonDocument::Compact) << "\n";
    return 0;
}

int enable(QTextStream &out, QTextStream &err)
{
    const QString file = userConfFile();
    const QString before = readSmall(file);
    const QString base = baseConf();
    // The desktop (uQ) routes uqportal itself: a user copy would only hide its later routing.
    const QString after = conf::desktopRoutes(base) ? conf::enableOnDesktop(before, base) : conf::enable(before, base);
    if (after.isEmpty() && !before.isEmpty() && !QFile::remove(file)) {
        err << "Couldn't remove " << file << ".\n";
        return 1;
    }
    if (!after.isEmpty() && after != before && !config::writeAtomically(file, after.toUtf8())) {
        err << "Couldn't write " << file << ".\n";
        return 1;
    }
    restartPortal(err);
    out << "uQ's file picker, Open with and permission questions are now used by apps that ask the desktop portal.\n";
    return 0;
}

int disable(QTextStream &out, QTextStream &err)
{
    const QString file = userConfFile();
    const QString before = readSmall(file);
    const QString base = baseConf();
    if (conf::desktopRoutes(base)) {
        const QString after = conf::disableOnDesktop(before, base);
        if (after != before && !config::writeAtomically(file, after.toUtf8())) {
            err << "Couldn't write " << file << ".\n";
            return 1;
        }
        restartPortal(err);
        out << "Apps get the desktop's other dialogs instead of uQportal's.\n";
        return 0;
    }
    if (before.isEmpty()) {
        out << "uQ's dialogs weren't in use.\n";
        return 0;
    }
    const QString after = conf::disable(before, base);
    const bool ok = after.isEmpty() ? QFile::remove(file) : config::writeAtomically(file, after.toUtf8());
    if (!ok) {
        err << "Couldn't change " << file << ".\n";
        return 1;
    }
    restartPortal(err);
    out << "Apps get the dialogs they used before uQportal.\n";
    return 0;
}

int configCmd(const QStringList &args, QTextStream &out, QTextStream &err)
{
    if (args.size() == 1) {
        // With what a new install has, so the Settings page can mark what was changed.
        QJsonObject o = QJsonObject::fromVariantMap(config::load());
        o.insert(QStringLiteral("defaults"), QJsonObject::fromVariantMap(config::parse(QString())));
        out << QJsonDocument(o).toJson(QJsonDocument::Compact) << "\n";
        return 0;
    }
    const QString sub = args.value(1);
    QString value;
    if (sub == QLatin1String("set") && args.size() == 4)
        value = args[3];
    else if (!(sub == QLatin1String("reset") && args.size() == 3)) {
        err << kUsage;
        return 2;
    }
    QString error;
    if (!config::set(args[2], value, &error)) {
        err << error << "\n";
        return 1;
    }
    return 0;
}

} // namespace

QString userConfFile()
{
    return configHome() + QStringLiteral("/xdg-desktop-portal/") + desktop() + QStringLiteral("-portals.conf");
}

QString baseConf()
{
    const QString own = userConfFile();
    for (const QString &dir : conf::searchDirs(configHome()))
        for (const QString &name : {desktop() + QStringLiteral("-portals.conf"), QStringLiteral("portals.conf")}) {
            const QString f = dir + QLatin1Char('/') + name;
            if (f != own && QFileInfo(f).isFile())
                return readSmall(f);
        }
    return QString();
}

bool isCliCommand(const QStringList &args)
{
    static const QStringList cmds = {QStringLiteral("status"), QStringLiteral("enable"), QStringLiteral("disable"),
                                     QStringLiteral("config"), QStringLiteral("--version"), QStringLiteral("--help"),
                                     QStringLiteral("-h")};
    return !args.isEmpty() && cmds.contains(args.first());
}

int runCli(const QStringList &args, QTextStream &out, QTextStream &err)
{
    const QString cmd = args.value(0);
    if (cmd == QLatin1String("--version")) {
        out << "uqportal " << UQPORTAL_VERSION << "\n";
        return 0;
    }
    if (cmd == QLatin1String("--help") || cmd == QLatin1String("-h")) {
        out << kUsage;
        return 0;
    }
    if (cmd == QLatin1String("config"))
        return configCmd(args, out, err);
    if (args.size() != 1) {
        err << kUsage;
        return 2;
    }
    if (cmd == QLatin1String("status"))
        return status(out);
    if (cmd == QLatin1String("enable"))
        return enable(out, err);
    return disable(out, err);
}

} // namespace uqportal
