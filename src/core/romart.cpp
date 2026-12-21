#include "romart.h"
#include "mounts.h"
#include "romfile.h"
#include "thumbnails.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QSvgRenderer>

#include <algorithm>

namespace uqportal::romart {

namespace {

const QLatin1String kIcon("uq-rom-");

// Folder names, lower case and letters and digits only, a maker's name in front left out.
const QHash<QString, QString> &folderNames()
{
    static const QHash<QString, QString> all = [] {
        const struct {
            const char *system, *names;
        } table[] = {
            {"nes", "nes famicom fc entertainmentsystem familycomputer nintendoentertainmentsystem"},
            {"fds", "fds famicomdisksystem familycomputerdisksystem"},
            {"snes", "snes sfc superfamicom supernintendo supernes superentertainmentsystem supernintendoentertainmentsystem satellaview"},
            {"n64", "n64 64dd n64dd nintendo64"},
            {"gb", "gb gameboy sgb supergameboy"},
            {"gbc", "gbc gameboycolor gameboycolour"},
            {"gba", "gba gameboyadvance"},
            {"vb", "vb virtualboy"},
            {"pokemini", "pokemini pokemonmini"},
            {"nds", "nds ds dsi nintendods nintendodsi"},
            {"3ds", "3ds n3ds nintendo3ds new3ds"},
            {"gc", "gc ngc gamecube nintendogamecube"},
            {"wii", "wii wiiware nintendowii"},
            {"wiiu", "wiiu nintendowiiu"},
            {"switch", "switch nsw nintendoswitch"},
            {"sg1000", "sg1000 sc3000"},
            {"sms", "sms mastersystem mastersystemmarkiii markiii"},
            {"genesis", "genesis megadrive megadrivegenesis genesismegadrive smd"},
            {"32x", "32x sega32x"},
            {"gg", "gg gamegear"},
            {"pico", "pico segapico"},
            {"segacd", "segacd megacd megacdsegacd segacdmegacd scd"},
            {"saturn", "saturn segasaturn ss"},
            {"dreamcast", "dreamcast dc segadreamcast"},
            {"psx", "psx ps1 ps playstation playstation1 psone"},
            {"ps2", "ps2 playstation2"},
            {"ps3", "ps3 playstation3"},
            {"psp", "psp playstationportable pspminis"},
            {"vita", "vita psvita playstationvita"},
            {"xbox", "xbox microsoftxbox"},
            {"xbox360", "xbox360 x360 360"},
            {"atari2600", "atari2600 2600 a2600 vcs"},
            {"atari5200", "atari5200 5200 a5200"},
            {"atari7800", "atari7800 7800 a7800 7800prosystem"},
            {"lynx", "lynx atarilynx"},
            {"jaguar", "jaguar atarijaguar"},
            {"jaguarcd", "jaguarcd atarijaguarcd"},
            {"atari8", "atari800 atari8bit 8bitfamily atarixe xegs"},
            {"pce", "pce pcengine tg16 turbografx16 pcengineturbografx16 turbografx16pcengine sgx supergrafx pcenginesupergrafx"},
            {"pcecd", "pcecd pcenginecd tgcd turbografxcd pcenginecdturbografxcd turbografxcdpcenginecd"},
            {"pcfx", "pcfx"},
            {"pc98", "pc98 pc88 pc9800"},
            {"neogeo", "neogeo neogeoaes neogeomvs aes mvs"},
            {"neogeocd", "neogeocd ngcd"},
            {"ngp", "ngp neogeopocket"},
            {"ngpc", "ngpc neogeopocketcolor"},
            {"ws", "ws wswan wonderswan"},
            {"wsc", "wsc wswanc wonderswancolor"},
            {"msx", "msx msx1 msx2 msx2+"},
            {"coleco", "coleco colecovision"},
            {"intv", "intv intellivision"},
            {"vectrex", "vectrex gcevectrex"},
            {"channelf", "channelf fairchildchannelf"},
            {"sv", "supervision watarasupervision"},
            {"c64", "c64 64c commodore64"},
            {"amiga", "amiga commodoreamiga"},
            {"cd32", "cd32 amigacd32"},
            {"zxs", "zxs zxspectrum spectrum"},
            {"3do", "3do 3dointeractivemultiplayer panasonic3do 3docompany3do the3docompany3do"},
            {"cdi", "cdi"},
            {"arcade", "arcade mame fbneo fba finalburnneo naomi atomiswave cps1 cps2 cps3"},
        };
        QHash<QString, QString> h;
        for (const auto &row : table)
            for (const QString &n : QString::fromLatin1(row.names).split(QLatin1Char(' ')))
                h.insert(n, QString::fromLatin1(row.system));
        return h;
    }();
    return all;
}

// Extensions more than one system uses: the folder decides.
bool isShared(const QString &ext)
{
    static const QSet<QString> all = {
        QStringLiteral("zip"), QStringLiteral("7z"),  QStringLiteral("iso"), QStringLiteral("cso"), QStringLiteral("chd"), QStringLiteral("cue"),
        QStringLiteral("bin"), QStringLiteral("img"), QStringLiteral("ccd"), QStringLiteral("mds"), QStringLiteral("m3u"), QStringLiteral("rvz"),
        QStringLiteral("ciso"), QStringLiteral("gcz"), QStringLiteral("wia"), QStringLiteral("pbp"), QStringLiteral("rom"),
        QStringLiteral("cdi"), QStringLiteral("dsk"), QStringLiteral("tap"), QStringLiteral("pkg")};
    return all.contains(ext);
}

QString extOf(const QString &path) { return QFileInfo(path).suffix().toLower(); }

// What a picture and its game are matched by: lower case, and the characters libretro and
// romforge write as "_" in a picture's name.
QString key(QString stem)
{
    stem = stem.toLower().trimmed();
    for (QChar &c : stem)
        if (QStringLiteral("&*/:`<>?\\|\"").contains(c))
            c = QLatin1Char('_');
    return stem;
}

// "Zelda (USA) [!]" → "zelda".
QString titleOf(const QString &k)
{
    static const QRegularExpression tags(QStringLiteral("\\s*[\\(\\[][^\\)\\]]*[\\)\\]]"));
    const QString t = QString(k).remove(tags).trimmed();
    return t.isEmpty() ? k : t;
}

bool isPicture(const QString &ext)
{
    return ext == QLatin1String("png") || ext == QLatin1String("jpg") || ext == QLatin1String("jpeg") || ext == QLatin1String("webp");
}

// What pictures of a game's front are called, after its name or alone; best first.
const QStringList kFront = {QStringLiteral("boxart"), QStringLiteral("cover"),  QStringLiteral("box"),   QStringLiteral("front"),
                            QStringLiteral("box-front"), QStringLiteral("boxfront"), QStringLiteral("folder"), QStringLiteral("image"),
                            QStringLiteral("thumb"), QStringLiteral("poster")};
// Folders of pictures, best first.
const QStringList kFolders = {QStringLiteral("boxart"), QStringLiteral("boxarts"), QStringLiteral("named_boxarts"), QStringLiteral("covers"),
                              QStringLiteral("cover"),  QStringLiteral("box"),     QStringLiteral("art"),           QStringLiteral("artwork"),
                              QStringLiteral("images"), QStringLiteral("media"),   QStringLiteral("downloaded_images")};

QString svgOf(const QString &system)
{
    return system.isEmpty() ? QString()
                            : QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                     QStringLiteral("icons/hicolor/scalable/mimetypes/") + kIcon + system + QStringLiteral(".svg"));
}

} // namespace

QString systemOfName(const QString &folderName)
{
    QString n;
    for (const QChar c : folderName.toLower())
        if (c.isLetterOrNumber() || c == QLatin1Char('+'))
            n += c == QChar(0xe9) ? QLatin1Char('e') : c; // Pokémon
    const auto &names = folderNames();
    if (const QString s = names.value(n); !s.isEmpty())
        return s;
    for (const char *maker : {"nintendo", "sega", "sony", "atari", "nec", "snk", "bandai", "microsoft", "commodore", "sinclair", "coleco",
                              "mattel", "gce", "fairchild", "watara", "philips", "panasonic"})
        if (const QLatin1String m(maker); n.startsWith(m))
            return names.value(n.mid(m.size()));
    return {};
}

QString systemOf(const QString &path, const QString &icon)
{
    const QString own = icon.startsWith(kIcon) ? icon.mid(kIcon.size()) : QString();
    if (isShared(extOf(path))) {
        const QString dir = QFileInfo(path).absolutePath();
        for (const QString &d : {dir, QFileInfo(dir).absolutePath()})
            if (const QString s = systemOfName(QFileInfo(d).fileName()); !s.isEmpty())
                return s;
    }
    return own;
}

bool isGame(const QString &path, const QString &icon)
{
    return icon.startsWith(kIcon) || extOf(path) == QLatin1String("iso") || !systemOf(path, icon).isEmpty();
}

void Covers::Pictures::add(const QString &fileName, const QString &path, const QDateTime &modified)
{
    const qsizetype dot = fileName.lastIndexOf(QLatin1Char('.'));
    const QString ext = fileName.mid(dot + 1).toLower();
    if (dot <= 0 || !isPicture(ext))
        return;
    const QString k = key(fileName.left(dot));
    const QString value = path + QLatin1Char('|') + QString::number(modified.toSecsSinceEpoch());
    // Two pictures of one name: the .png, whichever came first.
    if (ext == QLatin1String("png") || !exact.contains(k))
        exact.insert(k, value);
    // Without its "(…)" part the smallest path wins, so the choice doesn't depend on the disk's order.
    const QString t = titleOf(k);
    if (const auto it = title.constFind(t); it == title.constEnd() || value < *it)
        title.insert(t, value);
}

QString Covers::Pictures::find(const QString &gameStem) const
{
    const QString k = key(gameStem);
    if (const QString v = exact.value(k); !v.isEmpty())
        return v;
    for (const QString &f : kFront)
        for (const QString &joined : {k + QLatin1Char('-') + f, k + QLatin1Char('_') + f, k + QLatin1Char(' ') + f, k + QLatin1Char('.') + f,
                                      k + QStringLiteral(" (") + f + QLatin1Char(')')})
            if (const QString v = exact.value(joined); !v.isEmpty())
                return v;
    return title.value(titleOf(k));
}

void Covers::add(const QString &name, const QString &path, bool dir, bool game, const QDateTime &modified)
{
    if (dir)
        m_dirs.insert(name.toLower(), path);
    else if (game)
        m_games << path;
    else
        m_here.add(name, path, modified);
}

Covers::Pictures Covers::read(const QString &dir, QStringList *looked)
{
    if (looked && looked->size() < 512 && QFileInfo(dir).isDir())
        *looked << dir;
    Pictures p;
    QDirIterator it(dir, {QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.webp")}, QDir::Files);
    for (int n = 0; it.hasNext() && n < 50000; ++n) {
        it.next();
        p.add(it.fileName(), it.filePath(), it.fileInfo().lastModified());
    }
    return p;
}

// The front in a folder that belongs to one game: romforge's for a disc, or one a person made.
QString Covers::ownFolder(const QString &dir, QStringList *looked)
{
    for (const QString &d : {dir, dir + QStringLiteral("/romforge")}) {
        const Pictures p = read(d, looked);
        for (const QString &f : kFront)
            if (const QString v = p.exact.value(f); !v.isEmpty())
                return v;
    }
    return {};
}

QHash<QString, QString> Covers::covers(QStringList *looked) const
{
    QHash<QString, QString> out;
    if (m_games.isEmpty())
        return out;
    QList<Pictures> places{m_here};
    for (const QString &f : kFolders)
        if (const auto d = m_dirs.constFind(f); d != m_dirs.constEnd())
            places << read(*d, looked);
    // romforge's own folder: Games/<System>/ here, Media/<System>/boxart/ for the pictures.
    const QFileInfo here(m_folder);
    const QString home = here.dir().absolutePath() + QStringLiteral("/..");
    if (here.dir().dirName() == QLatin1String("Games") && QFileInfo::exists(home + QStringLiteral("/.romforge")))
        places << read(QDir::cleanPath(home + QStringLiteral("/Media/") + here.fileName() + QStringLiteral("/boxart")), looked);
    // One game here (its discs and tracks count as one): a "cover" or "folder" picture is its.
    QSet<QString> titles;
    for (const QString &g : m_games)
        titles.insert(titleOf(key(QFileInfo(g).completeBaseName())));
    QString only;
    if (titles.size() == 1)
        for (const QString &f : kFront)
            if (only = m_here.exact.value(f); !only.isEmpty())
                break;
    const QString romforge = m_dirs.value(QStringLiteral("romforge"));
    if (looked && !romforge.isEmpty())
        *looked << romforge;
    for (const QString &g : m_games) {
        const QString stem = QFileInfo(g).completeBaseName();
        QString found;
        for (const Pictures &p : std::as_const(places))
            if (found = p.find(stem); !found.isEmpty())
                break;
        if (found.isEmpty())
            if (const QString own = m_dirs.value(stem.toLower()); !own.isEmpty())
                found = ownFolder(own, looked);
        if (found.isEmpty() && !romforge.isEmpty())
            found = ownFolder(romforge + QLatin1Char('/') + stem, looked);
        if (found.isEmpty())
            found = only;
        if (!found.isEmpty())
            out.insert(g, found);
    }
    return out;
}

QImage compose(const QString &svgFile, const QImage &cover, int px, bool fit)
{
    QSvgRenderer svg(svgFile);
    if (!svg.isValid() || px <= 0)
        return {};
    QImage out(px, px, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    svg.render(&p, QRectF(0, 0, px, px));
    const QString art = QStringLiteral("art"), over = QStringLiteral("over");
    if (cover.isNull() || !svg.elementExists(art))
        return out;
    const qreal scale = px / svg.viewBoxF().width();
    const auto onImage = [&](const QString &id) {
        const QRectF b = svg.boundsOnElement(id);
        return QRectF(b.topLeft() * scale, b.size() * scale);
    };
    // The cover, cut to the sticker's own shape: the painted layer is the mask.
    const QRectF spot = onImage(art);
    QImage layer(px, px, QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    {
        QPainter l(&layer);
        l.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        svg.render(&l, art, spot);
        l.setCompositionMode(fit ? QPainter::CompositionMode_SourceAtop : QPainter::CompositionMode_SourceIn);
        const QSizeF size = QSizeF(cover.size()).scaled(fit ? spot.size() * 0.86 : spot.size(), fit ? Qt::KeepAspectRatio : Qt::KeepAspectRatioByExpanding);
        QRectF to(QPointF(), size);
        to.moveCenter(spot.center());
        // A tall cover on a wide sticker keeps its top, where the title is.
        if (!fit && size.height() > spot.height())
            to.moveTop(spot.top() - (size.height() - spot.height()) * 0.06);
        // Scaled in one good step first: a painter shrinking a big picture leaves it jagged.
        const QSize whole = size.toSize().expandedTo(QSize(1, 1));
        const bool pixels = fit && cover.width() * 2 <= whole.width();
        l.drawImage(to, cover.scaled(whole, Qt::IgnoreAspectRatio, pixels ? Qt::FastTransformation : Qt::SmoothTransformation));
    }
    p.drawImage(0, 0, layer);
    if (svg.elementExists(over))
        svg.render(&p, over, onImage(over));
    return out;
}

QImage get(const QString &path, const QString &icon, const QString &cover, int px)
{
    const bool slow = mounts::isSlow(path);
    const QString ext = extOf(path);
    QString system = systemOf(path, icon);
    if (!slow && (system.isEmpty() || ext == QLatin1String("rvz") || ext == QLatin1String("wia")))
        if (const QString told = systemOfDisc(path); !told.isEmpty())
            system = told;
    QImage art;
    if (!cover.isEmpty()) {
        const QString file = cover.left(cover.lastIndexOf(QLatin1Char('|')));
        art = thumbs::get(file, QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension).name(), qMax(px, 256));
        if (system.isEmpty())
            system = QStringLiteral("cue"); // a disc of something: a plain one
    }
    bool small = false;
    if (art.isNull() && !slow && !system.isEmpty()) {
        art = romfile::picture(path);
        small = !art.isNull() && art.width() <= 48;
    }
    const QString svg = svgOf(system);
    if (svg.isEmpty())
        return small || art.isNull() ? QImage() : art.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return compose(svg, art, px, small);
}

} // namespace uqportal::romart
