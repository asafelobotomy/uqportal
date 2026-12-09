// Printing for org.freedesktop.impl.portal.Print: what the print window chose, as the
// GtkPrintSettings and GtkPageSetup vardicts the portal hands to the app (PreparePrint), and as
// CUPS job options (Print). Pure: no CUPS calls (cupsprint.h makes them).
//
// The app lays the pages out from these settings: it renders only the pages asked for
// (print-pages, page-ranges) on the paper and in the orientation chosen. What it leaves to the
// printer goes to CUPS: copies, collation, reverse order, odd or even pages, pages per sheet,
// two-sided, colour and the paper to take.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace uqportal::printing {

/// The printer name of "Print to file" in the settings, as GTK names it.
inline const QString kToFile = QStringLiteral("Print to File");

struct Paper {
    QString name;    // GTK's paper name: "iso_a4"
    QString pwg;     // the PWG media name CUPS takes: "iso_a4_210x297mm"
    QString display; // "A4"
    double width;    // mm, portrait
    double height;
};

/// The paper sizes offered: A4, Letter, Legal, A3, A5, B5, Executive, Tabloid.
const QList<Paper> &papers();

/// The paper `name` (GTK or PWG media name: "iso_a4", "iso_a4_210x297mm", "na_letter_8.5x11in"),
/// or A4 when it is unknown.
Paper paper(const QString &name);

/// The paper people near `locale` use ("en_US" → Letter, else A4).
QString defaultPaper(const QString &locale);

/// What the window chose (its answer).
struct Choice {
    QString printer = kToFile;
    int copies = 1;
    bool collate = true;
    bool reverse = false;
    QString pages = QStringLiteral("all"); // all, current, selection, ranges
    QString ranges;                        // as typed, 1-based: "1-3, 5"
    QString pageSet = QStringLiteral("all"); // all, even, odd
    int numberUp = 1;
    QString paper = QStringLiteral("iso_a4");
    bool landscape = false;
    QString duplex = QStringLiteral("simplex"); // simplex, horizontal (short edge), vertical (long edge)
    bool color = true;
    QString outputUri;                        // to file: file:///…
    QString outputFormat = QStringLiteral("pdf"); // to file: pdf, ps, svg
};

/// "1-3, 5,8-" style ranges as 1-based [first, last] pairs (last −1: to the end), in order.
/// Empty when anything in it isn't a page or a range.
QList<QPair<int, int>> parseRanges(const QString &text);

/// The settings vardict (GtkPrintSettings: every value a string, page-ranges 0-based).
QVariantMap settings(const Choice &c);

/// The page-setup vardict (GtkPageSetup: sizes and margins in mm as doubles).
QVariantMap pageSetup(const Choice &c);

/// A Choice back from the settings and page setup an app passes in, or that PreparePrint
/// returned: the window starts from it, and Print uses it. Missing keys keep the defaults.
Choice fromSettings(const QVariantMap &settings, const QVariantMap &pageSetup);

/// What the print window opens on: the app's settings, the first of `printers` (the default
/// first) when the app names none or one that is gone, else Print to file; the paper for
/// `locale` when the app names none; the first of `formats` when the app's isn't among them.
Choice start(const QVariantMap &settings, const QVariantMap &pageSetup, const QStringList &printers,
             const QString &locale, const QStringList &formats);

/// A Choice as the window reads and answers it (the same keys as Choice's members), and back.
/// Values of the wrong type or out of range keep the defaults.
QVariantMap toMap(const Choice &c);
Choice fromMap(const QVariantMap &m);

/// Where "Print to file" writes unless the app said: `title` (made a file name; "output" when
/// empty) with the format's extension, in `folder`, as a file:// URI.
QString defaultOutputUri(const QString &title, const QString &folder, const QString &format);

/// The CUPS job options for printing to `c.printer` (see the top of this file for which).
QList<QPair<QString, QString>> cupsOptions(const Choice &c);

/// The file "Print to file" writes: the local path of `c.outputUri`, its extension set to the
/// format's. Empty when the URI isn't a local file.
QString outputPath(const Choice &c);

/// What PreparePrint chose, kept for the Print call that follows with its token. A token is
/// random and belongs to the app that prepared it, so no other app can guess one and send its
/// own document to the printer or file somebody chose for that app.
class Tokens {
public:
    /// How long a token lasts: the app renders its document in between.
    static constexpr int kSeconds = 15 * 60;
    /// A new token for `c`, prepared by `appId` (never 0), valid for kSeconds after `now`.
    uint add(const Choice &c, const QString &appId, const QDateTime &now);
    /// The choice for `token` if `appId` prepared it and it is still valid; it can be used once.
    bool take(uint token, const QString &appId, const QDateTime &now, Choice *out);

private:
    struct Entry {
        Choice choice;
        QString appId;
        QDateTime until;
    };
    QHash<uint, Entry> m_entries;
};

} // namespace uqportal::printing
