#include "folderlook.h"

#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>

namespace uqportal::folderlook {

namespace {

QString fileOf(const QString &folder) { return folder + QStringLiteral("/.directory"); }

QString readSmall(const QString &file)
{
    QFile f(file);
    if (f.size() > 16 * 1024 || !f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

} // namespace

bool isIconName(const QString &name)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._+-]{0,63}$"));
    return plain.match(name).hasMatch();
}

QString iconIn(const QString &text)
{
    bool entry = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('[')))
            entry = line == QLatin1String("[Desktop Entry]");
        else if (entry && line.startsWith(QLatin1String("Icon="))) {
            const QString icon = line.mid(5).trimmed();
            return isIconName(icon) ? icon : QString();
        }
    }
    return {};
}

QString withIcon(const QString &text, const QString &icon)
{
    QStringList out;
    bool entry = false, had = false, done = false;
    const auto put = [&] {
        if (!done && !icon.isEmpty())
            out << QStringLiteral("Icon=") + icon;
        done = true;
    };
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            if (entry)
                put(); // the group ends without one: it goes at its end
            entry = line == QLatin1String("[Desktop Entry]");
            had = had || entry;
        } else if (entry && line.startsWith(QLatin1String("Icon="))) {
            put();
            continue;
        }
        out << raw;
    }
    while (!out.isEmpty() && out.last().trimmed().isEmpty())
        out.removeLast();
    if (!done && !icon.isEmpty()) {
        if (!had)
            out << QStringLiteral("[Desktop Entry]");
        out << QStringLiteral("Icon=") + icon;
    }
    // Nothing but the bare group left: no file is needed.
    if (out.size() == 1 && out.first().trimmed() == QLatin1String("[Desktop Entry]"))
        return {};
    return out.isEmpty() ? QString() : out.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString iconOf(const QString &folder) { return iconIn(readSmall(fileOf(folder))); }

QString setIcon(const QString &folder, const QString &icon)
{
    if (!icon.isEmpty() && !isIconName(icon))
        return QStringLiteral("“%1” isn't an icon's name.").arg(icon);
    const QString file = fileOf(folder);
    const QString now = withIcon(readSmall(file), icon);
    if (now.isEmpty())
        return !QFile::exists(file) || QFile::remove(file) ? QString() : QStringLiteral("Couldn't change this folder's look: %1 can't be removed.").arg(file);
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly) || out.write(now.toUtf8()) < 0 || !out.commit())
        return QStringLiteral("Couldn't change this folder's look: you can't write in it.");
    return {};
}

bool isProgram(const QString &mime, int perms)
{
    if (!(perms & 0x1000)) // QFile::ExeOwner
        return false;
    for (const char *part : {"script", "executable", "appimage", "python", "perl", "ruby", "x-sharedlib"})
        if (mime.contains(QLatin1String(part)))
            return true;
    return false;
}

} // namespace uqportal::folderlook
