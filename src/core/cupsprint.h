// The CUPS side of printing (libcups): the printers there are, what each can do, and sending a
// job. Every call talks to the CUPS server and a network printer can take seconds to answer, so
// run them off the window's thread. CUPS_SERVER chooses the server, as for lp.
#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

namespace uqportal::cupsprint {

struct Printer {
    QString name;     // the queue: "HP_LaserJet" (or "queue/instance")
    QString label;    // printer-info, else the name
    QString location; // printer-location
    bool isDefault = false;
    bool duplex = false;  // offers two-sided
    bool color = false;   // offers colour
    QStringList media;    // PWG media names it offers ("iso_a4_210x297mm"); empty when unknown
};

/// The CUPS queues, the default first; empty when there is no CUPS server.
QList<Printer> printers();

/// Sends what `fd` holds (read to its end) to `printer` as one job named `title`. CUPS works out
/// the format (PDF or PostScript from the apps that use the portal). False with `error` set when
/// the job couldn't be made or sent.
bool submit(const QString &printer, const QString &title, int fd, const QList<QPair<QString, QString>> &options,
            QString *error);

/// Copies what `fd` holds to `path` ("Print to file"), replacing it only once it is whole.
bool writeFile(int fd, const QString &path, QString *error);

} // namespace uqportal::cupsprint
