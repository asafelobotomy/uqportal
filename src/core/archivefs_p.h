#pragma once
// What archivefs.cpp (listing) and archiveunpack.cpp (unpacking) share. Not for other files.

#include <QString>

#include <archive.h>
#include <archive_entry.h>

namespace uqportal::archivefs::detail {

/// `path` as "a/b/c": no "./", no leading or trailing slash. Empty for a path with ".." in it.
QString cleaned(const QString &path, bool *bad = nullptr);
QString nameOf(archive_entry *e);
bool saysLocked(const QString &error);
/// libarchive's error, or what to do when it is a password uQportal can't use.
QString explained(const QString &error);
QString quoted(const QString &name);

/// An archive open for reading, every kind libarchive knows, with its password if one was given.
struct Reader {
    ::archive *a = archive_read_new();
    bool ok = false;
    explicit Reader(const QString &path);
    ~Reader() { archive_read_free(a); }
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;
    QString error() const { return QString::fromLocal8Bit(archive_error_string(a)); }
};

} // namespace uqportal::archivefs::detail
