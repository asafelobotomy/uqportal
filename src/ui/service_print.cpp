#include "service.h"

#include "apps.h"
#include "cupsprint.h"
#include "printsettings.h"
#include "request.h"

#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QFutureWatcher>
#include <QLocale>
#include <QStandardPaths>
#include <QtConcurrent>

namespace uqportal {

namespace {

const QStringList kAllFormats{QStringLiteral("pdf"), QStringLiteral("ps"), QStringLiteral("svg")};

QVariantList printerMaps(const QList<cupsprint::Printer> &printers)
{
    QVariantList out;
    for (const cupsprint::Printer &p : printers)
        out << QVariantMap{{QStringLiteral("name"), p.name},        {QStringLiteral("label"), p.label},
                           {QStringLiteral("location"), p.location}, {QStringLiteral("duplex"), p.duplex},
                           {QStringLiteral("color"), p.color},       {QStringLiteral("media"), p.media}};
    return out;
}

QVariantList paperMaps()
{
    QVariantList out;
    for (const printing::Paper &p : printing::papers())
        out << QVariantMap{{QStringLiteral("name"), p.name}, {QStringLiteral("pwg"), p.pwg}, {QStringLiteral("display"), p.display}};
    return out;
}

/// Sends `fd` where `c` says, on a worker thread; the error, or empty when it went.
QFuture<QString> send(const printing::Choice &c, const QString &title, const QDBusUnixFileDescriptor &fd)
{
    return QtConcurrent::run([c, title, fd] {
        QString error;
        if (c.printer == printing::kToFile) {
            const QString path = printing::outputPath(c);
            if (path.isEmpty())
                return QStringLiteral("no file to print to");
            cupsprint::writeFile(fd.fileDescriptor(), path, &error);
        } else {
            cupsprint::submit(c.printer, title, fd.fileDescriptor(), printing::cupsOptions(c), &error);
        }
        return error;
    });
}

} // namespace

void Service::printWindow(const QDBusMessage &m, const QString &title, const QVariantMap &settings,
                          const QVariantMap &pageSetup, const QVariantMap &options, Ctl::Done done)
{
    m.setDelayedReply(true);
    const QVariantList a = m.arguments();
    const QString handle = a[0].value<QDBusObjectPath>().path();
    const QString appId = a[1].toString();
    const QString window = a[2].toString();
    QStringList formats = options.value(QStringLiteral("supported_output_file_formats")).toStringList();
    formats.removeIf([](const QString &f) { return !kAllFormats.contains(f); });
    if (formats.isEmpty())
        formats = kAllFormats;
    auto *w = new QFutureWatcher<QList<cupsprint::Printer>>(this);
    connect(w, &QFutureWatcherBase::finished, this, [=, this] {
        w->deleteLater();
        const QList<cupsprint::Printer> printers = w->result();
        QStringList names;
        for (const cupsprint::Printer &p : printers)
            names << p.name;
        const printing::Choice start = printing::start(settings, pageSetup, names, QLocale::system().name(), formats);
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QVariantMap req{
            {QStringLiteral("kind"), QStringLiteral("print")},
            {QStringLiteral("title"), title},
            {QStringLiteral("acceptLabel"), options.value(QStringLiteral("accept_label")).toString()},
            {QStringLiteral("appName"), appId.isEmpty() ? QString() : apps::lookup(appId).name},
            {QStringLiteral("printers"), printerMaps(printers)},
            {QStringLiteral("papers"), paperMaps()},
            {QStringLiteral("formats"), formats},
            {QStringLiteral("hasCurrentPage"), options.value(QStringLiteral("has_current_page")).toBool()},
            {QStringLiteral("hasSelection"), options.value(QStringLiteral("has_selected_pages")).toBool()},
            {QStringLiteral("choice"), printing::toMap(start)},
            {QStringLiteral("fileUri"), printing::defaultOutputUri(title, folder.isEmpty() ? QDir::homePath() : folder,
                                                                   start.outputFormat)}};
        auto answer = [](const QVariantList &args) {
            const printing::Choice c = printing::fromMap(args.value(0).toMap());
            return QVariantMap{{QStringLiteral("settings"), printing::settings(c)},
                               {QStringLiteral("page-setup"), printing::pageSetup(c)}};
        };
        auto *ctl = new Ctl(req, answer, done);
        track(handle, ctl);
        m_dialogs->open(QStringLiteral("PrintDialog"), ctl, window);
    });
    w->setFuture(QtConcurrent::run(&cupsprint::printers));
}

void Service::preparePrint(const QDBusMessage &m)
{
    if (badArgs(m, "osssa{sv}a{sv}a{sv}"))
        return;
    const QVariantList a = m.arguments();
    const QDBusMessage call = m;
    QDBusConnection bus = m_bus;
    printWindow(m, a[3].toString(), vardict(a[4]), vardict(a[5]), vardict(a[6]),
                [this, call, bus, appId = a[1].toString()](uint response, const QVariantMap &res) mutable {
                    QVariantMap out = res;
                    if (response == 0) {
                        const printing::Choice c = printing::fromSettings(vardict(res.value(QStringLiteral("settings"))),
                                                                          vardict(res.value(QStringLiteral("page-setup"))));
                        out.insert(QStringLiteral("token"), m_printTokens.add(c, appId, QDateTime::currentDateTimeUtc()));
                    }
                    bus.send(call.createReply({response, out}));
                });
}

void Service::print(const QDBusMessage &m)
{
    if (badArgs(m, "osssha{sv}"))
        return;
    const QVariantList a = m.arguments();
    const QString title = a[3].toString();
    const QDBusUnixFileDescriptor fd = a[4].value<QDBusUnixFileDescriptor>();
    const QVariantMap options = vardict(a[5]);
    const QDBusMessage call = m;
    QDBusConnection bus = m_bus;
    auto job = [this, call, bus, title, fd](const printing::Choice &c) mutable {
        auto *w = new QFutureWatcher<QString>(this);
        connect(w, &QFutureWatcherBase::finished, this, [w, call, bus, c]() mutable {
            w->deleteLater();
            const QString error = w->result();
            if (!error.isEmpty())
                qWarning("[UQPORTAL-005] couldn't print to %s: %s", qPrintable(c.printer), qPrintable(error));
            bus.send(call.createReply({error.isEmpty() ? 0u : 2u, QVariantMap()}));
        });
        w->setFuture(send(c, title, fd));
    };
    printing::Choice chosen;
    if (m_printTokens.take(options.value(QStringLiteral("token")).toUInt(), a[1].toString(), QDateTime::currentDateTimeUtc(),
                           &chosen)) {
        m.setDelayedReply(true);
        job(chosen);
        return;
    }
    printWindow(m, title, {}, {}, options, [call, bus, job](uint response, const QVariantMap &res) mutable {
        if (response != 0) {
            bus.send(call.createReply({response, QVariantMap()}));
            return;
        }
        job(printing::fromSettings(vardict(res.value(QStringLiteral("settings"))),
                                   vardict(res.value(QStringLiteral("page-setup")))));
    });
}

} // namespace uqportal
