#include "keeps.h"

#include "folderloader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace uqportal {

namespace {

QString stateDir()
{
    const QString env = qEnvironmentVariable("UQPORTAL_KEEPS");
    return !env.isEmpty() ? env : QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + QStringLiteral("/uqportal");
}

QString searchesPath() { return stateDir() + QStringLiteral("/searches"); }

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

bool write(const QString &file, const QString &text)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && out.write(text.toUtf8()) >= 0 && out.commit();
}

} // namespace

namespace starred {

QString statePath() { return stateDir() + QStringLiteral("/starred"); }

QStringList paths()
{
    QStringList out;
    for (const QString &line : readSmall(statePath()).split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        if (line.startsWith(QLatin1Char('/')) && !out.contains(line))
            out << line;
    return out;
}

QList<FileItem> items()
{
    const QString home = QDir::homePath();
    const QStringList all = paths();
    QList<FileItem> out;
    for (qsizetype i = 0; i < all.size(); ++i) {
        const QFileInfo fi(all[i]);
        if (!fi.exists() && !fi.isSymLink())
            continue;
        FileItem it = readItem(fi, true);
        it.hidden = false;
        it.used = all.size() - i; // the list's own order: newest star first
        const QString parent = fi.absolutePath();
        it.where = parent == home ? QStringLiteral("~")
                 : parent.startsWith(home + QLatin1Char('/')) ? QStringLiteral("~/") + parent.mid(home.size() + 1)
                                                               : parent;
        out << it;
    }
    return out;
}

} // namespace starred

namespace searches {

QList<Saved> parse(const QString &text)
{
    QList<Saved> out;
    for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList f = line.split(QLatin1Char('\t'));
        if (f.size() == 6 && !f[0].isEmpty() && f[1].startsWith(QLatin1Char('/')) && out.size() < 50)
            out << Saved{f[0], f[1], f[2], f[3], f[4], f[5]};
    }
    return out;
}

QString format(const QList<Saved> &all)
{
    QString out;
    for (const Saved &s : all)
        out += QStringList{s.name, s.folder, s.text, s.kind, s.when, s.size}.join(QLatin1Char('\t')) + QLatin1Char('\n');
    return out;
}

QString nameFor(const Saved &s, const QString &home)
{
    static const QHash<QString, QString> words = {
        {QStringLiteral("folder"), QStringLiteral("folders")},     {QStringLiteral("document"), QStringLiteral("documents")},
        {QStringLiteral("picture"), QStringLiteral("pictures")},   {QStringLiteral("music"), QStringLiteral("music")},
        {QStringLiteral("video"), QStringLiteral("videos")},       {QStringLiteral("archive"), QStringLiteral("archives")},
        {QStringLiteral("today"), QStringLiteral("today")},        {QStringLiteral("week"), QStringLiteral("this week")},
        {QStringLiteral("month"), QStringLiteral("this month")},   {QStringLiteral("year"), QStringLiteral("this year")},
        {QStringLiteral("small"), QStringLiteral("under 1 MB")},   {QStringLiteral("medium"), QStringLiteral("1 to 100 MB")},
        {QStringLiteral("large"), QStringLiteral("100 MB to 1 GB")}, {QStringLiteral("huge"), QStringLiteral("over 1 GB")}};
    const QString where = s.folder == home ? QStringLiteral("Home") : s.folder == QLatin1String("/") ? s.folder : QFileInfo(s.folder).fileName();
    QStringList parts{(s.text.isEmpty() ? QStringLiteral("Everything") : s.text) + QStringLiteral(" in ") + where};
    for (const QString &k : {s.kind, s.when, s.size})
        if (words.contains(k))
            parts << words.value(k);
    return parts.join(QStringLiteral(", "));
}

} // namespace searches

Keeps::Keeps(QObject *parent) : QObject(parent)
{
    QDir().mkpath(stateDir());
    m_watch.addPath(stateDir());
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, &Keeps::read);
    read();
}

void Keeps::read()
{
    const QStringList now = starred::paths();
    const QSet<QString> stars(now.cbegin(), now.cend());
    const QList<searches::Saved> kept = searches::parse(readSmall(searchesPath()));
    if (stars == m_starred && kept == m_searches)
        return;
    m_starred = stars;
    m_searches = kept;
    ++m_revision;
    emit changed();
}

QString Keeps::star(const QStringList &paths, bool on)
{
    QStringList all = starred::paths();
    for (const QString &p : paths) {
        all.removeAll(p);
        if (on && p.startsWith(QLatin1Char('/')) && !p.contains(QLatin1Char('\n')))
            all.prepend(p);
    }
    if (!write(starred::statePath(), all.join(QLatin1Char('\n')) + (all.isEmpty() ? QString() : QStringLiteral("\n"))))
        return QStringLiteral("Couldn't keep the stars: %1 can't be written.").arg(starred::statePath());
    read();
    return {};
}

QVariantList Keeps::searches() const
{
    QVariantList out;
    for (const searches::Saved &s : m_searches)
        out << QVariantMap{{QStringLiteral("name"), s.name},   {QStringLiteral("folder"), s.folder}, {QStringLiteral("text"), s.text},
                           {QStringLiteral("kind"), s.kind},   {QStringLiteral("when"), s.when},     {QStringLiteral("size"), s.size}};
    return out;
}

QString Keeps::saveSearch(const QVariantMap &search)
{
    const auto field = [&](const char *key) {
        return search.value(QLatin1String(key)).toString().remove(QLatin1Char('\t')).remove(QLatin1Char('\n'));
    };
    searches::Saved s{{}, field("folder"), field("text"), field("kind"), field("when"), field("size")};
    if (!s.folder.startsWith(QLatin1Char('/')) || (s.text.isEmpty() && s.kind.isEmpty() && s.when.isEmpty() && s.size.isEmpty()))
        return {};
    s.name = searches::nameFor(s, QDir::homePath());
    QList<searches::Saved> all = m_searches;
    all.removeIf([&](const searches::Saved &o) { return o.name == s.name; });
    all.prepend(s);
    if (!write(searchesPath(), searches::format(all)))
        return {};
    read();
    return s.name;
}

void Keeps::forgetSearch(const QString &name)
{
    QList<searches::Saved> all = m_searches;
    all.removeIf([&](const searches::Saved &o) { return o.name == name; });
    if (write(searchesPath(), searches::format(all)))
        read();
}

} // namespace uqportal
