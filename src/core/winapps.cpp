#include "winapps.h"
#include "execline.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

namespace uqportal {

namespace winapps {

namespace {
QString clean(const QString &p) { return QDir::cleanPath(p); }
bool inside(const QString &path, const QString &dir)
{
    const QString p = clean(path), d = clean(dir);
    return p == d || p.startsWith(d + QLatin1Char('/'));
}
QVariantMap cmd(const QString &name, const QStringList &argv, bool quick = false)
{
    QVariantMap m{{QStringLiteral("name"), name}, {QStringLiteral("argv"), argv}};
    if (quick)
        m.insert(QStringLiteral("quick"), true);
    return m;
}
QVariantMap go(const QString &name, const QString &folder)
{
    return {{QStringLiteral("name"), name}, {QStringLiteral("go"), folder}};
}
// The tools of uQexec's app page, in its order and words.
struct Tool { const char *tool; const char *label; };
constexpr Tool kTools[] = {{"winecfg", "Wine settings"},   {"uninstaller", "Add or remove programs"},
                           {"taskmgr", "Task manager"},    {"regedit", "Registry"},
                           {"explorer", "File explorer"},  {"cmd", "Command prompt"},
                           {"kill", "Stop all its programs"}};
} // namespace

QString appsRoot()
{
    QString data = qEnvironmentVariable("UQEXEC_DATA_HOME");
    if (data.isEmpty()) {
        data = qEnvironmentVariable("XDG_DATA_HOME");
        if (!data.startsWith(QLatin1Char('/')))
            data = QDir::homePath() + QStringLiteral("/.local/share");
    }
    return clean(data + QStringLiteral("/uqexec/apps"));
}

QList<App> list(const QString &root)
{
    QList<App> out;
    const QStringList ids = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &id : ids) {
        if (id == QLatin1String("run-once"))
            continue;
        QFile f(root + u'/' + id + QStringLiteral("/app.json"));
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(f.read(1 << 20)).object();
        const QString name = o.value(QLatin1String("name")).toString().trimmed();
        out.append(App{id, name.isEmpty() ? id : name, clean(root + u'/' + id)});
    }
    std::sort(out.begin(), out.end(), [](const App &a, const App &b) { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
    return out;
}

int appOf(const QString &path, const QList<App> &apps)
{
    for (int i = 0; i < apps.size(); ++i)
        if (inside(path, apps.at(i).dir))
            return i;
    return -1;
}

bool isProgram(const QString &path)
{
    const QString s = QFileInfo(path).suffix().toLower();
    return s == QLatin1String("exe") || s == QLatin1String("msi") || s == QLatin1String("com");
}

bool isShortcut(const QString &path) { return QFileInfo(path).suffix().compare(QLatin1String("lnk"), Qt::CaseInsensitive) == 0; }

bool isPrefix(const QString &dir)
{
    return QFileInfo(dir + QStringLiteral("/system.reg")).isFile() && QFileInfo(dir + QStringLiteral("/drive_c")).isDir();
}

QString prefixOf(const QString &path, const QString &stop)
{
    QString d = clean(path);
    for (int i = 0; i < 16 && d.size() > 1; ++i) {
        if (isPrefix(d))
            return d;
        if (d == clean(stop))
            break;
        d = QFileInfo(d).path();
    }
    return QString();
}

bool ownedElsewhere(const QString &prefix)
{
    const QString p = clean(prefix);
    return p.contains(QLatin1String("/compatdata/")) || QFileInfo(p + QStringLiteral("/bottle.yml")).isFile()
        || (QFileInfo(p).fileName() == QLatin1String("pfx") && QFileInfo(p + QStringLiteral("/../version")).isFile());
}

QVariantList entries(const QString &path, bool isDir, bool here, const QList<App> &apps, const QString &program,
                     const QString &home)
{
    QVariantList out;
    if (program.isEmpty() || path.isEmpty())
        return out;
    const int owner = appOf(path, apps);
    const QString file = clean(path);
    if (!isDir) {
        if (owner >= 0) {
            const App &a = apps.at(owner);
            if (isProgram(file))
                out << cmd(QStringLiteral("Run in %1").arg(a.name), {program, QStringLiteral("run"), QStringLiteral("--app"), a.id, file});
            if ((isProgram(file) && !file.endsWith(QLatin1String(".msi"), Qt::CaseInsensitive)) || isShortcut(file))
                out << cmd(QStringLiteral("Add to the app menu"), {program, QStringLiteral("entry-add"), a.id, file}, true);
            if (!out.isEmpty())
                out << cmd(QStringLiteral("Open %1 in uQexec").arg(a.name), {program, QStringLiteral("--app"), a.id});
            return out;
        }
        if (!isProgram(file))
            return out;
        out << cmd(QStringLiteral("Install as an app…"), {program, file});
        out << cmd(QStringLiteral("Run once in a sandbox"), {program, QStringLiteral("run"), file});
        // A patch, a mod or a second program for an app already installed runs in its prefix.
        for (const App &a : apps.mid(0, 10))
            out << cmd(QStringLiteral("Run in %1").arg(a.name), {program, QStringLiteral("run"), QStringLiteral("--app"), a.id, file});
        return out;
    }
    if (owner >= 0) {
        const App &a = apps.at(owner);
        const QString cDrive = a.dir + QStringLiteral("/prefix/drive_c");
        // A picked folder only when it is the app's folder, its prefix or its C: drive; the
        // folder on show anywhere in the app.
        if (!here && file != a.dir && file != a.dir + QStringLiteral("/prefix") && file != cDrive)
            return out;
        out << cmd(QStringLiteral("Open %1 in uQexec").arg(a.name), {program, QStringLiteral("--app"), a.id});
        if (file != cDrive && QFileInfo(cDrive).isDir())
            out << go(QStringLiteral("Open its C: drive"), cDrive);
        for (const Tool &t : kTools)
            out << cmd(QString::fromLatin1(t.label), {program, QStringLiteral("tool"), a.id, QString::fromLatin1(t.tool)});
        return out;
    }
    const QString pfx = here ? prefixOf(file, home) : isPrefix(file) ? file
                                                    : (QFileInfo(file).fileName() == QLatin1String("drive_c") && isPrefix(QFileInfo(file).path()))
                                                    ? QFileInfo(file).path() : QString();
    if (pfx.isEmpty())
        return out;
    const QString cDrive = pfx + QStringLiteral("/drive_c");
    if (file != cDrive)
        out << go(QStringLiteral("Open its C: drive"), cDrive);
    if (ownedElsewhere(pfx))
        return out;
    // Not uQexec's: Arch's Wine runs its tools outside a sandbox, as it ran before.
    for (const Tool &t : kTools) {
        if (qstrcmp(t.tool, "cmd") == 0)
            continue; // no terminal to show it in
        out << cmd(QString::fromLatin1(t.label).replace(QLatin1String("its programs"), QLatin1String("programs")),
                   {program, QStringLiteral("tool"), QStringLiteral("--prefix"), pfx, QString::fromLatin1(t.tool)});
    }
    return out;
}

} // namespace winapps

WinApps::WinApps(QObject *parent) : QObject(parent)
{
    m_program = qEnvironmentVariableIsSet("UQPORTAL_UQEXEC") ? qEnvironmentVariable("UQPORTAL_UQEXEC")
                                                            : QStandardPaths::findExecutable(QStringLiteral("uqexec"));
}

QVariantList WinApps::entriesFor(const QString &path, bool isDir, bool here) const
{
    if (m_program.isEmpty())
        return {};
    return winapps::entries(path, isDir, here, winapps::list(winapps::appsRoot()), m_program, QDir::homePath());
}

QString WinApps::run(const QVariantMap &entry)
{
    const QStringList argv = entry.value(QStringLiteral("argv")).toStringList();
    if (argv.isEmpty() || argv.first() != m_program)
        return QStringLiteral("That isn't a uQexec command.");
    if (!entry.value(QStringLiteral("quick")).toBool())
        return execline::detach(argv, QDir::homePath()) ? QString() : QStringLiteral("Couldn't start uQexec.");
    auto *p = new QProcess(this);
    p->setProcessEnvironment(execline::environment());
    QTimer::singleShot(30000, p, [p] { p->kill(); });
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus st) {
        const QString out = QString::fromUtf8(p->readAllStandardOutput()).trimmed();
        QString err = QString::fromUtf8(p->readAllStandardError()).trimmed();
        if (err.startsWith(QLatin1String("uqexec: ")))
            err = err.mid(8);
        p->deleteLater();
        if (st != QProcess::NormalExit || code != 0) {
            emit finished(QStringLiteral("uQexec couldn't do it: %1").arg(err.isEmpty() ? QStringLiteral("it stopped") : err), QString());
            return;
        }
        // "Added entry 2: Seven FM"
        const qsizetype colon = out.indexOf(QLatin1String(": "));
        emit finished(QString(), colon > 0 ? QStringLiteral("Added “%1” to the app menu.").arg(out.mid(colon + 2)) : out);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        emit finished(QStringLiteral("Couldn't start uQexec."), QString());
    });
    p->start(argv.first(), argv.mid(1));
    return QString();
}

} // namespace uqportal
