// What a game's own file says and holds: which system a disc image is for, and a picture inside
// it. Reads a few KiB at fixed places; anything unexpected is an empty answer.
#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

namespace uqportal::romfile {

/// The system a disc image is for, from the image's first 64 KiB and its size.
QString systemOfDisc(const QByteArray &head, qint64 size);

/// A DS game's 32 by 32 icon, from its banner: 512 bytes of tiles and 32 of palette.
QImage dsIcon(const QByteArray &tiles, const QByteArray &palette);

/// The picture inside the game file at `path`: romforge's cover in a .zip, a DS game's icon, a PSP
/// package's. Null when there is none.
QImage picture(const QString &path);

} // namespace uqportal::romfile
