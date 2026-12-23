// What the Properties window says about files and folders: the facts that are quick to read
// (info), and the size of everything below folders, counted on another thread so a big folder
// never holds the window up (measure). Qt Core and Concurrent only.
#pragma once

#include <QFuture>
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <atomic>
#include <memory>

namespace uqportal {

namespace props {

struct Total {
    qint64 bytes = 0;
    int files = 0;
    int folders = 0;   // below the ones measured, not counting them
    bool whole = true; // false when stopped early or something couldn't be read
};

/// Adds up `paths` and everything below them (links are counted, not followed; network mounts
/// below are not entered). Stops soon after `stop` is set.
Total measure(const QStringList &paths, const std::atomic_bool &stop);

/// "You can open and change it", "You can only look at it" or "You can't open it", for a file
/// or (with other words) a folder.
QString accessText(bool dir, bool readable, bool writable);

/// `perms` (QFile::Permissions bits) with `who`'s ("owner", "group" or "other") `what` ("read"
/// or "write") turned on or off. A folder's look-inside bit goes with its read bit, as in Dolphin.
int withAccess(int perms, bool dir, const QString &who, const QString &what, bool on);

/// The MD5, SHA-1, SHA-256 and SHA-512 of a file, in lowercase hex, read once. Stops soon after
/// `stop` is set (then `whole` is false). {md5, sha1, sha256, sha512, error}.
struct Sums {
    QString md5, sha1, sha256, sha512, error;
    bool whole = true;
};
Sums checksums(const QString &path, const std::atomic_bool &stop);

} // namespace props

class Props : public QObject {
    Q_OBJECT
    /// The size of what measure() was last asked about: {bytes, files, folders, whole, done}.
    Q_PROPERTY(QVariantMap total READ total NOTIFY totalChanged)
    /// The checksums sum() was last asked for: {path, md5, sha1, sha256, sha512, error, done}.
    Q_PROPERTY(QVariantMap sums READ sums NOTIFY sumsChanged)
    /// What look() last found: {path, lines: [{label, value}], pages, seconds} (media.h).
    Q_PROPERTY(QVariantMap media READ media NOTIFY mediaChanged)

public:
    explicit Props(QObject *parent = nullptr);
    ~Props() override;
    QVariantMap total() const { return m_total; }
    QVariantMap sums() const { return m_sums; }
    QVariantMap media() const { return m_media; }
    /// Starts reading what a picture, film, song or PDF says about itself; `media` follows.
    Q_INVOKABLE void look(const QString &path, const QString &mime);

    /// {name, path, folder, isDir, isLink, linkTarget, mime, type, icon, size, modified, created,
    /// owner, group, perms, permsText, canChange, access, executable, canRun}; times in ms, 0 when
    /// unknown. {} when nothing is there. `canChange`: yours and not a link, so its access may be
    /// changed; `canRun`: such a file, so "Can run as a program" may be changed.
    Q_INVOKABLE QVariantMap info(const QString &path) const;
    /// Lets `path` run as a program (for whoever may read it), or not. "" when done, else why not.
    Q_INVOKABLE QString setExecutable(const QString &path, bool on) const;
    /// Lets `who` ("owner", "group", "other") `what` ("read", "write") `path`, or not. "" when
    /// done, else why not.
    Q_INVOKABLE QString setAccess(const QString &path, const QString &who, const QString &what, bool on) const;
    /// Gives a folder a colour or a symbol: an icon name such as "folder-red", "" for the usual
    /// one (folderlook.h). "" when done, else why not.
    Q_INVOKABLE QString setFolderIcon(const QString &path, const QString &icon) const;
    /// Starts working out the checksums of the file `path`; `sums` follows when they are known.
    Q_INVOKABLE void sum(const QString &path);
    /// Starts counting `paths`; `total` follows when it is done. A new call drops the old count.
    Q_INVOKABLE void measure(const QStringList &paths);
    /// Stops a count nobody is waiting for any more (the window closed).
    Q_INVOKABLE void stop();

signals:
    void totalChanged();
    void sumsChanged();
    void mediaChanged();

private:
    QVariantMap m_total;
    QVariantMap m_sums;
    QVariantMap m_media;
    int m_lookRun = 0;
    std::shared_ptr<std::atomic_bool> m_sumStop;
    int m_sumRun = 0;
    std::shared_ptr<std::atomic_bool> m_stop;
    int m_run = 0;
};

} // namespace uqportal
