// Print: the paper sizes, page ranges, the GtkPrintSettings and GtkPageSetup vardicts both ways,
// the CUPS job options, where "Print to file" writes, the tokens, and the copy to a file.
#include "cupsprint.h"
#include "printsettings.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

using namespace uqportal;
using printing::Choice;

class TstPrintSettings : public QObject {
    Q_OBJECT
private slots:
    void paperLookup()
    {
        QCOMPARE(printing::paper("iso_a4").display, QString("A4"));
        QCOMPARE(printing::paper("na_letter_8.5x11in").name, QString("na_letter"));
        QCOMPARE(printing::paper("unknown").name, QString("iso_a4"));
        QCOMPARE(printing::papers().size(), 8);
    }

    void defaultPaper()
    {
        QCOMPARE(printing::defaultPaper("en_US.UTF-8"), QString("na_letter"));
        QCOMPARE(printing::defaultPaper("fr_CA"), QString("na_letter"));
        QCOMPARE(printing::defaultPaper("en_GB.UTF-8"), QString("iso_a4"));
        QCOMPARE(printing::defaultPaper("C"), QString("iso_a4"));
    }

    void ranges()
    {
        using R = QList<QPair<int, int>>;
        QCOMPARE(printing::parseRanges("1-3, 5,8-"), (R{{1, 3}, {5, 5}, {8, -1}}));
        QCOMPARE(printing::parseRanges(" 2 "), (R{{2, 2}}));
        QVERIFY(printing::parseRanges("0").isEmpty());
        QVERIFY(printing::parseRanges("3-1").isEmpty());
        QVERIFY(printing::parseRanges("1, x").isEmpty());
        QVERIFY(printing::parseRanges("").isEmpty());
    }

    void settingsToPrinter()
    {
        Choice c;
        c.printer = "Laser";
        c.copies = 3;
        c.collate = false;
        c.pages = "ranges";
        c.ranges = "1-3, 5, 8-";
        c.pageSet = "odd";
        c.numberUp = 2;
        c.paper = "na_letter";
        c.landscape = true;
        c.duplex = "vertical";
        c.color = false;
        const QVariantMap s = printing::settings(c);
        QCOMPARE(s.value("printer").toString(), QString("Laser"));
        QCOMPARE(s.value("n-copies").toString(), QString("3"));
        QCOMPARE(s.value("collate").toString(), QString("false"));
        QCOMPARE(s.value("print-pages").toString(), QString("ranges"));
        QCOMPARE(s.value("page-ranges").toString(), QString("0-2,4,7-"));
        QCOMPARE(s.value("page-set").toString(), QString("odd"));
        QCOMPARE(s.value("number-up").toString(), QString("2"));
        QCOMPARE(s.value("orientation").toString(), QString("landscape"));
        QCOMPARE(s.value("paper-format").toString(), QString("na_letter"));
        QCOMPARE(s.value("duplex").toString(), QString("vertical"));
        QCOMPARE(s.value("use-color").toString(), QString("false"));
        QVERIFY(!s.contains("output-uri"));
        for (const QVariant &v : s)
            QCOMPARE(v.typeId(), QMetaType::QString);
    }

    void settingsToFile()
    {
        Choice c;
        c.outputUri = "file:///tmp/a.ps";
        c.outputFormat = "ps";
        const QVariantMap s = printing::settings(c);
        QCOMPARE(s.value("printer").toString(), printing::kToFile);
        QCOMPARE(s.value("output-uri").toString(), QString("file:///tmp/a.ps"));
        QCOMPARE(s.value("output-file-format").toString(), QString("ps"));
    }

    void pageSetup()
    {
        Choice c;
        c.paper = "iso_a3";
        c.landscape = true;
        const QVariantMap ps = printing::pageSetup(c);
        QCOMPARE(ps.value("Name").toString(), QString("iso_a3"));
        QCOMPARE(ps.value("DisplayName").toString(), QString("A3"));
        QCOMPARE(ps.value("Width").typeId(), QMetaType::Double);
        QCOMPARE(ps.value("Width").toDouble(), 297.0);
        QCOMPARE(ps.value("Height").toDouble(), 420.0);
        QCOMPARE(ps.value("Orientation").toString(), QString("landscape"));
    }

    void roundTrip()
    {
        Choice c;
        c.printer = "Laser";
        c.copies = 2;
        c.reverse = true;
        c.pages = "ranges";
        c.ranges = "2-4, 9-";
        c.pageSet = "even";
        c.numberUp = 4;
        c.paper = "iso_a5";
        c.landscape = true;
        c.duplex = "horizontal";
        const Choice back = printing::fromSettings(printing::settings(c), printing::pageSetup(c));
        QCOMPARE(printing::toMap(back), printing::toMap(c));
        QCOMPARE(printing::toMap(printing::fromMap(printing::toMap(c))), printing::toMap(c));
    }

    void fromSettingsDefaults()
    {
        const Choice c = printing::fromSettings({{"n-copies", "0"}, {"number-up", "3"}, {"duplex", "sideways"},
                                                 {"print-pages", "some"}, {"output-file-format", "doc"}},
                                                {});
        QCOMPARE(c.printer, printing::kToFile);
        QCOMPARE(c.copies, 1);
        QCOMPARE(c.numberUp, 1);
        QCOMPARE(c.duplex, QString("simplex"));
        QCOMPARE(c.pages, QString("all"));
        QCOMPARE(c.outputFormat, QString("pdf"));
        QCOMPARE(c.paper, QString("iso_a4"));
        QVERIFY(c.collate);
        QVERIFY(c.color);
    }

    void pageSetupWinsOverSettings()
    {
        const Choice c = printing::fromSettings({{"paper-format", "iso_a4"}, {"orientation", "portrait"}},
                                                {{"Name", "na_legal"}, {"Orientation", "reverse_landscape"}});
        QCOMPARE(c.paper, QString("na_legal"));
        QVERIFY(c.landscape);
    }

    void startOnTheDefaultPrinter()
    {
        const QStringList printers{"Office", "Laser"};
        QCOMPARE(printing::start({}, {}, printers, "en_GB", {"pdf"}).printer, QString("Office"));
        QCOMPARE(printing::start({{"printer", "Laser"}}, {}, printers, "en_GB", {"pdf"}).printer, QString("Laser"));
        QCOMPARE(printing::start({{"printer", "Gone"}}, {}, printers, "en_GB", {"pdf"}).printer, QString("Office"));
        QCOMPARE(printing::start({{"printer", "Gone"}}, {}, {}, "en_GB", {"pdf"}).printer, printing::kToFile);
        QCOMPARE(printing::start({{"printer", printing::kToFile}}, {}, printers, "en_GB", {"pdf"}).printer, printing::kToFile);
    }

    void startPaperAndFormat()
    {
        QCOMPARE(printing::start({}, {}, {}, "en_US.UTF-8", {"pdf"}).paper, QString("na_letter"));
        QCOMPARE(printing::start({}, {{"Name", "iso_a3"}}, {}, "en_US", {"pdf"}).paper, QString("iso_a3"));
        QCOMPARE(printing::start({{"paper-format", "iso_a5"}}, {}, {}, "en_US", {"pdf"}).paper, QString("iso_a5"));
        QCOMPARE(printing::start({{"output-file-format", "svg"}}, {}, {}, "C", {"pdf", "ps"}).outputFormat, QString("pdf"));
        QCOMPARE(printing::start({{"output-file-format", "ps"}}, {}, {}, "C", {"pdf", "ps"}).outputFormat, QString("ps"));
    }

    void fromMapBadRanges()
    {
        const Choice c = printing::fromMap({{"printer", "Laser"}, {"pages", "ranges"}, {"ranges", "5-2"}, {"copies", 2}});
        QCOMPARE(c.pages, QString("all"));
        QCOMPARE(c.copies, 2);
        QCOMPARE(c.printer, QString("Laser"));
    }

    void outputUri()
    {
        QCOMPARE(printing::defaultOutputUri("Report", "/home/u/Documents", "pdf"), QString("file:///home/u/Documents/Report.pdf"));
        QCOMPARE(printing::defaultOutputUri("a/b", "/tmp", "ps"), QString("file:///tmp/a-b.ps"));
        QCOMPARE(printing::defaultOutputUri("", "/tmp", "svg"), QString("file:///tmp/output.svg"));
        QCOMPARE(printing::defaultOutputUri(".hidden", "/tmp", "pdf"), QString("file:///tmp/output.pdf"));
    }

    void outputPath()
    {
        Choice c;
        c.outputUri = "file:///tmp/a.pdf";
        QCOMPARE(printing::outputPath(c), QString("/tmp/a.pdf"));
        c.outputFormat = "ps";
        QCOMPARE(printing::outputPath(c), QString("/tmp/a.ps"));
        c.outputUri = "file:///tmp/notes.v2";
        QCOMPARE(printing::outputPath(c), QString("/tmp/notes.v2.ps"));
        c.outputUri = "https://example.org/a.ps";
        QVERIFY(printing::outputPath(c).isEmpty());
    }

    void cupsOptions()
    {
        Choice c;
        c.printer = "Laser";
        QCOMPARE(printing::cupsOptions(c), (QList<QPair<QString, QString>>{{"copies", "1"},
                                                                           {"media", "iso_a4_210x297mm"},
                                                                           {"sides", "one-sided"},
                                                                           {"print-color-mode", "color"}}));
        c.copies = 2;
        c.collate = false;
        c.reverse = true;
        c.pageSet = "even";
        c.numberUp = 4;
        c.duplex = "horizontal";
        c.color = false;
        const auto o = printing::cupsOptions(c);
        QVERIFY(o.contains({"collate", "false"}));
        QVERIFY(o.contains({"outputorder", "reverse"}));
        QVERIFY(o.contains({"page-set", "even"}));
        QVERIFY(o.contains({"number-up", "4"}));
        QVERIFY(o.contains({"sides", "two-sided-short-edge"}));
        QVERIFY(o.contains({"print-color-mode", "monochrome"}));
    }

    void tokens()
    {
        printing::Tokens t;
        const QDateTime now = QDateTime::fromSecsSinceEpoch(1'000'000, QTimeZone::UTC);
        Choice c;
        c.printer = "Laser";
        const uint a = t.add(c, "org.example.Editor", now);
        const uint b = t.add(c, "org.example.Editor", now);
        QVERIFY(a != 0 && b != 0 && a != b);
        QVERIFY(b != a + 1); // not counted up: a neighbour's token can't be guessed
        Choice out;
        QVERIFY(!t.take(0, "org.example.Editor", now, &out));
        // Another app can't use it, and trying doesn't spend it.
        QVERIFY(!t.take(a, "org.example.Other", now.addSecs(60), &out));
        QVERIFY(t.take(a, "org.example.Editor", now.addSecs(60), &out));
        QCOMPARE(out.printer, QString("Laser"));
        QVERIFY(!t.take(a, "org.example.Editor", now.addSecs(60), &out));
        QVERIFY(!t.take(b, "org.example.Editor", now.addSecs(printing::Tokens::kSeconds + 1), &out));
    }

    void writeFileFromStart()
    {
        QTemporaryDir dir;
        QFile src(dir.filePath("in"));
        QVERIFY(src.open(QIODevice::ReadWrite));
        const QByteArray body = QByteArray("%PDF-1.7\n") + QByteArray(200'000, 'x');
        src.write(body);
        src.flush();
        QString error;
        const QString out = dir.filePath("out.pdf");
        QVERIFY2(cupsprint::writeFile(src.handle(), out, &error), qPrintable(error));
        QFile written(out);
        QVERIFY(written.open(QIODevice::ReadOnly));
        QCOMPARE(written.readAll(), body);
    }

    void writeFileFromPipe()
    {
        int fds[2];
        QCOMPARE(::pipe(fds), 0);
        const QByteArray body("%!PS-Adobe-3.0\n");
        QCOMPARE(::write(fds[1], body.constData(), size_t(body.size())), ssize_t(body.size()));
        ::close(fds[1]);
        QTemporaryDir dir;
        QString error;
        QVERIFY2(cupsprint::writeFile(fds[0], dir.filePath("out.ps"), &error), qPrintable(error));
        ::close(fds[0]);
        QFile written(dir.filePath("out.ps"));
        QVERIFY(written.open(QIODevice::ReadOnly));
        QCOMPARE(written.readAll(), body);
    }

    void writeFileNowhere()
    {
        QTemporaryDir dir;
        QFile src(dir.filePath("in"));
        QVERIFY(src.open(QIODevice::ReadWrite));
        src.write("x");
        src.flush();
        QString error;
        QVERIFY(!cupsprint::writeFile(src.handle(), dir.filePath("missing/out.pdf"), &error));
        QVERIFY(!error.isEmpty());
    }

    void submitWithoutServer()
    {
        qputenv("CUPS_SERVER", QFile::encodeName(QTemporaryDir().path() + "/none.sock"));
        QString error;
        QVERIFY(!cupsprint::submit("Laser", "t", -1, {}, &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstPrintSettings)
#include "tst_printsettings.moc"
