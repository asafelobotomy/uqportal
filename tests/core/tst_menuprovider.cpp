// Menu providers (GutCheck's Git menu): which files count, whole-argument codes, the three answers
// checked, and a stand-in provider asked for a menu, a plan and an apply.
#include "menuprovider.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace uqportal;

class TstMenuProvider : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;

    void write(const QString &name, const QByteArray &data, bool exec = false)
    {
        QFile f(m_dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
        f.close();
        if (exec)
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
    }

private slots:
    void load()
    {
        write(QStringLiteral("git.menu"), "[uQportal Menu]\nName=Git\nIcon=vcs-normal\n"
                                          "Menu=/usr/bin/gutcheck --cli menu %f --json\n"
                                          "Plan=/usr/bin/gutcheck --cli plan %f %a --json\n"
                                          "Apply=/usr/bin/gutcheck --cli apply %t --json\n"
                                          "ApplyConfirm=/usr/bin/gutcheck --cli apply %t --confirm %c --json\n"
                                          "Dots=/usr/bin/gutcheck --cli dots %f --json\n");
        write(QStringLiteral("home.menu"), "[uQportal Menu]\nName=Mine\nMenu=/home/me/x %f\nPlan=/usr/bin/a\nApply=/usr/bin/a\n");
        write(QStringLiteral("relative.menu"), "[uQportal Menu]\nName=Rel\nMenu=x %f\nPlan=/usr/bin/a\nApply=/usr/bin/a\n");
        write(QStringLiteral("dots.menu"), "[uQportal Menu]\nName=Dots\nMenu=/usr/../tmp/x\nPlan=/usr/bin/a\nApply=/usr/bin/a\n");
        write(QStringLiteral("baddots.menu"), "[uQportal Menu]\nName=BadDots\nMenu=/usr/bin/a\nPlan=/usr/bin/a\nApply=/usr/bin/a\nDots=x %f\n");
        write(QStringLiteral("noplan.menu"), "[uQportal Menu]\nName=NoPlan\nMenu=/usr/bin/a\nApply=/usr/bin/a\n");
        write(QStringLiteral("other.txt"), "[uQportal Menu]\nName=Txt\nMenu=/usr/bin/a\nPlan=/usr/bin/a\nApply=/usr/bin/a\n");
        const auto strict = menuprovider::load(m_dir.path(), true);
        QCOMPARE(strict.size(), 1);
        QCOMPARE(strict.first().id, QStringLiteral("git"));
        QCOMPARE(strict.first().name, QStringLiteral("Git"));
        QCOMPARE(strict.first().dots.size(), 5);
        QCOMPARE(strict.first().menu, (QStringList{QStringLiteral("/usr/bin/gutcheck"), QStringLiteral("--cli"), QStringLiteral("menu"), QStringLiteral("%f"), QStringLiteral("--json")}));
        // Outside tests a program must be under /usr; a relative one or one with .. never counts.
        QCOMPARE(menuprovider::load(m_dir.path(), false).size(), 2);
    }

    void fillsWholeArgumentsOnly()
    {
        const QStringList argv{QStringLiteral("/usr/bin/a"), QStringLiteral("%f"), QStringLiteral("x%f"), QStringLiteral("%a"), QStringLiteral("%z")};
        QCOMPARE(menuprovider::fill(argv, {{u'f', QStringLiteral("/p q; rm -rf ~")}, {u'a', QStringLiteral("{\"type\":\"push\"}")}}),
                 (QStringList{QStringLiteral("/usr/bin/a"), QStringLiteral("/p q; rm -rf ~"), QStringLiteral("x%f"), QStringLiteral("{\"type\":\"push\"}"), QStringLiteral("%z")}));
    }

    void parsesAnswers()
    {
        const auto m = menuprovider::parseMenu(R"({"ok":true,"state":"main · 1 to push","entries":[
            {"id":"fetch","label":"Fetch","kind":"plan","action":{"type":"fetch"},"safe":true},
            {"id":"pull","label":"Pull","kind":"plan","action":{"type":"pull"},"enabled":false},
            {"id":"x","label":"Odd","kind":"shell"},
            {"id":"commit","label":"Commit all…","kind":"plan","action":{"type":"commit-all"},"needs":[{"name":"message","label":"Commit message"}]},
            {"id":"open","label":"Open in GutCheck","kind":"open"}]})");
        QVERIFY(m.value(QStringLiteral("ok")).toBool());
        const QVariantList e = m.value(QStringLiteral("entries")).toList();
        QCOMPARE(e.size(), 3);
        QCOMPARE(e.at(0).toMap().value(QStringLiteral("safe")).toBool(), true);
        QCOMPARE(e.at(1).toMap().value(QStringLiteral("needs")).toList().size(), 1);
        QCOMPARE(e.at(2).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("open"));
        QCOMPARE(menuprovider::parseMenu("{\"ok\":false,\"error\":\"Not here.\"}").value(QStringLiteral("error")).toString(), QStringLiteral("Not here."));
        QVERIFY(!menuprovider::parseMenu("garbage").value(QStringLiteral("ok")).toBool());

        const auto p = menuprovider::parsePlan(R"({"ok":true,"title":"Push main","commands":["git push"],"warnings":[],"confirmName":"site","token":"abc","safe":false})");
        QCOMPARE(p.value(QStringLiteral("confirmName")).toString(), QStringLiteral("site"));
        QCOMPARE(p.value(QStringLiteral("commands")).toStringList(), QStringList{QStringLiteral("git push")});
        QVERIFY(!menuprovider::parsePlan(R"({"ok":true,"title":"No token"})").value(QStringLiteral("ok")).toBool());
        QCOMPARE(menuprovider::parseApply(R"({"ok":true,"steps":[{"cmd":"a","ok":true},{"cmd":"b","ok":true}]})").value(QStringLiteral("done")).toInt(), 2);
        QCOMPARE(menuprovider::parseApply(R"({"ok":false,"error":"Something changed."})").value(QStringLiteral("error")).toString(), QStringLiteral("Something changed."));
        const auto dots = menuprovider::parseDots(R"({"ok":true,"repos":{"site":{"state":"changed"},"api":{"state":"clean"},"a/b":{"state":"clean"},"..":{"state":"clean"},"x":{"state":"odd"},"y":3}})");
        QCOMPARE(dots, (QVariantMap{{QStringLiteral("site"), QStringLiteral("changed")}, {QStringLiteral("api"), QStringLiteral("clean")}}));
        QVERIFY(menuprovider::parseDots(R"({"ok":false,"repos":{"site":{"state":"changed"}}})").isEmpty());
        const auto warned = menuprovider::parseApply(R"({"ok":true,"steps":[],"note":"n","warnings":["Threat found.",3]})");
        QCOMPARE(warned.value(QStringLiteral("note")).toString(), QStringLiteral("n"));
        QCOMPARE(warned.value(QStringLiteral("warnings")).toStringList(), QStringList{QStringLiteral("Threat found.")});
    }

    void runsAStandIn()
    {
        QTemporaryDir d;
        const QString prog = d.filePath(QStringLiteral("fake"));
        {
            QFile f(prog);
            QVERIFY(f.open(QIODevice::WriteOnly));
            // Echo what it was asked, as the contract's JSON.
            f.write("#!/bin/sh\ncase \"$1\" in\n"
                    " menu) printf '{\"ok\":true,\"state\":\"%s\",\"entries\":[{\"id\":\"push\",\"label\":\"Push\",\"kind\":\"plan\",\"action\":{\"type\":\"push\"},\"safe\":true}]}' \"$2\";;\n"
                    " plan) [ \"$3\" = '{\"type\":\"push\"}' ] && printf '{\"ok\":true,\"title\":\"%s\",\"commands\":[],\"warnings\":[],\"token\":\"tok\",\"safe\":true}' \"$2\";;\n"
                    " dots) printf '{\"ok\":true,\"repos\":{\"site\":{\"state\":\"ahead\"}}}';;\n"
                    " apply) [ \"$2\" = tok ] && [ \"$3\" = --confirm ] && [ \"$4\" = site ] && echo '{\"ok\":true,\"steps\":[{}]}' || { echo '{\"ok\":false,\"error\":\"bad\"}'; exit 1; };;\n"
                    "esac\n");
            f.close();
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        }
        QFile m(d.filePath(QStringLiteral("t.menu")));
        QVERIFY(m.open(QIODevice::WriteOnly));
        m.write(QStringLiteral("[uQportal Menu]\nName=T\nMenu=%1 menu %f\nPlan=%1 plan %f %a\nApply=%1 apply %t\nApplyConfirm=%1 apply %t --confirm %c\nDots=%1 dots %f\n").arg(prog).toUtf8());
        m.close();
        qputenv("UQPORTAL_MENUS", d.path().toUtf8());
        MenuProviders menus;
        QCOMPARE(menus.providers().size(), 1);

        QVERIFY(menus.hasDots());
        QSignalSpy dotted(&menus, &MenuProviders::dotsReady);
        menus.askDots(QStringLiteral("/srv"));
        QVERIFY(dotted.wait(5000));
        QCOMPARE(dotted.first().at(1).toMap().value(QStringLiteral("site")).toString(), QStringLiteral("ahead"));

        QSignalSpy ready(&menus, &MenuProviders::menuReady);
        menus.ask(QStringLiteral("t"), QStringLiteral("/srv/my repo"));
        QVERIFY(ready.wait(5000));
        QCOMPARE(ready.first().at(2).toMap().value(QStringLiteral("state")).toString(), QStringLiteral("/srv/my repo"));
        QVERIFY(!menus.cached(QStringLiteral("t"), QStringLiteral("/srv/my repo")).isEmpty());

        QSignalSpy planned(&menus, &MenuProviders::planned);
        menus.plan(QStringLiteral("t"), QStringLiteral("/srv/r"), {{QStringLiteral("type"), QStringLiteral("push")}});
        QVERIFY(planned.wait(5000));
        QCOMPARE(planned.first().at(2).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("/srv/r"));

        QSignalSpy applied(&menus, &MenuProviders::applied);
        menus.apply(QStringLiteral("t"), QStringLiteral("tok"), QStringLiteral("site"));
        QVERIFY(applied.wait(5000));
        QVERIFY(applied.first().at(1).toMap().value(QStringLiteral("ok")).toBool());
        // An apply clears what was kept: the folder's state has changed.
        QVERIFY(menus.cached(QStringLiteral("t"), QStringLiteral("/srv/my repo")).isEmpty());
        menus.apply(QStringLiteral("t"), QStringLiteral("tok"), QString());
        QVERIFY(applied.wait(5000));
        QCOMPARE(applied.last().at(1).toMap().value(QStringLiteral("error")).toString(), QStringLiteral("bad"));
        // A token that looks like an option never runs.
        menus.apply(QStringLiteral("t"), QStringLiteral("--help"), QString());
        QVERIFY(!applied.wait(500));
        qunsetenv("UQPORTAL_MENUS");
    }
};

QTEST_GUILESS_MAIN(TstMenuProvider)
#include "tst_menuprovider.moc"
