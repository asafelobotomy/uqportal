// What a picture, a video, a piece of music or a PDF says about itself, for Properties and
// Quick look: a picture's size and (from its EXIF) when and with what it was taken; a film's or
// a song's length, picture size, formats and tags (asked of ffprobe); a PDF's pages, title and
// author (asked of pdfinfo), and one of its pages as a picture (pdftoppm). The helper programs
// are optional, run sandboxed like thumbnailers, and a file they can't read just has no facts.
// Qt Core and Gui only; everything here may take a moment, so it runs off the window's thread.
#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace uqportal::media {

/// A JPEG's EXIF facts from its first bytes: {camera, taken} ("" each when not said). `taken`
/// is "2026-03-09 14:05".
QVariantMap exif(const QByteArray &head);

/// ffprobe's JSON (-show_format -show_streams) as {seconds, width, height, video, audio, title,
/// artist, album}; what it doesn't say is left out.
QVariantMap parseProbe(const QByteArray &json);

/// pdfinfo's lines as {pages, title, author}.
QVariantMap parsePdfInfo(const QString &text);

/// "3:07" or "1:02:45" for a length in seconds.
QString lengthText(double seconds);

/// The lines Properties shows for `path` of type `mime`: [{label, value}], in order; none for
/// other kinds of file. `pages` (a PDF's) and `seconds` ride along as numbers under "raw".
QVariantList facts(const QString &path, const QString &mime);

/// Page `page` (from 1) of a PDF, at most `px` wide or high; a null image when it can't be made.
QImage pdfPage(const QString &path, int page, int px);

} // namespace uqportal::media
