#include "places.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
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
    QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!QDir::isAbsolutePath(cfg))
        cfg = h + QStringLiteral("/.config");
    for (const QVariant &b : parseBookmarks(readSmall(cfg + QStringLiteral("/gtk-3.0/bookmarks")))) {
        const QVariantMap m = b.toMap();
        if (QFileInfo(m.value(QStringLiteral("path")).toString()).isDir())
            out << place(m.value(QStringLiteral("name")).toString(), m.value(QStringLiteral("path")).toString(),
                         QStringLiteral("folder"), QStringLiteral("bookmarks"));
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
    QString p = typed;
    if (p == QLatin1String("~"))
        p = home();
    else if (p.startsWith(QLatin1String("~/")))
        p = home() + p.mid(1);
    else if (!QDir::isAbsolutePath(p))
        p = base + QLatin1Char('/') + p;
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

bool Fs::isDir(const QString &path) const { return !path.isEmpty() && QFileInfo(path).isDir(); }
bool Fs::exists(const QString &path) const { return !path.isEmpty() && QFileInfo::exists(path); }

bool Fs::isWritableDir(const QString &path) const
{
    const QFileInfo fi(path);
    return fi.isDir() && fi.isWritable();
}

QString Fs::parentOf(const QString &path) const
{
    if (path.isEmpty() || path == QLatin1String("/"))
        return QStringLiteral("/");
    const QString p = QDir::cleanPath(path);
    const qsizetype cut = p.lastIndexOf(QLatin1Char('/'));
    return cut <= 0 ? QStringLiteral("/") : p.left(cut);
}

QString Fs::textPreview(const QString &path) const
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    const QByteArray head = f.read(4096);
    if (head.contains('\0'))
        return QString();
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8.decode(head);
    if (utf8.hasError() && head.size() < 4096)
        return QString();
    return text.split(QLatin1Char('\n')).mid(0, 40).join(QLatin1Char('\n'));
}

QString nameProblem(const QString &name)
{
    if (name.trimmed().isEmpty())
        return QStringLiteral("Type a name first.");
    if (name.contains(QLatin1Char('/')))
        return QStringLiteral("A name can't contain “/”.");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return QStringLiteral("“%1” can't be used as a name.").arg(name);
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
