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

} // namespace props

class Props : public QObject {
    Q_OBJECT
    /// The size of what measure() was last asked about: {bytes, files, folders, whole, done}.
    Q_PROPERTY(QVariantMap total READ total NOTIFY totalChanged)

public:
    explicit Props(QObject *parent = nullptr);
    ~Props() override;
    QVariantMap total() const { return m_total; }

    /// {name, path, folder, isDir, isLink, linkTarget, mime, type, icon, size, modified, created,
    /// owner, access, executable, canRun}; times in ms, 0 when unknown. {} when nothing is there.
    /// `canRun`: a file of yours (not a link), so "Can run as a program" may be changed.
    Q_INVOKABLE QVariantMap info(const QString &path) const;
    /// Lets `path` run as a program (for whoever may read it), or not. "" when done, else why not.
    Q_INVOKABLE QString setExecutable(const QString &path, bool on) const;
    /// Starts counting `paths`; `total` follows when it is done. A new call drops the old count.
    Q_INVOKABLE void measure(const QStringList &paths);
    /// Stops a count nobody is waiting for any more (the window closed).
    Q_INVOKABLE void stop();

signals:
    void totalChanged();

private:
    QVariantMap m_total;
    std::shared_ptr<std::atomic_bool> m_stop;
    int m_run = 0;
};

} // namespace uqportal
