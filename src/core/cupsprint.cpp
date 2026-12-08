#include "cupsprint.h"

#include <QFile>
#include <QSaveFile>

#include <cups/cups.h>

#include <unistd.h>

#include <memory>

namespace uqportal::cupsprint {

namespace {

constexpr qint64 kChunk = 64 * 1024;

/// Reads `fd` from its start (when it can seek) to its end, handing each piece to `take`, which
/// returns false to stop. False when reading failed or `take` stopped it.
template <typename Take> bool stream(int fd, QString *error, Take take)
{
    ::lseek(fd, 0, SEEK_SET);
    QFile in;
    if (!in.open(fd, QIODevice::ReadOnly | QIODevice::Unbuffered, QFileDevice::DontCloseHandle)) {
        *error = in.errorString();
        return false;
    }
    for (;;) {
        const QByteArray chunk = in.read(kChunk);
        if (in.error() != QFileDevice::NoError) {
            *error = in.errorString();
            return false;
        }
        if (chunk.isEmpty())
            return true;
        if (!take(chunk))
            return false;
    }
}

QString option(const cups_dest_t &d, const char *name)
{
    return QString::fromUtf8(cupsGetOption(name, d.num_options, d.options));
}

/// Two-sided, colour and the media a queue offers, from its IPP attributes.
void capabilities(const cups_dest_t &d, Printer &p)
{
    cups_dest_t copy = d;
    std::unique_ptr<cups_dinfo_t, decltype(&cupsFreeDestInfo)> info(cupsCopyDestInfo(CUPS_HTTP_DEFAULT, &copy),
                                                                     cupsFreeDestInfo);
    if (!info)
        return;
    p.duplex = cupsCheckDestSupported(CUPS_HTTP_DEFAULT, &copy, info.get(), CUPS_SIDES, CUPS_SIDES_TWO_SIDED_PORTRAIT);
    p.color = cupsCheckDestSupported(CUPS_HTTP_DEFAULT, &copy, info.get(), CUPS_PRINT_COLOR_MODE, CUPS_PRINT_COLOR_MODE_COLOR);
    if (ipp_attribute_t *media = cupsFindDestSupported(CUPS_HTTP_DEFAULT, &copy, info.get(), CUPS_MEDIA))
        for (int i = 0; i < ippGetCount(media); ++i)
            p.media << QString::fromUtf8(ippGetString(media, i, nullptr));
}

} // namespace

QList<Printer> printers()
{
    cups_dest_t *dests = nullptr;
    const int n = cupsGetDests2(CUPS_HTTP_DEFAULT, &dests);
    QList<Printer> out;
    for (int i = 0; i < n; ++i) {
        const cups_dest_t &d = dests[i];
        Printer p;
        p.name = QString::fromUtf8(d.name);
        if (d.instance)
            p.name += QLatin1Char('/') + QString::fromUtf8(d.instance);
        p.label = option(d, "printer-info");
        if (p.label.isEmpty())
            p.label = p.name;
        p.location = option(d, "printer-location");
        p.isDefault = d.is_default;
        capabilities(d, p);
        if (p.isDefault)
            out.prepend(p);
        else
            out << p;
    }
    cupsFreeDests(n, dests);
    return out;
}

bool submit(const QString &printer, const QString &title, int fd, const QList<QPair<QString, QString>> &options,
            QString *error)
{
    const QByteArray queue = printer.section(QLatin1Char('/'), 0, 0).toUtf8();
    const QByteArray name = title.toUtf8();
    cups_option_t *opts = nullptr;
    int count = 0;
    for (const auto &[key, value] : options)
        count = cupsAddOption(key.toUtf8().constData(), value.toUtf8().constData(), count, &opts);
    const int job = cupsCreateJob(CUPS_HTTP_DEFAULT, queue.constData(), name.constData(), count, opts);
    cupsFreeOptions(count, opts);
    if (job == 0) {
        *error = QString::fromUtf8(cupsLastErrorString());
        return false;
    }
    QString readError;
    const bool ok =
        cupsStartDocument(CUPS_HTTP_DEFAULT, queue.constData(), job, name.constData(), CUPS_FORMAT_AUTO, 1) == HTTP_STATUS_CONTINUE
        && stream(fd, &readError, [](const QByteArray &chunk) {
               return cupsWriteRequestData(CUPS_HTTP_DEFAULT, chunk.constData(), size_t(chunk.size())) == HTTP_STATUS_CONTINUE;
           });
    const bool finished = cupsFinishDocument(CUPS_HTTP_DEFAULT, queue.constData()) == IPP_STATUS_OK;
    if (!ok || !finished) {
        *error = readError.isEmpty() ? QString::fromUtf8(cupsLastErrorString()) : readError;
        cupsCancelJob2(CUPS_HTTP_DEFAULT, queue.constData(), job, 0);
        return false;
    }
    return true;
}

bool writeFile(int fd, const QString &path, QString *error)
{
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) {
        *error = out.errorString();
        return false;
    }
    if (!stream(fd, error, [&out](const QByteArray &chunk) { return out.write(chunk) == chunk.size(); })) {
        if (error->isEmpty())
            *error = out.errorString();
        return false;
    }
    if (!out.commit()) {
        *error = out.errorString();
        return false;
    }
    return true;
}

} // namespace uqportal::cupsprint
