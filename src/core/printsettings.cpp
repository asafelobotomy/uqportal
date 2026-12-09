#include "printsettings.h"

#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrl>

namespace uqportal::printing {

namespace {

QString boolText(bool b) { return b ? QStringLiteral("true") : QStringLiteral("false"); }

QString text(const QVariantMap &m, const char *key) { return m.value(QLatin1String(key)).toString(); }

const QStringList kPages = {QStringLiteral("all"), QStringLiteral("current"), QStringLiteral("selection"), QStringLiteral("ranges")};
const QStringList kPageSets = {QStringLiteral("all"), QStringLiteral("even"), QStringLiteral("odd")};
const QStringList kDuplex = {QStringLiteral("simplex"), QStringLiteral("horizontal"), QStringLiteral("vertical")};
const QStringList kFormats = {QStringLiteral("pdf"), QStringLiteral("ps"), QStringLiteral("svg")};

QString oneOf(const QString &value, const QStringList &allowed, const QString &otherwise)
{
    return allowed.contains(value) ? value : otherwise;
}

} // namespace

const QList<Paper> &papers()
{
    static const QList<Paper> list = {
        {QStringLiteral("iso_a4"), QStringLiteral("iso_a4_210x297mm"), QStringLiteral("A4"), 210, 297},
        {QStringLiteral("na_letter"), QStringLiteral("na_letter_8.5x11in"), QStringLiteral("Letter"), 215.9, 279.4},
        {QStringLiteral("na_legal"), QStringLiteral("na_legal_8.5x14in"), QStringLiteral("Legal"), 215.9, 355.6},
        {QStringLiteral("iso_a3"), QStringLiteral("iso_a3_297x420mm"), QStringLiteral("A3"), 297, 420},
        {QStringLiteral("iso_a5"), QStringLiteral("iso_a5_148x210mm"), QStringLiteral("A5"), 148, 210},
        {QStringLiteral("iso_b5"), QStringLiteral("iso_b5_176x250mm"), QStringLiteral("B5"), 176, 250},
        {QStringLiteral("na_executive"), QStringLiteral("na_executive_7.25x10.5in"), QStringLiteral("Executive"), 184.15, 266.7},
        {QStringLiteral("na_ledger"), QStringLiteral("na_ledger_11x17in"), QStringLiteral("Tabloid"), 279.4, 431.8},
    };
    return list;
}

Paper paper(const QString &name)
{
    for (const Paper &p : papers())
        if (p.name == name || p.pwg == name)
            return p;
    return papers().first();
}

QString defaultPaper(const QString &locale)
{
    static const QStringList letter = {QStringLiteral("US"), QStringLiteral("CA"), QStringLiteral("MX"), QStringLiteral("PH"),
                                       QStringLiteral("CL"), QStringLiteral("CO"), QStringLiteral("VE")};
    const QString country = locale.section(QLatin1Char('.'), 0, 0).section(QLatin1Char('_'), 1, 1);
    return letter.contains(country) ? QStringLiteral("na_letter") : QStringLiteral("iso_a4");
}

QList<QPair<int, int>> parseRanges(const QString &text)
{
    static const QRegularExpression part(QStringLiteral("^\\s*(\\d+)\\s*(?:(-)\\s*(\\d*)\\s*)?$"));
    QList<QPair<int, int>> out;
    for (const QString &p : text.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QRegularExpressionMatch m = part.match(p);
        if (!m.hasMatch())
            return {};
        const int first = m.captured(1).toInt();
        const int last = m.captured(2).isEmpty() ? first : m.captured(3).isEmpty() ? -1 : m.captured(3).toInt();
        if (first < 1 || (last != -1 && last < first))
            return {};
        out << QPair<int, int>{first, last};
    }
    return out;
}

QVariantMap settings(const Choice &c)
{
    const Paper p = paper(c.paper);
    QVariantMap s{{QStringLiteral("printer"), c.printer},
                  {QStringLiteral("n-copies"), QString::number(c.copies)},
                  {QStringLiteral("collate"), boolText(c.collate)},
                  {QStringLiteral("reverse"), boolText(c.reverse)},
                  {QStringLiteral("print-pages"), c.pages},
                  {QStringLiteral("page-set"), c.pageSet},
                  {QStringLiteral("number-up"), QString::number(c.numberUp)},
                  {QStringLiteral("orientation"), c.landscape ? QStringLiteral("landscape") : QStringLiteral("portrait")},
                  {QStringLiteral("paper-format"), p.name},
                  {QStringLiteral("paper-width"), QString::number(p.width)},
                  {QStringLiteral("paper-height"), QString::number(p.height)},
                  {QStringLiteral("duplex"), c.duplex},
                  {QStringLiteral("use-color"), boolText(c.color)}};
    if (c.pages == QLatin1String("ranges")) {
        QStringList zeroBased;
        for (const auto &[first, last] : parseRanges(c.ranges))
            zeroBased << (first == last ? QString::number(first - 1)
                                        : QString::number(first - 1) + QLatin1Char('-') + (last < 0 ? QString() : QString::number(last - 1)));
        s.insert(QStringLiteral("page-ranges"), zeroBased.join(QLatin1Char(',')));
    }
    if (c.printer == kToFile) {
        s.insert(QStringLiteral("output-uri"), c.outputUri);
        s.insert(QStringLiteral("output-file-format"), c.outputFormat);
    }
    return s;
}

QVariantMap pageSetup(const Choice &c)
{
    const Paper p = paper(c.paper);
    // GTK's default margins for a paper without a printer's own: a quarter inch.
    const double margin = 6.35;
    return {{QStringLiteral("PPDName"), QString()},
            {QStringLiteral("Name"), p.name},
            {QStringLiteral("DisplayName"), p.display},
            {QStringLiteral("Width"), p.width},
            {QStringLiteral("Height"), p.height},
            {QStringLiteral("MarginTop"), margin},
            {QStringLiteral("MarginBottom"), margin},
            {QStringLiteral("MarginLeft"), margin},
            {QStringLiteral("MarginRight"), margin},
            {QStringLiteral("Orientation"), c.landscape ? QStringLiteral("landscape") : QStringLiteral("portrait")}};
}

Choice fromSettings(const QVariantMap &s, const QVariantMap &ps)
{
    Choice c;
    if (!text(s, "printer").isEmpty())
        c.printer = text(s, "printer");
    c.copies = qBound(1, text(s, "n-copies").toInt(), 999);
    c.collate = text(s, "collate") != QLatin1String("false");
    c.reverse = text(s, "reverse") == QLatin1String("true");
    c.pages = oneOf(text(s, "print-pages"), kPages, c.pages);
    if (c.pages == QLatin1String("ranges")) {
        QStringList oneBased;
        for (const QString &r : text(s, "page-ranges").split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QStringList ends = r.split(QLatin1Char('-'));
            QStringList shown;
            for (const QString &e : ends)
                shown << (e.trimmed().isEmpty() ? QString() : QString::number(e.trimmed().toInt() + 1));
            oneBased << shown.join(QLatin1Char('-'));
        }
        c.ranges = oneBased.join(QStringLiteral(", "));
    }
    c.pageSet = oneOf(text(s, "page-set"), kPageSets, c.pageSet);
    const int up = text(s, "number-up").toInt();
    c.numberUp = QList<int>{1, 2, 4, 6, 9, 16}.contains(up) ? up : 1;
    const QString paperName = !text(ps, "Name").isEmpty() ? text(ps, "Name") : text(s, "paper-format");
    if (!paperName.isEmpty())
        c.paper = paper(paperName).name;
    const QString orientation = !text(ps, "Orientation").isEmpty() ? text(ps, "Orientation") : text(s, "orientation");
    c.landscape = orientation.endsWith(QLatin1String("landscape"));
    c.duplex = oneOf(text(s, "duplex"), kDuplex, c.duplex);
    c.color = text(s, "use-color") != QLatin1String("false");
    c.outputUri = text(s, "output-uri");
    c.outputFormat = oneOf(text(s, "output-file-format"), kFormats, c.outputFormat);
    return c;
}

Choice start(const QVariantMap &settings, const QVariantMap &pageSetup, const QStringList &printers,
             const QString &locale, const QStringList &formats)
{
    Choice c = fromSettings(settings, pageSetup);
    const bool named = settings.contains(QStringLiteral("printer"));
    if (!named || (c.printer != kToFile && !printers.contains(c.printer)))
        c.printer = printers.isEmpty() ? kToFile : printers.first();
    if (!pageSetup.contains(QStringLiteral("Name")) && !settings.contains(QStringLiteral("paper-format")))
        c.paper = defaultPaper(locale);
    if (!formats.isEmpty() && !formats.contains(c.outputFormat))
        c.outputFormat = formats.first();
    return c;
}

QVariantMap toMap(const Choice &c)
{
    return {{QStringLiteral("printer"), c.printer},     {QStringLiteral("copies"), c.copies},
            {QStringLiteral("collate"), c.collate},     {QStringLiteral("reverse"), c.reverse},
            {QStringLiteral("pages"), c.pages},         {QStringLiteral("ranges"), c.ranges},
            {QStringLiteral("pageSet"), c.pageSet},     {QStringLiteral("numberUp"), c.numberUp},
            {QStringLiteral("paper"), c.paper},         {QStringLiteral("landscape"), c.landscape},
            {QStringLiteral("duplex"), c.duplex},       {QStringLiteral("color"), c.color},
            {QStringLiteral("outputUri"), c.outputUri}, {QStringLiteral("outputFormat"), c.outputFormat}};
}

Choice fromMap(const QVariantMap &m)
{
    QVariantMap s{{QStringLiteral("printer"), m.value(QStringLiteral("printer"))},
                  {QStringLiteral("n-copies"), m.value(QStringLiteral("copies"))},
                  {QStringLiteral("collate"), boolText(m.value(QStringLiteral("collate"), true).toBool())},
                  {QStringLiteral("reverse"), boolText(m.value(QStringLiteral("reverse")).toBool())},
                  {QStringLiteral("print-pages"), m.value(QStringLiteral("pages"))},
                  {QStringLiteral("page-set"), m.value(QStringLiteral("pageSet"))},
                  {QStringLiteral("number-up"), m.value(QStringLiteral("numberUp"))},
                  {QStringLiteral("paper-format"), m.value(QStringLiteral("paper"))},
                  {QStringLiteral("orientation"), m.value(QStringLiteral("landscape")).toBool() ? QStringLiteral("landscape") : QStringLiteral("portrait")},
                  {QStringLiteral("duplex"), m.value(QStringLiteral("duplex"))},
                  {QStringLiteral("use-color"), boolText(m.value(QStringLiteral("color"), true).toBool())},
                  {QStringLiteral("output-uri"), m.value(QStringLiteral("outputUri"))},
                  {QStringLiteral("output-file-format"), m.value(QStringLiteral("outputFormat"))}};
    Choice c = fromSettings(s, {});
    if (c.pages == QLatin1String("ranges")) {
        c.ranges = m.value(QStringLiteral("ranges")).toString();
        if (parseRanges(c.ranges).isEmpty())
            c.pages = QStringLiteral("all");
    }
    return c;
}

QString defaultOutputUri(const QString &title, const QString &folder, const QString &format)
{
    QString name = title;
    name.replace(QLatin1Char('/'), QLatin1Char('-'));
    name = name.simplified();
    if (name.isEmpty() || name.startsWith(QLatin1Char('.')))
        name = QStringLiteral("output");
    return QUrl::fromLocalFile(QDir(folder).filePath(name + QLatin1Char('.') + format)).toString();
}

QList<QPair<QString, QString>> cupsOptions(const Choice &c)
{
    QList<QPair<QString, QString>> o;
    o << QPair<QString, QString>{QStringLiteral("copies"), QString::number(c.copies)};
    if (c.copies > 1)
        o << QPair<QString, QString>{QStringLiteral("collate"), boolText(c.collate)};
    if (c.reverse)
        o << QPair<QString, QString>{QStringLiteral("outputorder"), QStringLiteral("reverse")};
    if (c.pageSet != QLatin1String("all"))
        o << QPair<QString, QString>{QStringLiteral("page-set"), c.pageSet};
    if (c.numberUp > 1)
        o << QPair<QString, QString>{QStringLiteral("number-up"), QString::number(c.numberUp)};
    o << QPair<QString, QString>{QStringLiteral("media"), paper(c.paper).pwg};
    // GTK's "horizontal" duplex is the one that turns over the short edge.
    const QString sides = c.duplex == QLatin1String("horizontal") ? QStringLiteral("two-sided-short-edge")
                          : c.duplex == QLatin1String("vertical") ? QStringLiteral("two-sided-long-edge")
                                                                  : QStringLiteral("one-sided");
    o << QPair<QString, QString>{QStringLiteral("sides"), sides};
    o << QPair<QString, QString>{QStringLiteral("print-color-mode"), c.color ? QStringLiteral("color") : QStringLiteral("monochrome")};
    return o;
}

QString outputPath(const Choice &c)
{
    const QUrl u(c.outputUri);
    if (!u.isLocalFile() || u.toLocalFile().isEmpty())
        return QString();
    const QFileInfo f(u.toLocalFile());
    const QString ext = QLatin1Char('.') + c.outputFormat;
    if (f.fileName().endsWith(ext, Qt::CaseInsensitive))
        return f.filePath();
    const QString base = f.suffix().isEmpty() || !kFormats.contains(f.suffix().toLower()) ? f.fileName() : f.completeBaseName();
    return f.dir().filePath(base + ext);
}

uint Tokens::add(const Choice &c, const QString &appId, const QDateTime &now)
{
    for (auto it = m_entries.begin(); it != m_entries.end();)
        it = it->until < now ? m_entries.erase(it) : std::next(it);
    uint token = 0;
    while (token == 0 || m_entries.contains(token))
        token = QRandomGenerator::system()->generate();
    m_entries.insert(token, {c, appId, now.addSecs(kSeconds)});
    return token;
}

bool Tokens::take(uint token, const QString &appId, const QDateTime &now, Choice *out)
{
    const auto it = m_entries.constFind(token);
    // Another app's token is as good as none, and stays for its own app.
    if (it == m_entries.cend() || it->appId != appId)
        return false;
    const Entry e = *it;
    m_entries.erase(it);
    if (e.until < now)
        return false;
    *out = e.choice;
    return true;
}

} // namespace uqportal::printing
