#include "menuprovider.h"
#include "desktopfile.h"
#include "execline.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>

#include <algorithm>

namespace uqportal {

namespace menuprovider {

namespace {
constexpr int kMaxEntries = 60;
constexpr int kMaxLabel = 80;
constexpr int kMaxText = 2000;
QString cut(const QString &s, int max)
{
    QString t = s;
    for (QChar &c : t)
        if (c.unicode() < 0x20 && c != u'\n')
            c = u' ';
    return t.size() > max ? t.left(max - 1) + QStringLiteral("…") : t;
}
QStringList texts(const QJsonValue &v, int max)
{
    QStringList out;
    for (const QJsonValue &x : v.toArray())
        if (x.isString() && out.size() < 40)
            out << cut(x.toString(), max);
    return out;
}
QVariantMap failed(const QString &why) { return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), why}}; }
QJsonObject object(const QByteArray &json)
{
    QJsonParseError e{};
    const QJsonDocument d = QJsonDocument::fromJson(json, &e);
    return e.error == QJsonParseError::NoError && d.isObject() ? d.object() : QJsonObject();
}
QString errorOf(const QJsonObject &o, const char *fallback)
{
    const QString e = o.value(QLatin1String("error")).toString();
    return e.isEmpty() ? QString::fromUtf8(fallback) : cut(e, kMaxText);
}
} // namespace

QString dir()
{
    const QString d = qEnvironmentVariable("UQPORTAL_MENUS");
    return d.isEmpty() ? QStringLiteral("/usr/share/uqportal/menus") : d;
}

QList<Provider> load(const QString &folder, bool strict)
{
    QList<Provider> out;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.menu")}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        QFile f(folder + u'/' + file);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const auto keys = desktopfile::groups(QString::fromUtf8(f.read(64 * 1024))).value(QStringLiteral("uQportal Menu"));
        Provider p;
        p.id = file.chopped(5);
        p.name = cut(keys.value(QStringLiteral("Name")).trimmed(), 40);
        p.icon = keys.value(QStringLiteral("Icon")).trimmed();
        p.menu = execline::split(keys.value(QStringLiteral("Menu")));
        p.plan = execline::split(keys.value(QStringLiteral("Plan")));
        p.apply = execline::split(keys.value(QStringLiteral("Apply")));
        p.applyConfirm = execline::split(keys.value(QStringLiteral("ApplyConfirm")));
        p.open = execline::split(keys.value(QStringLiteral("Open")));
        p.dots = execline::split(keys.value(QStringLiteral("Dots")));
        const auto good = [strict](const QStringList &argv, bool needed) {
            if (argv.isEmpty())
                return !needed;
            const QString prog = QDir::cleanPath(argv.first());
            return prog == argv.first() && prog.startsWith(u'/') && (!strict || prog.startsWith(QLatin1String("/usr/")));
        };
        if (p.name.isEmpty() || !good(p.menu, true) || !good(p.plan, true) || !good(p.apply, true) || !good(p.applyConfirm, false)
            || !good(p.open, false) || !good(p.dots, false))
            continue;
        out << p;
    }
    std::sort(out.begin(), out.end(), [](const Provider &a, const Provider &b) { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
    return out;
}

QStringList fill(const QStringList &argv, const QHash<QChar, QString> &codes)
{
    QStringList out;
    for (const QString &a : argv)
        out << (a.size() == 2 && a.at(0) == u'%' && codes.contains(a.at(1)) ? codes.value(a.at(1)) : a);
    return out;
}

QVariantMap parseMenu(const QByteArray &json)
{
    const QJsonObject o = object(json);
    if (o.isEmpty())
        return failed(QStringLiteral("Its answer wasn't readable."));
    if (!o.value(QLatin1String("ok")).toBool())
        return failed(errorOf(o, "It had nothing for this folder."));
    QVariantList entries;
    for (const QJsonValue &v : o.value(QLatin1String("entries")).toArray()) {
        const QJsonObject e = v.toObject();
        const QString kind = e.value(QLatin1String("kind")).toString();
        const QString label = cut(e.value(QLatin1String("label")).toString().trimmed(), kMaxLabel);
        if ((kind != QLatin1String("plan") && kind != QLatin1String("open")) || label.isEmpty()
            || e.value(QLatin1String("enabled")) == QJsonValue(false))
            continue;
        QVariantMap m{{QStringLiteral("id"), e.value(QLatin1String("id")).toString()},
                      {QStringLiteral("name"), label},
                      {QStringLiteral("kind"), kind},
                      {QStringLiteral("safe"), e.value(QLatin1String("safe")).toBool()},
                      {QStringLiteral("group"), cut(e.value(QLatin1String("group")).toString(), 40)},
                      {QStringLiteral("action"), e.value(QLatin1String("action")).toObject().toVariantMap()}};
        QVariantList needs;
        for (const QJsonValue &n : e.value(QLatin1String("needs")).toArray()) {
            const QString name = n.toObject().value(QLatin1String("name")).toString();
            if (!name.isEmpty())
                needs << QVariantMap{{QStringLiteral("name"), name},
                                     {QStringLiteral("label"), cut(n.toObject().value(QLatin1String("label")).toString(), kMaxLabel)}};
        }
        m.insert(QStringLiteral("needs"), needs);
        entries << m;
        if (entries.size() == kMaxEntries)
            break;
    }
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("state"), cut(o.value(QLatin1String("state")).toString(), kMaxLabel)},
            {QStringLiteral("entries"), entries}};
}

QVariantMap parsePlan(const QByteArray &json)
{
    const QJsonObject o = object(json);
    if (o.isEmpty())
        return failed(QStringLiteral("Its answer wasn't readable."));
    const QString token = o.value(QLatin1String("token")).toString();
    if (!o.value(QLatin1String("ok")).toBool() || token.isEmpty())
        return failed(errorOf(o, "It couldn't plan that."));
    const QJsonValue confirm = o.value(QLatin1String("confirmName"));
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("title"), cut(o.value(QLatin1String("title")).toString(), kMaxLabel * 2)},
            {QStringLiteral("commands"), texts(o.value(QLatin1String("commands")), kMaxText)},
            {QStringLiteral("warnings"), texts(o.value(QLatin1String("warnings")), kMaxText)},
            {QStringLiteral("note"), cut(o.value(QLatin1String("note")).toString(), kMaxText)},
            {QStringLiteral("undo"), cut(o.value(QLatin1String("undo")).toString(), kMaxText)},
            {QStringLiteral("confirmName"), confirm.isString() ? cut(confirm.toString(), kMaxLabel) : QString()},
            {QStringLiteral("token"), token},
            {QStringLiteral("safe"), o.value(QLatin1String("safe")).toBool()}};
}

QVariantMap parseApply(const QByteArray &json)
{
    const QJsonObject o = object(json);
    if (o.isEmpty())
        return failed(QStringLiteral("Its answer wasn't readable."));
    if (!o.value(QLatin1String("ok")).toBool())
        return failed(errorOf(o, "It didn't work."));
    // Optional: a short note, and warnings the person must see (e.g. a virus check of a clone).
    QStringList warnings;
    for (const auto &w : o.value(QLatin1String("warnings")).toArray())
        if (w.isString() && warnings.size() < 5)
            warnings << w.toString().left(300);
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("done"), o.value(QLatin1String("steps")).toArray().size()},
            {QStringLiteral("note"), o.value(QLatin1String("note")).toString().left(300)},
            {QStringLiteral("warnings"), warnings}};
}

QVariantMap parseDots(const QByteArray &json)
{
    static const QStringList states{QStringLiteral("clean"), QStringLiteral("changed"), QStringLiteral("ahead"),
                                    QStringLiteral("behind"), QStringLiteral("conflict")};
    const QJsonObject o = object(json);
    QVariantMap out;
    if (!o.value(QLatin1String("ok")).toBool())
        return out;
    const QJsonObject repos = o.value(QLatin1String("repos")).toObject();
    for (auto it = repos.begin(); it != repos.end() && out.size() < 500; ++it) {
        const QString state = it.value().toObject().value(QLatin1String("state")).toString();
        const QString &name = it.key();
        if (states.contains(state) && !name.isEmpty() && !name.contains(u'/') && name != QLatin1String("..") && name.size() <= 255)
            out.insert(name, state);
    }
    return out;
}

} // namespace menuprovider

MenuProviders::MenuProviders(QObject *parent)
    : QObject(parent), m_list(menuprovider::load(menuprovider::dir(), qEnvironmentVariableIsEmpty("UQPORTAL_MENUS")))
{
}

QVariantList MenuProviders::providers() const
{
    QVariantList out;
    for (const auto &p : m_list)
        out << QVariantMap{{QStringLiteral("id"), p.id}, {QStringLiteral("name"), p.name}, {QStringLiteral("icon"), p.icon}};
    return out;
}

bool MenuProviders::hasDots() const
{
    return std::any_of(m_list.cbegin(), m_list.cend(), [](const menuprovider::Provider &p) { return !p.dots.isEmpty(); });
}

void MenuProviders::askDots(const QString &folder)
{
    if (!folder.startsWith(u'/'))
        return;
    for (const auto &p : m_list) {
        if (p.dots.isEmpty())
            continue;
        runJson(menuprovider::fill(p.dots, {{u'f', folder}}), 15000, [this, folder](const QByteArray &out, const QString &err) {
            emit dotsReady(folder, err.isEmpty() ? menuprovider::parseDots(out) : QVariantMap{});
        });
        return;
    }
}

const menuprovider::Provider *MenuProviders::find(const QString &id) const
{
    for (const auto &p : m_list)
        if (p.id == id)
            return &p;
    return nullptr;
}

void MenuProviders::runJson(const QStringList &argv, int timeoutMs, std::function<void(const QByteArray &, const QString &)> done)
{
    auto *p = new QProcess(this);
    p->setProcessEnvironment(execline::environment());
    p->setWorkingDirectory(QDir::homePath());
    p->setStandardInputFile(QProcess::nullDevice());
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, [p] { p->kill(); });
    connect(p, &QProcess::finished, this, [p, done](int, QProcess::ExitStatus st) {
        p->deleteLater();
        // The answer is JSON either way (a refusal exits 1 with {ok: false, error}).
        done(st == QProcess::NormalExit ? p->readAllStandardOutput().left(4 << 20) : QByteArray(),
             st == QProcess::NormalExit ? QString() : QStringLiteral("It stopped before answering."));
    });
    connect(p, &QProcess::errorOccurred, this, [p, done](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        done(QByteArray(), QStringLiteral("It couldn't be started."));
    });
    timer->start(timeoutMs);
    p->start(argv.first(), argv.mid(1));
}

void MenuProviders::ask(const QString &id, const QString &folder)
{
    const auto *p = find(id);
    if (!p || !folder.startsWith(u'/'))
        return;
    runJson(menuprovider::fill(p->menu, {{u'f', folder}}), 15000, [this, id, folder](const QByteArray &out, const QString &err) {
        QVariantMap a = err.isEmpty() ? menuprovider::parseMenu(out) : QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
        m_kept.insert(id + u'\n' + folder, Kept{QDateTime::currentMSecsSinceEpoch(), a});
        emit menuReady(id, folder, a);
    });
}

QVariantMap MenuProviders::cached(const QString &id, const QString &folder) const
{
    const auto it = m_kept.constFind(id + u'\n' + folder);
    if (it == m_kept.cend() || QDateTime::currentMSecsSinceEpoch() - it->at > 20000)
        return {};
    return it->answer;
}

void MenuProviders::forget() { m_kept.clear(); }

void MenuProviders::plan(const QString &id, const QString &folder, const QVariantMap &action)
{
    const auto *p = find(id);
    if (!p)
        return;
    const QString json = QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(action)).toJson(QJsonDocument::Compact));
    runJson(menuprovider::fill(p->plan, {{u'f', folder}, {u'a', json}}), 120000, [this, id, folder](const QByteArray &out, const QString &err) {
        emit planned(id, folder, err.isEmpty() ? menuprovider::parsePlan(out) : QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}});
    });
}

void MenuProviders::apply(const QString &id, const QString &token, const QString &confirm)
{
    const auto *p = find(id);
    if (!p || token.isEmpty() || token.startsWith(u'-') || (!confirm.isEmpty() && p->applyConfirm.isEmpty()))
        return;
    const QStringList argv = confirm.isEmpty() ? menuprovider::fill(p->apply, {{u't', token}})
                                               : menuprovider::fill(p->applyConfirm, {{u't', token}, {u'c', confirm}});
    runJson(argv, 600000, [this, id](const QByteArray &out, const QString &err) {
        m_kept.clear();
        emit applied(id, err.isEmpty() ? menuprovider::parseApply(out) : QVariantMap{{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}});
    });
}

bool MenuProviders::open(const QString &id, const QString &folder)
{
    const auto *p = find(id);
    return p && !p->open.isEmpty() && execline::detach(menuprovider::fill(p->open, {{u'f', folder}}), folder);
}

} // namespace uqportal
