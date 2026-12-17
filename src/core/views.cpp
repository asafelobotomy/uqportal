#include "views.h"
#include "config.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>

namespace uqportal {

namespace {
constexpr int kMaxFolders = 2000;
}

QString Views::defaultFile()
{
    const QString state = qEnvironmentVariable("XDG_STATE_HOME");
    return (QDir::isAbsolutePath(state) ? state : QDir::homePath() + QStringLiteral("/.local/state"))
           + QStringLiteral("/uqportal/views");
}

Views::Views(const QString &file, QObject *parent) : QObject(parent), m_file(file.isEmpty() ? defaultFile() : file)
{
    m_config = config::load();
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly) && f.size() < 4 * 1024 * 1024)
        m_folders = QJsonDocument::fromJson(f.readAll()).object();
}

void Views::setConfig(const QVariantMap &config)
{
    if (config == m_config)
        return;
    m_config = config;
    ++m_revision;
    emit changed();
}

bool Views::isKey(const QString &key)
{
    static const QStringList keys = {QStringLiteral("view"),  QStringLiteral("sort"),      QStringLiteral("sort_reverse"),
                                     QStringLiteral("group"), QStringLiteral("zoom_list"), QStringLiteral("zoom_grid")};
    return keys.contains(key);
}

QString Views::get(const QString &folder, const QString &key) const
{
    if (perFolder() && isKey(key)) {
        const QJsonValue v = m_folders.value(folder).toObject().value(key);
        if (v.isString())
            return v.toString();
    }
    return m_config.value(key).toString();
}

bool Views::custom(const QString &folder) const { return perFolder() && m_folders.contains(folder); }

bool Views::set(const QString &folder, const QString &key, const QString &value)
{
    if (!(perFolder() && isKey(key) && folder.startsWith(QLatin1Char('/')))) {
        QString error;
        if (!config::set(key, value, &error)) {
            qWarning("[UQPORTAL-002] couldn't save %s: %s", qPrintable(key), qPrintable(error));
            return false;
        }
        setConfig(config::load());
        return true;
    }
    // The value must be one the config takes for that key.
    QString error;
    config::withValue(QString(), key, value, &error);
    if (!error.isEmpty()) {
        qWarning("[UQPORTAL-002] couldn't save %s: %s", qPrintable(key), qPrintable(error));
        return false;
    }
    QJsonObject mine = m_folders.value(folder).toObject();
    mine.insert(key, value);
    m_folders.remove(folder);
    // Past the limit some other folder's choices go (JSON keeps names in order: the first by name).
    while (m_folders.size() >= kMaxFolders)
        m_folders.remove(m_folders.begin().key());
    m_folders.insert(folder, mine);
    save();
    ++m_revision;
    emit changed();
    return true;
}

void Views::forget(const QString &folder)
{
    if (!m_folders.contains(folder))
        return;
    m_folders.remove(folder);
    save();
    ++m_revision;
    emit changed();
}

void Views::save()
{
    if (!config::writeAtomically(m_file, QJsonDocument(m_folders).toJson(QJsonDocument::Compact)))
        qWarning("[UQPORTAL-002] couldn't save the folder views in %s", qPrintable(m_file));
}

} // namespace uqportal
