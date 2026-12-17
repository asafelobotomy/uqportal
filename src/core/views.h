// How each folder is shown: the view settings (list or grid, sort, groups, zoom) come from the
// config file, or, with `per_folder_view` on, from what was last chosen in that folder (Dolphin's
// "remember display style for each folder"). Kept in $XDG_STATE_HOME/uqportal/views (JSON,
// path → {key: value}, at most 2000 folders), never in the folder itself. QML reads it as
// `App.views` and reads `revision` so its bindings follow every change.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

namespace uqportal {

class Views : public QObject {
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    /// `file` is the state file (tests give their own).
    explicit Views(const QString &file = {}, QObject *parent = nullptr);
    /// The settings in effect (config::load()); a change bumps `revision`.
    void setConfig(const QVariantMap &config);
    int revision() const { return m_revision; }
    /// The keys a folder can keep: view, sort, sort_reverse, group, zoom_list, zoom_grid.
    static bool isKey(const QString &key);

    /// `key` for `folder`: the folder's own choice when per-folder views are on and it has one,
    /// else the config's.
    Q_INVOKABLE QString get(const QString &folder, const QString &key) const;
    /// Chooses `value`: for `folder` alone when per-folder views are on (and it is a real
    /// folder), else in the config file. False with a warning when it can't be saved.
    Q_INVOKABLE bool set(const QString &folder, const QString &key, const QString &value);
    /// Whether `folder` has choices of its own (per-folder views on).
    Q_INVOKABLE bool custom(const QString &folder) const;
    /// Back to the usual view for `folder`.
    Q_INVOKABLE void forget(const QString &folder);

    static QString defaultFile();

signals:
    void changed();

private:
    bool perFolder() const { return m_config.value(QStringLiteral("per_folder_view")).toString() == QLatin1String("true"); }
    void save();
    QString m_file;
    QVariantMap m_config;
    QJsonObject m_folders;
    int m_revision = 0;
};

} // namespace uqportal
