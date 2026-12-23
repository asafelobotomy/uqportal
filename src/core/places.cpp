#include "places.h"
#include "lists.h"
#include "archivefs.h"
#include "changed.h"
#include "mounts.h"
#include "recent.h"
#include "trash.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDirIterator>
#include <QImageReader>
#include <QMimeDatabase>
#include <QStorageInfo>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QUrl>

namespace uqportal {

namespace {

QVariantMap place(const QString &name, const QString &path, const QString &icon, const QString &section)
{
    return {{QStringLiteral("name"), name}, {QStringLiteral("path"), path},
            {QStringLiteral("icon"), icon}, {QStringLiteral("section"), section}};
}

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(f.readAll());
}

} // namespace

QString Fs::home() const { return QDir::homePath(); }

QVariantList Fs::places() const
{
    QVariantList out;
    const QString h = home();
    out << place(QStringLiteral("Home"), h, QStringLiteral("user-home"), QStringLiteral("places"));
    // Starred shows once something that is still there has a star.
    const QStringList stars = starred::paths();
    if (std::any_of(stars.cbegin(), stars.cend(), [](const QString &p) { return QFileInfo::exists(p); }))
        out << place(QStringLiteral("Starred"), starred::kPlace, QStringLiteral("starred"), QStringLiteral("places"));
    out << place(QStringLiteral("Recent"), recent::kPlace, QStringLiteral("document-open-recent"), QStringLiteral("places"));
    out << place(QStringLiteral("Recent locations"), recentfolders::kPlace, QStringLiteral("folder-open-recent"), QStringLiteral("places"));
    out << place(QStringLiteral("Changed today"), changed::kToday, QStringLiteral("view-calendar-day"), QStringLiteral("places"));
    out << place(QStringLiteral("Changed yesterday"), changed::kYesterday, QStringLiteral("view-calendar-day"), QStringLiteral("places"));
    struct Std {
        QStandardPaths::StandardLocation loc;
        const char *icon;
    };
    const Std std[] = {{QStandardPaths::DesktopLocation, "user-desktop"},
                       {QStandardPaths::DocumentsLocation, "folder-documents"},
                       {QStandardPaths::DownloadLocation, "folder-download"},
                       {QStandardPaths::MusicLocation, "folder-music"},
                       {QStandardPaths::PicturesLocation, "folder-pictures"},
                       {QStandardPaths::MoviesLocation, "folder-videos"}};
    for (const Std &s : std) {
        const QString p = QStandardPaths::writableLocation(s.loc);
        if (!p.isEmpty() && p != h && QFileInfo(p).isDir())
            out << place(QFileInfo(p).fileName(), p, QString::fromLatin1(s.icon), QStringLiteral("places"));
    }
    // The full bin when anything is in any trash, as other file managers show it.
    bool full = false;
    for (const QString &dir : trash::dirs())
        full = full || !QDir(dir + QStringLiteral("/files")).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    out << place(QStringLiteral("Trash"), trash::kPlace, full ? QStringLiteral("user-trash-full") : QStringLiteral("user-trash"),
                 QStringLiteral("places"));
    QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!QDir::isAbsolutePath(cfg))
        cfg = h + QStringLiteral("/.config");
    for (const QVariant &b : parseBookmarks(readSmall(cfg + QStringLiteral("/gtk-3.0/bookmarks")))) {
        const QVariantMap m = b.toMap();
        const QString path = m.value(QStringLiteral("path")).toString();
        // Network bookmarks are listed without a look (their server may be gone; opening one
        // says so without freezing). Local ones only while they are there.
        const bool remote = mounts::isSlow(path);
        if (remote || QFileInfo(path).isDir())
            out << place(m.value(QStringLiteral("name")).toString(), path,
                         remote ? QStringLiteral("folder-network") : QStringLiteral("folder"),
                         QStringLiteral("bookmarks"));
    }
    out << place(QStringLiteral("Computer"), QStringLiteral("/"), QStringLiteral("drive-harddisk"),
                 QStringLiteral("drives"));
    const QString user = qEnvironmentVariable("USER");
    if (!user.isEmpty()) {
        const QDir media(QStringLiteral("/run/media/") + user);
        for (const QFileInfo &fi : media.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
            out << place(fi.fileName(), fi.absoluteFilePath(), QStringLiteral("drive-removable-media"),
                         QStringLiteral("drives"));
    }
    return out;
}

QVariantList Fs::parseBookmarks(const QString &text)
{
    QVariantList out;
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const QString t = line.trimmed();
        if (!t.startsWith(QLatin1String("file://")))
            continue;
        const qsizetype sp = t.indexOf(QLatin1Char(' '));
        const QUrl url(sp < 0 ? t : t.left(sp));
        const QString path = url.toLocalFile();
        if (path.isEmpty())
            continue;
        QString name = sp < 0 ? QString() : t.mid(sp + 1).trimmed();
        if (name.isEmpty())
            name = QFileInfo(path).fileName();
        out << QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("path"), path}};
    }
    return out;
}

QString Fs::resolve(const QString &typed, const QString &base) const
{
    if (typed.isEmpty())
        return QString();
    if (isListPlace(typed))
        return typed;
    if (archivefs::isAddress(typed)) {
        const std::optional<archivefs::Address> a = archivefs::parse(typed);
        return a ? archivefs::address(a->archive, a->inner) : typed;
    }
    QString p = typed;
    QString from = isListPlace(base) ? home() : base;
    if (const std::optional<archivefs::Address> a = archivefs::parse(base))
        from = QFileInfo(a->archive).absolutePath();
    if (p == QLatin1String("~"))
        p = home();
    else if (p.startsWith(QLatin1String("~/")))
        p = home() + p.mid(1);
    else if (!QDir::isAbsolutePath(p))
        p = from + QLatin1Char('/') + p;
    const bool slash = p.endsWith(QLatin1Char('/')) && p.size() > 1;
    p = QDir::cleanPath(p);
    return slash && p != QLatin1String("/") ? p + QLatin1Char('/') : p;
}

QStringList Fs::complete(const QString &typed, const QString &base, bool dirsOnly) const
{
    const QString full = resolve(typed, base);
    if (full.isEmpty())
        return {};
    const qsizetype cut = full.lastIndexOf(QLatin1Char('/'));
    const QString dir = cut <= 0 ? QStringLiteral("/") : full.left(cut);
    const QString stem = full.mid(cut + 1);
    // No completion from a network folder that doesn't answer at once (Tab mustn't freeze).
    if (!mounts::probe(dir, 300).answered)
        return {};
    QDir::Filters f = QDir::NoDotAndDotDot | QDir::Dirs | (dirsOnly ? QDir::Filters() : QDir::Files);
    if (stem.startsWith(QLatin1Char('.')))
        f |= QDir::Hidden;
    QStringList out;
    const QString prefix = dir == QLatin1String("/") ? QStringLiteral("/") : dir + QLatin1Char('/');
    for (const QFileInfo &fi : QDir(dir).entryInfoList(f, QDir::Name | QDir::IgnoreCase | QDir::DirsFirst)) {
        if (!fi.fileName().startsWith(stem, Qt::CaseInsensitive))
            continue;
        out << prefix + fi.fileName() + (fi.isDir() ? QStringLiteral("/") : QString());
        if (out.size() >= 50)
            break;
    }
    return out;
}

// These run on the window's thread: on a network mount they wait at most 1.5 s.
// An address in an archive counts as a folder while the archive is there; the list says
// if the folder isn't in it.
bool Fs::isDir(const QString &path) const
{
    if (archivefs::isAddress(path)) {
        const std::optional<archivefs::Address> a = archivefs::parse(path);
        return a && QFileInfo(a->archive).isFile();
    }
    return mounts::probe(path, 1500).dir;
}
bool Fs::exists(const QString &path) const { return mounts::probe(path, 1500).exists; }
bool Fs::isSlow(const QString &path) const { return mounts::isSlow(path); }

QString Fs::kind(const QString &path) const
{
    const mounts::Probe p = mounts::probe(path, 600);
    return !p.answered ? QStringLiteral("waiting")
         : p.dir       ? QStringLiteral("folder")
         : p.exists    ? QStringLiteral("file")
                       : QString();
}

bool Fs::isWritableDir(const QString &path) const
{
    const mounts::Probe p = mounts::probe(path, 1500);
    return p.dir && p.writable;
}

QString Fs::parentOf(const QString &path) const
{
    if (path.isEmpty() || path == QLatin1String("/"))
        return QStringLiteral("/");
    if (archivefs::isAddress(path)) {
        const QString up = archivefs::parentOf(path);
        return up.isEmpty() ? home() : up;
    }
    const QString p = QDir::cleanPath(path);
    const qsizetype cut = p.lastIndexOf(QLatin1Char('/'));
    return cut <= 0 ? QStringLiteral("/") : p.left(cut);
}

QString Fs::typeName(const QString &mime) const
{
    if (mime == QLatin1String("inode/directory"))
        return QStringLiteral("Folder");
    const QMimeType t = QMimeDatabase().mimeTypeForName(mime);
    QString c = t.isValid() ? t.comment() : QString();
    if (c.isEmpty())
        return mime;
    c[0] = c.at(0).toUpper();
    return c;
}

bool Fs::sameDrive(const QString &a, const QString &b) const
{
    if (mounts::isSlow(a) || mounts::isSlow(b))
        return false;
    const QStorageInfo sa(a), sb(b);
    return sa.isValid() && sb.isValid() && sa.rootPath() == sb.rootPath();
}

double Fs::freeBytes(const QString &path) const
{
    if (!path.startsWith(QLatin1Char('/')) || mounts::isSlow(path))
        return -1;
    const QStorageInfo s(path);
    return s.isValid() && s.bytesTotal() > 0 ? double(s.bytesAvailable()) : -1;
}

QVariantMap Fs::capacity(const QString &path) const
{
    if (!path.startsWith(QLatin1Char('/')) || mounts::isSlow(path))
        return {};
    const QStorageInfo s(path);
    if (!s.isValid() || s.bytesTotal() <= 0)
        return {};
    return {{QStringLiteral("total"), double(s.bytesTotal())}, {QStringLiteral("free"), double(s.bytesAvailable())}};
}

namespace {

QString hiddenFile()
{
    const QString env = qEnvironmentVariable("UQPORTAL_HIDDEN_PLACES");
    if (!env.isEmpty())
        return env;
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/uqportal/hidden-places");
}

} // namespace

void Fs::noteFolder(const QString &path)
{
    if (path.startsWith(QLatin1Char('/')))
        recentfolders::note(path);
}

QString Fs::forgetRecentFolders()
{
    if (!recentfolders::clear())
        return QStringLiteral("Couldn't forget the recent locations: %1 can't be removed.").arg(recentfolders::statePath());
    emit recentFoldersForgotten();
    return QString();
}

QStringList Fs::hiddenPlaces() const
{
    QStringList out;
    for (const QString &l : readSmall(hiddenFile()).split(QLatin1Char('\n')))
        if (!l.trimmed().isEmpty())
            out << l.trimmed();
    return out;
}

QString Fs::setPlaceHidden(const QString &key, bool hidden)
{
    QStringList all = hiddenPlaces();
    if (all.contains(key) == hidden)
        return QString();
    if (hidden)
        all << key;
    else
        all.removeAll(key);
    const QString file = hiddenFile();
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || f.write((all.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0)
        return QStringLiteral("Couldn't save the hidden places in %1.").arg(file);
    emit hiddenPlacesChanged();
    return QString();
}

QString Fs::textPreview(const QString &path, int bytes, int lines) const
{
    // Only a plain file: opening a named pipe waits for a writer forever, and a device may never
    // end, either of which would hold the window (and, in the picker, every app's dialog).
    if (mounts::isSlow(path) || !QFileInfo(path).isFile())
        return QString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return QString();
    const QByteArray head = f.read(bytes);
    if (head.contains('\0'))
        return QString();
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8.decode(head);
    if (utf8.hasError() && head.size() < bytes)
        return QString();
    return text.split(QLatin1Char('\n')).mid(0, lines).join(QLatin1Char('\n'));
}

QVariantMap Fs::hoverFacts(const QString &path, bool isDir) const
{
    if (!path.startsWith(QLatin1Char('/')) || mounts::isSlow(path))
        return {};
    if (isDir) {
        // Counted up to a limit, so a folder of 50,000 files costs no more than a big one.
        QDirIterator it(path, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        int n = 0;
        while (n <= 1000 && it.hasNext()) {
            it.next();
            ++n;
        }
        const bool readable = QFileInfo(path).isReadable();
        return {{QStringLiteral("items"), readable ? n : -1}, {QStringLiteral("more"), n > 1000}};
    }
    // Only a plain file (a FIFO would hold the window); the reader looks at the header alone.
    if (!QFileInfo(path).isFile())
        return {};
    QImageReader r(path);
    const QSize size = r.canRead() ? r.size() : QSize();
    if (!size.isValid())
        return {};
    return {{QStringLiteral("width"), size.width()}, {QStringLiteral("height"), size.height()}};
}

QString nameProblem(const QString &name)
{
    if (name.trimmed().isEmpty())
        return QStringLiteral("Type a name first.");
    if (name.contains(QLatin1Char('/')))
        return QStringLiteral("A name can't contain “/”.");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return QStringLiteral("“%1” can't be used as a name.").arg(name);
    // Line breaks, tabs and other control characters, and the marks that turn text around
    // (U+202A-202E, U+2066-2069): a name with them reads as something it isn't, in this list and
    // in the administrator question, and breaks "Copy path" (one path per line).
    for (const QChar c : name) {
        const char16_t u = c.unicode();
        if (c.category() == QChar::Other_Control || (u >= 0x202A && u <= 0x202E) || (u >= 0x2066 && u <= 0x2069))
            return QStringLiteral("A name can't contain line breaks, tabs or other hidden characters.");
    }
    return QString();
}

QString Fs::makeFolder(const QString &parent, const QString &name) const
{
    const QString problem = uqportal::nameProblem(name);
    if (!problem.isEmpty())
        return problem;
    const QString target = QDir(parent).absoluteFilePath(name);
    if (QFileInfo::exists(target))
        return QStringLiteral("“%1” already exists here.").arg(name);
    if (!QDir(parent).mkdir(name))
        return QStringLiteral("Couldn't make “%1” here: you may not be allowed to change this folder.").arg(name);
    return QString();
}

} // namespace uqportal
