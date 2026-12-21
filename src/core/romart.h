// Pictures of games: a ROM shown as the cartridge, card or disc it came on, with the game's cover
// on the sticker when there is one beside it. The drawings are uQ's `uq-rom-<system>` icons, whose
// layer with the id "art" is exactly where the cover goes and whose "over" layer (a disc's hub, the
// light on it) lies on top. `system` is always such a name's last part ("snes", "psx"), "" when
// nothing says. Nothing here goes online or writes anything. Runs on any thread. Qt Core, Gui, Svg.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QImage>
#include <QString>
#include <QStringList>

namespace uqportal::romart {

/// The system whose games a folder of this name holds ("SNES", "Super Nintendo Entertainment
/// System", "Nintendo - Game Boy", "megadrive"…).
QString systemOfName(const QString &folderName);

/// The system `path` is a game of, from its type's icon (`icon`, QMimeType::iconName) and, for
/// extensions many systems share (.zip, .iso, .chd, .bin…), from the folder it is in or the one
/// above that.
QString systemOf(const QString &path, const QString &icon);

/// Whether a file gets its picture here: its system is known, or it is a disc image whose content
/// may tell (`get` looks).
bool isGame(const QString &path, const QString &icon);

/// The system a disc image is for, from its first 64 KiB.
QString systemOfDisc(const QString &path);

/// Finds covers for the games in one folder: `add` every entry as the folder is read, then `covers`.
class Covers {
public:
    explicit Covers(const QString &folder) : m_folder(folder) {}
    void add(const QString &name, const QString &path, bool dir, bool game, const QDateTime &modified);
    /// Each game that has a cover: its path → the cover's path and modified time ("/a/b.png|1712")
    /// so that a changed cover is a new value. Looked for, in this order: a picture with the game's
    /// name beside it (also "Name-boxart", "Name (cover)"…, and without the "(USA)" part); the same
    /// in a folder for pictures (covers, boxart, images, media…); in the game's own folder; a
    /// "cover" or "folder" picture when only one game is here; romforge's Media folder.
    /// `looked` gets the other folders it looked in (at most 512), to watch for new covers.
    QHash<QString, QString> covers(QStringList *looked = nullptr) const;

private:
    struct Pictures {
        QHash<QString, QString> exact, title; // by name, and by name without its "(…)" parts
        void add(const QString &fileName, const QString &path, const QDateTime &modified);
        QString find(const QString &gameStem) const;
    };
    static Pictures read(const QString &dir, QStringList *looked);
    static QString ownFolder(const QString &dir, QStringList *looked);

    QString m_folder;
    Pictures m_here;
    QHash<QString, QString> m_dirs; // lower-case name → path
    QStringList m_games;
};

/// The picture of the game at `path` (`icon` as in systemOf), `px` pixels square, with `cover` (a
/// value of Covers::covers, or "") on it. Without a cover, one inside the game's own file is used:
/// romforge's in a .zip, the icon of a DS game or a PSP package. Without uQ's drawings a cover is
/// returned as it is. Null when there is nothing to show but the type's icon.
QImage get(const QString &path, const QString &icon, const QString &cover, int px);

/// `cover` put on the drawing at `svgFile`; filled to the edges, or whole (`fit`, for a small icon).
QImage compose(const QString &svgFile, const QImage &cover, int px, bool fit = false);

} // namespace uqportal::romart
