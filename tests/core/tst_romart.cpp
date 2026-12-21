// Games' pictures: which system a file is for (type, folder, disc header), where a cover is
// looked for, and the cover landing on the drawing's sticker layer and nowhere else.
#include "folderloader.h"
#include "romart.h"
#include "romfile.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

#include <archive.h>
#include <archive_entry.h>

using namespace uqportal;

namespace {

const char *const kDrawing =
    "<svg xmlns='http://www.w3.org/2000/svg' width='64' height='64' viewBox='0 0 64 64'>"
    "<g><rect x='4' y='4' width='56' height='56' fill='#808080'/></g>"
    "<g id='art' fill='#0000ff'><rect x='16' y='16' width='32' height='32'/></g>"
    "<g id='sticker'><rect x='16' y='40' width='32' height='8' fill='#ffffff'/></g>"
    "<g id='over'><circle cx='32' cy='32' r='4' fill='#00ff00'/></g></svg>";

QImage plain(QColor c, int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(c);
    return img;
}

} // namespace

class TstRomArt : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QString root() const { return tmp.path() + "/roms"; }

    QString file(const QString &rel, const QByteArray &data = "x")
    {
        const QString p = root() + '/' + rel;
        QDir().mkpath(QFileInfo(p).absolutePath());
        QFile f(p);
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
            qFatal("can't write %s", qPrintable(p));
        return p;
    }
    // The cover found for `game`, relative to the root, without its time.
    QString cover(const QString &game)
    {
        const QFileInfo g(root() + '/' + game);
        romart::Covers c(g.absolutePath());
        for (const QFileInfo &e : QDir(g.absolutePath()).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot))
            c.add(e.fileName(), e.absoluteFilePath(), e.isDir(), QStringList({"sfc", "chd", "zip"}).contains(e.suffix()), e.lastModified());
        const QString v = c.covers().value(g.absoluteFilePath());
        return v.isEmpty() ? v : QDir(root()).relativeFilePath(v.section('|', 0, -2));
    }

private slots:
    void looksInFolders()
    {
        for (const char *d : {"covers", "Solo", "romforge/Duo"})
            QVERIFY(QDir().mkpath(root() + "/r/" + d));
        romart::Covers c(root() + "/r");
        for (const QString &d : {QString("covers"), QString("Solo"), QString("romforge")})
            c.add(d, root() + "/r/" + d, true, false, {});
        for (const QString &g : {QString("Solo"), QString("Duo")})
            c.add(g + ".sfc", root() + "/r/" + g + ".sfc", false, true, {});
        QStringList looked;
        QVERIFY(c.covers(&looked).isEmpty());
        looked.sort();
        const QString r = root() + "/r/";
        QCOMPARE(looked, QStringList({r + "Solo", r + "covers", r + "romforge", r + "romforge/Duo"}));
    }
    void initTestCase()
    {
        qputenv("XDG_CACHE_HOME", (tmp.path() + "/cache").toUtf8());
        qputenv("XDG_DATA_HOME", (tmp.path() + "/data").toUtf8());
        const QString icons = tmp.path() + "/data/icons/hicolor/scalable/mimetypes";
        QVERIFY(QDir().mkpath(icons));
        QFile f(icons + "/uq-rom-snes.svg");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(kDrawing);
    }
    void cleanup() { QDir(root()).removeRecursively(); }

    void systems()
    {
        QCOMPARE(romart::systemOfName("SNES"), QString("snes"));
        QCOMPARE(romart::systemOfName("Nintendo - Super Nintendo Entertainment System"), QString("snes"));
        QCOMPARE(romart::systemOfName("Sega - Mega Drive - Genesis"), QString("genesis"));
        QCOMPARE(romart::systemOfName("PlayStation 2"), QString("ps2"));
        QCOMPARE(romart::systemOfName(QString::fromUtf8("Pokémon Mini")), QString("pokemini"));
        QCOMPARE(romart::systemOfName("Holiday"), QString());
        // The type says it; a shared extension asks the folder, or the one above.
        QCOMPARE(romart::systemOf("/r/any/a.sfc", "uq-rom-snes"), QString("snes"));
        QCOMPARE(romart::systemOf("/r/SNES/a.zip", "application-zip"), QString("snes"));
        QCOMPARE(romart::systemOf("/r/psx/Game/a.chd", "uq-rom-chd"), QString("psx"));
        QCOMPARE(romart::systemOf("/r/stuff/a.chd", "uq-rom-chd"), QString("chd"));
        QVERIFY(!romart::isGame("/r/Documents/a.zip", "application-zip"));
        QVERIFY(!romart::isGame("/r/SNES/notes.txt", "text-plain"));
        QVERIFY(romart::isGame("/r/Downloads/a.iso", "application-x-cd-image"));
    }

    void discs()
    {
        QByteArray d(64 * 1024, '\0');
        QCOMPARE(romfile::systemOfDisc(d, d.size()), QString());
        QCOMPARE(romfile::systemOfDisc({}, 0), QString());
        QByteArray gc = d;
        qToBigEndian<quint32>(0xc2339f3d, gc.data() + 0x1c);
        QCOMPARE(romfile::systemOfDisc(gc, 1), QString("gc"));
        QByteArray rvz = d;
        rvz.replace(0, 4, "RVZ\1");
        qToBigEndian<quint32>(2, rvz.data() + 0x48);
        QCOMPARE(romfile::systemOfDisc(rvz, 1), QString("wii"));
        QByteArray ps = d;
        ps.replace(0x8000, 6, "\1CD001");
        ps.replace(0x8008, 32, QByteArray("PLAYSTATION").leftJustified(32, ' '));
        QCOMPARE(romfile::systemOfDisc(ps, 600LL << 20), QString("psx"));
        QCOMPARE(romfile::systemOfDisc(ps, 4000LL << 20), QString("ps2"));
        ps.replace(0x8008, 32, QByteArray("PSP GAME").leftJustified(32, ' '));
        QCOMPARE(romfile::systemOfDisc(ps, 1), QString("psp"));
        ps.replace(0x8008, 32, QByteArray("LINUX").leftJustified(32, ' '));
        QCOMPARE(romfile::systemOfDisc(ps, 1), QString());
        QByteArray raw = d;
        raw.replace(0, 12, QByteArray("\0\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\0", 12));
        raw.replace(16, 15, "SEGA SEGASATURN");
        QCOMPARE(romfile::systemOfDisc(raw, 1), QString("saturn"));
    }

    void coverBeside()
    {
        file("Zelda (USA).sfc");
        file("Mario (Europe).sfc");
        file("Metroid.sfc");
        file("Zelda (USA).png");
        file("Mario.jpg");
        file("Metroid-boxart.jpeg");
        QCOMPARE(cover("Zelda (USA).sfc"), QString("Zelda (USA).png"));
        QCOMPARE(cover("Mario (Europe).sfc"), QString("Mario.jpg"));
        QCOMPARE(cover("Metroid.sfc"), QString("Metroid-boxart.jpeg"));
    }

    void coverInFolders()
    {
        file("Zelda & Link.sfc");
        file("Mario.sfc");
        file("Final.chd");
        file("Doom.chd");
        file("None.sfc");
        file("Named_Boxarts/Zelda _ Link.png");
        file("covers/mario.png");
        file("images/mario.png");
        file("Final/boxart.jpg");
        file("romforge/Doom/boxart.png");
        file("cover.png"); // several games here: nobody's
        QCOMPARE(cover("Zelda & Link.sfc"), QString("Named_Boxarts/Zelda _ Link.png"));
        QCOMPARE(cover("Mario.sfc"), QString("covers/mario.png"));
        QCOMPARE(cover("Final.chd"), QString("Final/boxart.jpg"));
        QCOMPARE(cover("Doom.chd"), QString("romforge/Doom/boxart.png"));
        QCOMPARE(cover("None.sfc"), QString());
    }

    void coverOfTheOnlyGame()
    {
        file("One/Game (Disc 1).chd");
        file("One/Game (Disc 2).chd");
        file("One/folder.jpg");
        QCOMPARE(cover("One/Game (Disc 1).chd"), QString("One/folder.jpg"));
        QCOMPARE(cover("One/Game (Disc 2).chd"), QString("One/folder.jpg"));
    }

    void coverInRomforge()
    {
        file("RomForge/.romforge");
        file("RomForge/Games/SNES/Zelda (USA).zip");
        file("RomForge/Media/SNES/boxart/Zelda (USA).png");
        QCOMPARE(cover("RomForge/Games/SNES/Zelda (USA).zip"), QString("RomForge/Media/SNES/boxart/Zelda (USA).png"));
    }

    // The whole way: the folder's load names the cover, and a changed picture is a new value.
    void loaded()
    {
        const QString game = file("SNES/Zelda.zip"), art = file("SNES/Zelda.png");
        file("SNES/other.txt");
        const auto artOf = [&] {
            QFuture<FolderBatch> f = loadFolder(root() + "/SNES", 0, 1);
            f.waitForFinished();
            QHash<QString, QString> all;
            for (const FolderBatch &b : f.results())
                all.insert(b.art);
            return all;
        };
        const auto before = artOf();
        QCOMPARE(before.size(), 1);
        QVERIFY(before.value(game).startsWith(art + '|'));
        QFile f(art);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTime().addDays(-3), QFileDevice::FileModificationTime));
        f.close();
        QVERIFY(artOf().value(game) != before.value(game));
    }

    void composed()
    {
        const QString svg = tmp.path() + "/data/icons/hicolor/scalable/mimetypes/uq-rom-snes.svg";
        const QImage bare = romart::compose(svg, {}, 128);
        QCOMPARE(bare.pixelColor(40, 40), QColor("#0000ff"));
        QCOMPARE(bare.pixelColor(40, 90), QColor("#ffffff"));
        const QImage with = romart::compose(svg, plain(Qt::red, 300, 420), 128);
        QCOMPARE(with.size(), QSize(128, 128));
        QCOMPARE(with.pixelColor(40, 40), QColor(Qt::red));
        QCOMPARE(with.pixelColor(40, 90), QColor(Qt::red)); // the printed name is under the cover
        QCOMPARE(with.pixelColor(64, 64), QColor("#00ff00")); // the hub is over it
        QCOMPARE(with.pixelColor(20, 20), QColor("#808080"));
        QCOMPARE(with.pixelColor(2, 2).alpha(), 0);
    }

    void pictures()
    {
        const QString game = file("a.sfc"), art = file("a.png");
        QVERIFY(plain(Qt::red, 200, 280).save(art));
        const QImage img = romart::get(game, "uq-rom-snes", art + "|1", 128);
        QCOMPARE(img.pixelColor(40, 40), QColor(Qt::red));
        // No cover, or one that can't be read: the plain cartridge.
        QCOMPARE(romart::get(game, "uq-rom-snes", {}, 128).pixelColor(40, 40), QColor("#0000ff"));
        QCOMPARE(romart::get(game, "uq-rom-snes", file("bad.png", "no") + "|1", 128).pixelColor(40, 40), QColor("#0000ff"));
        // Without uQ's drawing the cover shows as it is; without either there is nothing.
        QCOMPARE(romart::get(file("b.gba"), "uq-rom-gba-none", art + "|1", 128).size(), QSize(91, 128));
        QVERIFY(romart::get(file("linux.iso", QByteArray(70000, 'x')), "application-x-cd-image", {}, 128).isNull());
    }

    void insideZip()
    {
        const QString zip = file("SNES/z.zip");
        const QString png = file("tmp.png");
        QVERIFY(plain(Qt::red, 60, 80).save(png));
        QFile f(png);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray data = f.readAll();
        struct archive *a = archive_write_new();
        archive_write_set_format_zip(a);
        QCOMPARE(archive_write_open_filename(a, zip.toUtf8().constData()), ARCHIVE_OK);
        const std::pair<const char *, QByteArray> members[] = {{"z.sfc", "rom"}, {"romforge/boxart.png", data}};
        for (const auto &[name, bytes] : members) {
            struct archive_entry *e = archive_entry_new();
            archive_entry_set_pathname(e, name);
            archive_entry_set_size(e, bytes.size());
            archive_entry_set_filetype(e, AE_IFREG);
            archive_entry_set_perm(e, 0644);
            QCOMPARE(archive_write_header(a, e), ARCHIVE_OK);
            archive_write_data(a, bytes.constData(), size_t(bytes.size()));
            archive_entry_free(e);
        }
        archive_write_free(a);
        QCOMPARE(romfile::picture(zip).size(), QSize(60, 80));
        QCOMPARE(romart::get(zip, "application-zip", {}, 128).pixelColor(40, 40), QColor(Qt::red));
        QVERIFY(romfile::picture(file("SNES/broken.zip", "PK\3\4 and no more")).isNull());
    }

    void handheldIcons()
    {
        QByteArray tiles(0x200, '\0'), palette(0x20, '\0');
        tiles[0] = 0x21; // the first pixel colour 1, the next colour 2
        tiles[0x20] = 1; // the second tile's first pixel
        qToLittleEndian<quint16>(31, palette.data() + 2);       // red
        qToLittleEndian<quint16>(31 << 10, palette.data() + 4); // blue
        const QImage icon = romfile::dsIcon(tiles, palette);
        QCOMPARE(icon.pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(icon.pixelColor(1, 0), QColor(Qt::blue));
        QCOMPARE(icon.pixelColor(8, 0), QColor(Qt::red));
        QCOMPARE(icon.pixelColor(2, 0).alpha(), 0);
        QVERIFY(romfile::dsIcon(QByteArray(0x200, '\0'), palette).isNull());

        QByteArray rom(0x600, '\0');
        qToLittleEndian<quint32>(0x300, rom.data() + 0x68);
        rom.replace(0x320, 0x200, tiles);
        rom.replace(0x520, 0x20, palette);
        QCOMPARE(romfile::picture(file("g.nds", rom)).size(), QSize(32, 32));
        QVERIFY(romfile::picture(file("short.nds", rom.left(0x400))).isNull());
        QVERIFY(romfile::picture(file("not.pbp", "nope")).isNull());
    }
};

QTEST_GUILESS_MAIN(TstRomArt)
#include "tst_romart.moc"
