#include "request.h"

#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QMimeDatabase>
#include <QUrl>

QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusRule &r)
{
    a.beginStructure();
    a << r.type << r.pattern;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusRule &r)
{
    a.beginStructure();
    a >> r.type >> r.pattern;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusFilter &f)
{
    a.beginStructure();
    a << f.name << f.rules;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusFilter &f)
{
    a.beginStructure();
    a >> f.name >> f.rules;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusPair &p)
{
    a.beginStructure();
    a << p.first << p.second;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusPair &p)
{
    a.beginStructure();
    a >> p.first >> p.second;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const uqportal::DBusChoice &c)
{
    a.beginStructure();
    a << c.id << c.label << c.options << c.initial;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, uqportal::DBusChoice &c)
{
    a.beginStructure();
    a >> c.id >> c.label >> c.options >> c.initial;
    a.endStructure();
    return a;
}

namespace uqportal {

void registerDBusTypes()
{
    qDBusRegisterMetaType<DBusRule>();
    qDBusRegisterMetaType<QList<DBusRule>>();
    qDBusRegisterMetaType<DBusFilter>();
    qDBusRegisterMetaType<DBusFilters>();
    qDBusRegisterMetaType<DBusPair>();
    qDBusRegisterMetaType<DBusPairs>();
    qDBusRegisterMetaType<DBusChoice>();
    qDBusRegisterMetaType<DBusChoices>();
}

namespace {

// A value off the bus arrives as a QDBusArgument; one a test builds is the type itself.
template <typename T> bool take(const QVariant &v, T &out)
{
    if (v.canConvert<QDBusArgument>() && v.userType() == qMetaTypeId<QDBusArgument>()) {
        const auto arg = v.value<QDBusArgument>();
        const QString want = QString::fromLatin1(QDBusMetaType::typeToSignature(QMetaType::fromType<T>()));
        if (arg.currentSignature() != want)
            return false;
        arg >> out;
        return true;
    }
    if (v.canConvert<T>()) {
        out = v.value<T>();
        return true;
    }
    return false;
}

Filter toFilter(const DBusFilter &f)
{
    Filter out{f.name, {}, f};
    for (const DBusRule &r : f.rules) {
        if (r.type == 0 && !r.pattern.isEmpty())
            out.globs << r.pattern;
        else if (r.type == 1)
            out.globs << globsForMime(r.pattern);
    }
    out.globs.removeDuplicates();
    return out;
}

bool sameFilter(const DBusFilter &a, const DBusFilter &b)
{
    if (a.name != b.name || a.rules.size() != b.rules.size())
        return false;
    for (qsizetype i = 0; i < a.rules.size(); ++i)
        if (a.rules[i].type != b.rules[i].type || a.rules[i].pattern != b.rules[i].pattern)
            return false;
    return true;
}

} // namespace

QStringList globsForMime(const QString &mime)
{
    QMimeDatabase db;
    QStringList out;
    if (mime.endsWith(QLatin1String("/*"))) {
        const QString prefix = mime.left(mime.size() - 1);
        for (const QMimeType &t : db.allMimeTypes())
            if (t.name().startsWith(prefix))
                out << t.globPatterns();
    } else {
        const QMimeType t = db.mimeTypeForName(mime);
        if (t.isValid())
            out << t.globPatterns();
    }
    out.removeDuplicates();
    return out;
}

QVariantMap vardict(const QVariant &v)
{
    if (v.userType() != qMetaTypeId<QDBusArgument>())
        return v.toMap();
    const QDBusArgument arg = v.value<QDBusArgument>();
    QVariantMap m;
    arg.beginMap();
    while (!arg.atEnd()) {
        QString key;
        QDBusVariant value;
        arg.beginMapEntry();
        arg >> key >> value;
        arg.endMapEntry();
        QVariant inner = value.variant();
        if (inner.userType() == QMetaType::QByteArray) {
            const QByteArray b = inner.toByteArray();
            inner = QByteArray(b.constData(), b.size());
        }
        m.insert(key, inner);
    }
    arg.endMap();
    return m;
}

DBusChoices choicesIn(const QVariant &v)
{
    DBusChoices out;
    if (!take(v, out))
        out.clear();
    return out;
}

QVariantList choiceMaps(const DBusChoices &choices)
{
    QVariantList out;
    for (const DBusChoice &c : choices) {
        QVariantList opts;
        for (const DBusPair &o : c.options)
            opts << QVariantMap{{QStringLiteral("id"), o.first}, {QStringLiteral("label"), o.second}};
        out << QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("label"), c.label},
                           {QStringLiteral("options"), opts}, {QStringLiteral("initial"), c.initial}};
    }
    return out;
}

DBusPairs choicePairs(const QVariantList &answers)
{
    DBusPairs out;
    for (const QVariant &a : answers) {
        const QVariantList p = a.toList();
        out << DBusPair{p.value(0).toString(), p.value(1).toString()};
    }
    return out;
}

QString fromByteString(const QVariant &v)
{
    QByteArray b = v.toByteArray();
    while (b.endsWith('\0'))
        b.chop(1);
    return QFile::decodeName(b);
}

Request parseRequest(Request::Kind kind, const QString &appId, const QString &parentWindow,
                     const QString &title, const QVariantMap &o)
{
    Request r;
    r.kind = kind;
    r.appId = appId;
    r.parentWindow = parentWindow;
    r.title = title;
    r.acceptLabel = o.value(QStringLiteral("accept_label")).toString();
    if (o.contains(QStringLiteral("modal")))
        r.modal = o.value(QStringLiteral("modal")).toBool();
    if (kind == Request::Open) {
        r.multiple = o.value(QStringLiteral("multiple")).toBool();
        r.directory = o.value(QStringLiteral("directory")).toBool();
    }
    DBusFilters filters;
    if (take(o.value(QStringLiteral("filters")), filters))
        for (const DBusFilter &f : filters)
            r.filters << toFilter(f);
    DBusFilter current;
    if (o.contains(QStringLiteral("current_filter")) && take(o.value(QStringLiteral("current_filter")), current)) {
        for (qsizetype i = 0; i < r.filters.size(); ++i)
            if (sameFilter(r.filters[i].wire, current))
                r.currentFilter = int(i);
        // A current filter that isn't in the list is the only one, as the spec says.
        if (r.currentFilter < 0) {
            r.filters.prepend(toFilter(current));
            r.currentFilter = 0;
        }
    }
    if (r.currentFilter < 0 && !r.filters.isEmpty())
        r.currentFilter = 0;
    take(o.value(QStringLiteral("choices")), r.choices);
    r.currentName = o.value(QStringLiteral("current_name")).toString();
    r.currentFolder = fromByteString(o.value(QStringLiteral("current_folder")));
    r.currentFile = fromByteString(o.value(QStringLiteral("current_file")));
    if (kind == Request::SaveMany) {
        QList<QByteArray> files;
        const QVariant fv = o.value(QStringLiteral("files"));
        if (!take(fv, files))
            for (const QVariant &e : fv.toList())
                files << e.toByteArray();
        for (const QByteArray &f : files)
            r.files << fromByteString(f);
    }
    if (r.currentFolder.isEmpty() && !r.currentFile.isEmpty())
        r.currentFolder = QFileInfo(r.currentFile).absolutePath();
    if (r.currentName.isEmpty() && !r.currentFile.isEmpty())
        r.currentName = QFileInfo(r.currentFile).fileName();
    return r;
}

QStringList saveManyPaths(const QString &folder, const QStringList &names)
{
    QStringList out;
    QDir dir(folder);
    for (const QString &n : names) {
        // A name is a name, never a path: "../x" would write outside the folder.
        const QString base = QFileInfo(n).fileName();
        if (!base.isEmpty())
            out << dir.absoluteFilePath(base);
    }
    return out;
}

QVariantMap results(const Request &req, const QStringList &paths, const DBusPairs &choices,
                    int filterIndex)
{
    QVariantMap m;
    QStringList uris;
    for (const QString &p : paths)
        uris << QUrl::fromLocalFile(p).toString(QUrl::FullyEncoded);
    m.insert(QStringLiteral("uris"), uris);
    if (!choices.isEmpty())
        m.insert(QStringLiteral("choices"), QVariant::fromValue(choices));
    if (filterIndex >= 0 && filterIndex < req.filters.size())
        m.insert(QStringLiteral("current_filter"), QVariant::fromValue(req.filters[filterIndex].wire));
    m.insert(QStringLiteral("writable"), true);
    return m;
}

} // namespace uqportal
