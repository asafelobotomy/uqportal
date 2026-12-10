// Menu providers: another app's submenu on a folder's right-click (GutCheck's Git menu first).
// A provider is a `*.menu` file in /usr/share/uqportal/menus (root's, so only a package puts one
// there) naming fixed commands; uQportal fills in whole arguments only (%f the folder, %a an
// action as JSON, %t a plan token, %c a typed confirmation) and never runs a shell. The contract:
//   Menu  → {ok, state?, entries: [{id, label, kind: "plan"|"open", action?, safe?, enabled?,
//            group?, needs?: [{name, label}]}]}
//   Plan  → {ok, title, commands[], warnings[], note?, undo?, confirmName?, token, safe?} or
//           {ok: false, error}
//   Apply → {ok, steps?: [{cmd, ok}], note?, warnings?} or {ok: false, error}
//   Dots  → {ok, repos: {<name of a folder directly inside %f>: {state}}} (optional; the
//           file manager's `git_dots`): state is clean, changed, ahead, behind or conflict
// Each answer is JSON on stdout. Qt Core only.
#pragma once

#include <QHash>
#include <functional>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

namespace uqportal {

namespace menuprovider {

struct Provider {
    QString id;   // the file name without .menu
    QString name; // the submenu's title
    QString icon;
    QStringList menu, plan, apply, applyConfirm, open, dots;
};

/// $UQPORTAL_MENUS (tests), else /usr/share/uqportal/menus.
QString dir();
/// The providers in `dir`, by name. A file is left out when a command's program isn't an
/// absolute path, or isn't under /usr when `strict` (always, outside tests), or Name, Menu,
/// Plan or Apply is missing.
QList<Provider> load(const QString &dir, bool strict = true);
/// `argv` with each argument that is exactly %f, %a, %t or %c replaced by its value.
QStringList fill(const QStringList &argv, const QHash<QChar, QString> &codes);

/// The Menu answer, checked and trimmed: {ok, state, entries} with at most 60 entries, labels
/// cut to 80 characters, entries with enabled: false left out; {ok: false, error} otherwise.
QVariantMap parseMenu(const QByteArray &json);
/// The Plan answer, checked: {ok, title, commands, warnings, note, undo, confirmName, token, safe}.
QVariantMap parsePlan(const QByteArray &json);
/// The Apply answer: {ok, error, done, note, warnings} (done: how many steps ran).
QVariantMap parseApply(const QByteArray &json);
/// The Dots answer: {folder name: state}, only known states and plain names, at most 500 ({} when
/// unreadable).
QVariantMap parseDots(const QByteArray &json);

} // namespace menuprovider

class MenuProviders : public QObject {
    Q_OBJECT
    /// [{id, name, icon}] of the installed providers.
    Q_PROPERTY(QVariantList providers READ providers CONSTANT)
    /// A provider can show folder dots (Dots=).
    Q_PROPERTY(bool hasDots READ hasDots CONSTANT)

public:
    explicit MenuProviders(QObject *parent = nullptr);
    QVariantList providers() const;
    bool hasDots() const;

    /// Asks provider `id` for `folder`'s entries; the answer comes as `menuReady`. Answers are
    /// kept for 20 s: `cached` gives one still fresh (or {} ).
    Q_INVOKABLE void ask(const QString &id, const QString &folder);
    Q_INVOKABLE QVariantMap cached(const QString &id, const QString &folder) const;
    /// Forgets every kept answer (after a change).
    Q_INVOKABLE void forget();
    /// Asks for a preview of `action` in `folder`: `planned`.
    Q_INVOKABLE void plan(const QString &id, const QString &folder, const QVariantMap &action);
    /// Runs a previewed plan (`confirm` when it asked for a typed name): `applied`.
    Q_INVOKABLE void apply(const QString &id, const QString &token, const QString &confirm);
    /// Asks the first provider with Dots= for the state of each repo inside `folder`: `dotsReady`.
    Q_INVOKABLE void askDots(const QString &folder);
    /// Opens the provider's own app on `folder`. False when it couldn't start.
    Q_INVOKABLE bool open(const QString &id, const QString &folder);

signals:
    void menuReady(const QString &id, const QString &folder, const QVariantMap &answer);
    void planned(const QString &id, const QString &folder, const QVariantMap &plan);
    void applied(const QString &id, const QVariantMap &result);
    void dotsReady(const QString &folder, const QVariantMap &dots);

private:
    const menuprovider::Provider *find(const QString &id) const;
    void runJson(const QStringList &argv, int timeoutMs, std::function<void(const QByteArray &, const QString &)> done);

    QList<menuprovider::Provider> m_list;
    struct Kept { qint64 at; QVariantMap answer; };
    QHash<QString, Kept> m_kept;
};

} // namespace uqportal
