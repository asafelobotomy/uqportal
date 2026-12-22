#include "versions.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <QtConcurrent>
#include <algorithm>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>

namespace uqportal {

namespace versions {

namespace {

std::optional<dev_t> deviceOf(const QString &path)
{
    struct stat st;
    if (::lstat(QFile::encodeName(path).constData(), &st) != 0)
        return std::nullopt;
    return st.st_dev;
}

/// The store right in `top`, if it has one.
std::optional<Store> storeIn(const QString &top)
{
    const QString base = top == QLatin1String("/") ? QString() : top;
    for (const auto &[name, inside] : {std::pair{QStringLiteral("/.snapshots"), QStringLiteral("/snapshot")},
                                       std::pair{QStringLiteral("/.zfs/snapshot"), QString()}}) {
        const QString folder = base + name;
        const QFileInfo fi(folder);
        if (!fi.isDir() || fi.isSymLink())
            continue;
        return Store{folder, top, inside, ::access(QFile::encodeName(folder).constData(), R_OK | X_OK) != 0};
    }
    return std::nullopt;
}

/// The date and the description in snapper's info.xml; its date is in UTC.
void readSnapper(const QString &file, Version &v)
{
    QFile f(file);
    if (!QFileInfo(file).isFile() || !f.open(QIODevice::ReadOnly))
        return;
    QXmlStreamReader xml(f.read(64 * 1024));
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement)
            continue;
        if (xml.name() == QLatin1String("date")) {
            QDateTime at = QDateTime::fromString(xml.readElementText(), QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            at.setTimeZone(QTimeZone::UTC);
            v.taken = at.toLocalTime();
        } else if (xml.name() == QLatin1String("description")) {
            v.note = xml.readElementText().simplified().left(80);
        }
    }
}

/// ZFS keeps no date a person may read, but the tools that make snapshots write it in the name:
/// "autosnap_2026-12-20_10:05:01_daily", "zfs-auto-snap_hourly-2026-12-20-1005".
QDateTime dateInName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("(\\d{4})-(\\d\\d)-(\\d\\d)(?:[-_T](\\d\\d)[:.h-]?(\\d\\d))?"));
    const QRegularExpressionMatch m = re.match(name);
    if (!m.hasMatch())
        return {};
    return QDateTime(QDate(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt()),
                     QTime(m.captured(4).toInt(), m.captured(5).toInt()));
}

} // namespace

QString originalOf(const QString &path)
{
    static const QRegularExpression re(QStringLiteral("^(.*?)/(?:\\.snapshots/\\d+/snapshot|\\.zfs/snapshot/[^/]+)(/.*)?$"));
    const QRegularExpressionMatch m = re.match(path);
    if (!m.hasMatch())
        return {};
    const QString whole = m.captured(1) + m.captured(2);
    return whole.isEmpty() ? QStringLiteral("/") : whole;
}

Store storeFor(const QString &path)
{
    QString at = QDir::cleanPath(path);
    const std::optional<dev_t> drive = deviceOf(at);
    if (!at.startsWith(QLatin1Char('/')) || !drive)
        return {};
    for (;;) {
        if (deviceOf(at) != drive)
            return {}; // past the top of the drive: its snapshots don't hold this
        if (const std::optional<Store> s = storeIn(at))
            return *s;
        if (at == QLatin1String("/"))
            return {};
        at = QFileInfo(at).path();
    }
}

QList<Version> list(const QString &path, const Store &store, const std::atomic_bool &stop)
{
    const QString whole = QDir::cleanPath(path);
    const QString below = store.top == QLatin1String("/") ? whole : whole.mid(store.top.size());
    const QFileInfo now(whole);
    QStringList names = QDir(store.folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    QCollator byNumber(QLocale::c());
    byNumber.setNumericMode(true);
    std::sort(names.begin(), names.end(), [&](const QString &a, const QString &b) { return byNumber.compare(a, b) > 0; });

    QList<Version> out;
    for (const QString &name : std::as_const(names)) {
        if (stop)
            return out;
        const QString root = store.folder + QLatin1Char('/') + name + store.inside;
        const QFileInfo then(root + below);
        // A link then, or a file where there is a folder now, is a different thing.
        if (!then.exists() || then.isSymLink() || then.isDir() != now.isDir())
            continue;
        Version v;
        v.path = then.filePath();
        v.snapshot = name;
        v.dir = then.isDir();
        v.modified = then.lastModified();
        v.size = v.dir ? 0 : then.size();
        if (store.inside.isEmpty())
            v.taken = dateInName(name);
        else
            readSnapper(store.folder + QLatin1Char('/') + name + QStringLiteral("/info.xml"), v);
        out << v;
    }
    // Names don't always sort by age ("daily-…" before "hourly-…"); the dates do, where all have one.
    if (std::all_of(out.cbegin(), out.cend(), [](const Version &v) { return v.taken.isValid(); }))
        std::stable_sort(out.begin(), out.end(), [](const Version &a, const Version &b) { return a.taken > b.taken; });
    if (now.isDir())
        return out;
    QList<Version> different;
    for (const Version &v : std::as_const(out)) {
        const auto sameAs = [&v](const QDateTime &modified, qint64 size) { return v.modified == modified && v.size == size; };
        if (sameAs(now.lastModified(), now.size())
            || std::any_of(different.cbegin(), different.cend(), [&](const Version &d) { return sameAs(d.modified, d.size); }))
            continue;
        different << v;
    }
    return different;
}

QString datedName(const QString &name, bool dir, const QDateTime &when)
{
    // No colon: a name with one can't go onto a Windows drive.
    const QString date = QStringLiteral(" (%1)").arg(QLocale::c().toString(when, QStringLiteral("d MMM yyyy HH.mm")));
    const qsizetype dot = dir ? -1 : name.lastIndexOf(QLatin1Char('.'));
    return dot > 0 ? name.left(dot) + date + name.mid(dot) : name + date;
}

} // namespace versions

Versions::Versions(QObject *parent)
    : QObject(parent)
{
}

Versions::~Versions()
{
    stop();
}

void Versions::stop()
{
    if (m_stop)
        *m_stop = true;
    m_stop.reset();
    ++m_run;
}

QString Versions::datedName(const QString &name, bool dir, double ms) const
{
    return versions::datedName(name, dir, QDateTime::fromMSecsSinceEpoch(qint64(ms)));
}

void Versions::look(const QString &path)
{
    stop();
    m_stop = std::make_shared<std::atomic_bool>(false);
    const int run = m_run;
    m_found = {{QStringLiteral("path"), path}, {QStringLiteral("done"), false}, {QStringLiteral("rows"), QVariantList()}};
    emit foundChanged();
    QtConcurrent::run([path, stop = m_stop] {
        const versions::Store store = versions::storeFor(path);
        QVariantList rows;
        if (!store.folder.isEmpty() && !store.locked) {
            const auto ms = [](const QDateTime &t) { return t.isValid() ? t.toMSecsSinceEpoch() : 0; };
            const QList<versions::Version> all = versions::list(path, store, *stop);
            for (const versions::Version &v : all)
                rows << QVariantMap{{QStringLiteral("path"), v.path}, {QStringLiteral("snapshot"), v.snapshot},
                                    {QStringLiteral("note"), v.note}, {QStringLiteral("taken"), ms(v.taken)},
                                    {QStringLiteral("modified"), ms(v.modified)}, {QStringLiteral("size"), v.size},
                                    {QStringLiteral("dir"), v.dir}};
        }
        const char *state = store.folder.isEmpty() ? "none" : store.locked ? "locked" : rows.isEmpty() ? "same" : "ok";
        return QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("done"), true},
                           {QStringLiteral("state"), QString::fromLatin1(state)}, {QStringLiteral("store"), store.folder},
                           {QStringLiteral("rows"), rows}};
    }).then(this, [this, run](const QVariantMap &found) {
        if (run != m_run)
            return;
        m_found = found;
        emit foundChanged();
    });
}

} // namespace uqportal
