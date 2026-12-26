#include "transferkeep.h"

#include <QByteArray>
#include <QtEnvironmentVariables>
#include <QFile>
#include <QFileInfo>
#include <QList>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace uqportal::transfer {

bool isSpecial(const QString &path)
{
    struct stat st;
    if (::lstat(QFile::encodeName(path).constData(), &st) != 0)
        return false;
    return S_ISFIFO(st.st_mode) || S_ISSOCK(st.st_mode) || S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode);
}

bool copySpecial(const QString &from, const QString &to)
{
    struct stat st;
    if (::lstat(QFile::encodeName(from).constData(), &st) != 0)
        return false;
    const QByteArray dest = QFile::encodeName(to);
    // mknod makes pipes and sockets for anyone; devices only for the administrator.
    if (::mknod(dest.constData(), st.st_mode, st.st_rdev) != 0)
        return false;
    ::chmod(dest.constData(), st.st_mode & 07777); // mknod took the umask off
    return true;
}

void keepMeta(const QString &from, const QString &to)
{
    const QByteArray src = QFile::encodeName(from), dest = QFile::encodeName(to);
    // Attributes first: writing them is a change of its own on some drives.
    const ssize_t len = ::llistxattr(src.constData(), nullptr, 0);
    if (len > 0) {
        QByteArray names(len, '\0');
        const ssize_t got = ::llistxattr(src.constData(), names.data(), size_t(names.size()));
        const QList<QByteArray> list = got > 0 ? names.left(got).split('\0') : QList<QByteArray>();
        for (const QByteArray &name : list) {
            if (name.isEmpty())
                continue;
            const ssize_t size = ::lgetxattr(src.constData(), name.constData(), nullptr, 0);
            if (size < 0)
                continue;
            QByteArray value(size, '\0');
            const ssize_t read = ::lgetxattr(src.constData(), name.constData(), value.data(), size_t(value.size()));
            // A drive without attributes (FAT) or one we may not set (trusted.*) is not a
            // reason to fail the copy.
            if (read >= 0)
                ::lsetxattr(dest.constData(), name.constData(), value.constData(), size_t(read), 0);
        }
    }
    struct stat st;
    if (::lstat(src.constData(), &st) == 0) {
        const struct timespec times[2] = {st.st_atim, st.st_mtim};
        ::utimensat(AT_FDCWD, dest.constData(), times, AT_SYMLINK_NOFOLLOW);
    }
}

bool flushDrive(const QString &path)
{
    // For the tests only: a drive that fails at the last moment.
    if (qEnvironmentVariableIntValue("UQPORTAL_TEST_FLUSH_FAILS") > 0)
        return false;
    // The folder it is in: `path` itself may be a pipe or a link.
    const QByteArray dir = QFile::encodeName(QFileInfo(path).absolutePath());
    const int fd = ::open(dir.constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool ok = ::syncfs(fd) == 0;
    ::close(fd);
    return ok;
}

} // namespace uqportal::transfer
