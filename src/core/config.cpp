#include "config.h"
#include "mounts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace uqportal::config {

namespace {

const QStringList kBool = {QStringLiteral("true"), QStringLiteral("false")};
// The list's columns after the name, in their one order: any of them ("none" for the name alone).
QStringList columnSets()
{
    static const QStringList all = {QStringLiteral("type"),    QStringLiteral("size"),  QStringLiteral("modified"),
                                    QStringLiteral("created"), QStringLiteral("owner"), QStringLiteral("perms")};
    QStringList out = {QStringLiteral("none")};
    for (int bits = 1; bits < (1 << all.size()); ++bits) {
        QStringList one;
        for (int i = 0; i < all.size(); ++i)
            if (bits & (1 << i))
                one << all[i];
        out << one.join(QLatin1Char(','));
    }
    return out;
}
const QStringList kZoom = {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")};

QString home() { return QDir::homePath(); }

QString xdg(const char *var, const QString &fallback)
{
    const QString v = qEnvironmentVariable(var);
    return QDir::isAbsolutePath(v) ? v : home() + fallback;
}

QString statePath()
{
    const QString o = qEnvironmentVariable("UQPORTAL_STATE");
    return !o.isEmpty() ? o : xdg("XDG_STATE_HOME", QStringLiteral("/.local/state")) + QStringLiteral("/uqportal/last-folders");
}

const Key *find(const QString &name)
{
    for (const Key &k : keys())
        if (k.name == name)
            return &k;
    return nullptr;
}

QString readText(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024)
        return QString();
    return QString::fromUtf8(f.readAll());
}

// `key = value` → (key, value); anything else → empty key.
std::pair<QString, QString> split(const QString &line)
{
    const QString t = line.trimmed();
    if (t.startsWith(QLatin1Char('#')))
        return {};
    const qsizetype eq = t.indexOf(QLatin1Char('='));
    if (eq <= 0)
        return {};
    return {t.left(eq).trimmed(), t.mid(eq + 1).trimmed()};
}

} // namespace

// A key without a list of values takes names with commas between them ("copy_path,star"), or "".
bool isIdList(const QString &value)
{
    static const QRegularExpression ids(QStringLiteral("^([a-z_]{1,24}(,[a-z_]{1,24}){0,40})?$"));
    return ids.match(value).hasMatch();
}

const QList<Key> &keys()
{
    static const QList<Key> k = {
        {QStringLiteral("show_hidden"), QStringLiteral("false"), kBool,
         QStringLiteral("Show hidden files (names starting with a dot)")},
        {QStringLiteral("sort"), QStringLiteral("name"),
         {QStringLiteral("name"), QStringLiteral("modified"), QStringLiteral("size"), QStringLiteral("type"),
          QStringLiteral("created"), QStringLiteral("ending")},
         QStringLiteral("Sort files by name, newest first, largest first, by type, newest made first, or by ending")},
        {QStringLiteral("expand"), QStringLiteral("true"), kBool,
         QStringLiteral("In the list, a folder's arrow opens it in place")},
        {QStringLiteral("sort_reverse"), QStringLiteral("false"), kBool,
         QStringLiteral("Turn the sort round: Z to A, oldest first, smallest first")},
        {QStringLiteral("folders_first"), QStringLiteral("true"), kBool,
         QStringLiteral("List folders before files")},
        {QStringLiteral("preview"), QStringLiteral("true"), kBool,
         QStringLiteral("Show a preview when the pointer rests on a file")},
        {QStringLiteral("view"), QStringLiteral("grid"), {QStringLiteral("list"), QStringLiteral("grid"), QStringLiteral("columns")},
         QStringLiteral("Show files as a list, a grid of thumbnails, or a list with the folders above it in columns")},
        {QStringLiteral("group"), QStringLiteral("none"),
         {QStringLiteral("none"), QStringLiteral("date"), QStringLiteral("type"), QStringLiteral("size"), QStringLiteral("name")},
         QStringLiteral("Show files in groups under headings: none, by date, type, size or first letter")},
        {QStringLiteral("zoom_list"), QStringLiteral("1"), kZoom,
         QStringLiteral("How big the list's rows and icons are, 0 (smallest) to 4 (Ctrl+wheel)")},
        {QStringLiteral("zoom_grid"), QStringLiteral("1"), kZoom,
         QStringLiteral("How big the grid's thumbnails are, 0 (smallest) to 4 (Ctrl+wheel)")},
        {QStringLiteral("columns"), QStringLiteral("type,size,modified"), columnSets(),
         QStringLiteral("The list's columns after the name: type, size, modified, created, owner, perms (comma-separated, in that order) or none")},
        {QStringLiteral("restore_tabs"), QStringLiteral("true"), kBool,
         QStringLiteral("The file manager opened without a folder shows the tabs it had when it last closed")},
        {QStringLiteral("per_folder_view"), QStringLiteral("false"), kBool,
         QStringLiteral("Each folder keeps its own view, sort, groups and zoom")},
        {QStringLiteral("thumbnails"), QStringLiteral("true"), kBool,
         QStringLiteral("Show thumbnails of pictures, videos and documents")},
        {QStringLiteral("search_below"), QStringLiteral("true"), kBool,
         QStringLiteral("Searching also looks in the folders below this one")},
        {QStringLiteral("search_inside"), QStringLiteral("false"), kBool,
         QStringLiteral("Searching also looks inside text files, for words they hold")},
        {QStringLiteral("single_click"), QStringLiteral("false"), kBool,
         QStringLiteral("In the file manager, one click opens a file or folder (Ctrl+click picks it)")},
        {QStringLiteral("confirm_trash"), QStringLiteral("false"), kBool,
         QStringLiteral("In the file manager, ask before moving things to the trash")},
        {QStringLiteral("git_dots"), QStringLiteral("false"), kBool,
         QStringLiteral("In the file manager, a dot by each git repo folder says its state (needs GutCheck)")},
        {QStringLiteral("show_recent"), QStringLiteral("true"), kBool,
         QStringLiteral("Show Recent, the files apps used lately, in the side list (every app's file picker too)")},
        {QStringLiteral("folder_sizes"), QStringLiteral("10"),
         {QStringLiteral("off"), QStringLiteral("1"), QStringLiteral("3"), QStringLiteral("5"), QStringLiteral("10"), QStringLiteral("all")},
         QStringLiteral("In the file manager, how much each folder holds, counted this many folders deep: 1, 3, 5, 10, all, or off")},
        {QStringLiteral("menu_hide"), QString(), {},
         QStringLiteral("Right-click entries left out of the file manager's menus (Choose menu entries… there): names with commas between them")},
        {QStringLiteral("start_in"), QStringLiteral("last"), {QStringLiteral("last"), QStringLiteral("home")},
         QStringLiteral("Open where the app last picked a file, or always in your home folder")},
    };
    return k;
}

QString path()
{
    const QString o = qEnvironmentVariable("UQPORTAL_CONFIG");
    return !o.isEmpty() ? o : xdg("XDG_CONFIG_HOME", QStringLiteral("/.config")) + QStringLiteral("/uqportal/config");
}

QVariantMap parse(const QString &text)
{
    QVariantMap m;
    for (const Key &k : keys())
        m.insert(k.name, k.fallback);
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const auto [key, value] = split(line);
        const Key *k = find(key);
        if (k && (k->allowed.contains(value) || (k->allowed.isEmpty() && isIdList(value))))
            m.insert(key, value);
    }
    return m;
}

QVariantMap load(const QString &file) { return parse(readText(file)); }

QString withValue(const QString &text, const QString &key, const QString &value, QString *error)
{
    const Key *k = find(key);
    if (!k) {
        *error = QStringLiteral("uqportal has no setting called “%1”.").arg(key);
        return text;
    }
    if (k->allowed.isEmpty() && !isIdList(value)) {
        *error = QStringLiteral("%1 is a list of names with commas between them, not “%2”.").arg(key, value);
        return text;
    }
    if (!value.isEmpty() && !k->allowed.isEmpty() && !k->allowed.contains(value)) {
        *error = QStringLiteral("%1 can be %2, not “%3”.").arg(key, k->allowed.join(QStringLiteral(" or ")), value);
        return text;
    }
    QStringList out;
    bool done = false;
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        if (split(line).first == key) {
            if (!done && !value.isEmpty())
                out << key + QStringLiteral(" = ") + value;
            done = true;
            continue;
        }
        out << line;
    }
    while (!out.isEmpty() && out.last().trimmed().isEmpty())
        out.removeLast();
    if (!done && !value.isEmpty())
        out << key + QStringLiteral(" = ") + value;
    return out.isEmpty() ? QString() : out.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

bool writeAtomically(const QString &file, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

bool set(const QString &key, const QString &value, QString *error, const QString &file)
{
    const QString before = readText(file);
    error->clear();
    const QString after = withValue(before, key, value, error);
    if (!error->isEmpty())
        return false;
    if (!writeAtomically(file, after.toUtf8())) {
        *error = QStringLiteral("Couldn't write %1.").arg(file);
        return false;
    }
    return true;
}

QString startFolder(const QString &appId, const QString &requested, const QVariantMap &cfg)
{
    // A network folder that doesn't answer within a moment isn't worth the wait: Home instead.
    if (!requested.isEmpty() && mounts::isDirWithin(requested, 800))
        return QDir(requested).absolutePath();
    if (cfg.value(QStringLiteral("start_in")).toString() == QLatin1String("last")) {
        const QString key = appId.isEmpty() ? QStringLiteral("-") : appId;
        for (const QString &line : readText(statePath()).split(QLatin1Char('\n'))) {
            const auto [k, v] = split(line);
            if (k == key && mounts::isDirWithin(v, 800))
                return v;
        }
    }
    return home();
}

void rememberFolder(const QString &appId, const QString &folder)
{
    const QString key = appId.isEmpty() ? QStringLiteral("-") : appId;
    if (key.contains(QLatin1Char('=')) || key.contains(QLatin1Char('\n')) || folder.contains(QLatin1Char('\n')))
        return;
    QStringList out;
    for (const QString &line : readText(statePath()).split(QLatin1Char('\n')))
        if (!line.trimmed().isEmpty() && split(line).first != key)
            out << line;
    out << key + QStringLiteral(" = ") + folder;
    // The newest 200 apps are enough.
    if (out.size() > 200)
        out = out.mid(out.size() - 200);
    writeAtomically(statePath(), (out.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
}

namespace {
QString windowPath(const QString &which)
{
    return QFileInfo(statePath()).absolutePath() + QStringLiteral("/window") + (which.isEmpty() ? which : QLatin1Char('-') + which);
}
} // namespace

QSize windowSize(const QString &which)
{
    const QStringList wh = readText(windowPath(which)).trimmed().split(QLatin1Char('x'));
    const int w = wh.value(0).toInt(), h = wh.value(1).toInt();
    if (w <= 0 || h <= 0)
        return which.isEmpty() ? QSize{980, 620} : QSize{1120, 700};
    return {qBound(640, w, 4000), qBound(420, h, 3000)};
}

void rememberWindowSize(const QSize &size, const QString &which)
{
    if (!size.isValid() || size == windowSize(which))
        return;
    writeAtomically(windowPath(which), QStringLiteral("%1x%2\n").arg(size.width()).arg(size.height()).toUtf8());
}

} // namespace uqportal::config
