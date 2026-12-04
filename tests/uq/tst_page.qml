// uqportal's Settings page, offscreen, with the stub org.uq.settings module and a fake ctx:
//   QT_QPA_PLATFORM=offscreen qmltestrunner -import tests/uq/stub -input tests/uq/tst_page.qml
import QtQuick
import QtTest

Item {
    id: root
    width: 700
    height: 600

    readonly property url pageUrl: Qt.resolvedUrl("../../uq/pages/uqportal/Page.qml")

    readonly property var answers: ({
                status: { code: 0, output: { enabled: false, desktop: "hyprland", file: "/x", version: "0.1.0" } },
                config: { code: 0, output: { show_hidden: "false", sort: "modified", folders_first: "true", preview: "true", start_in: "last" } },
                enable: { code: 0, output: "ok" },
                disable: { code: 0, output: "ok" },
                "config-set": { code: 0, output: "" }
            })

    FakeContext {
        id: fake
        commands: root.answers
        confirmed: ["disable"]
    }

    Loader {
        id: loader
        anchors.fill: parent
    }

    function find(item, pred) {
        if (pred(item))
            return item;
        for (let i = 0; i < item.children.length; ++i) {
            const hit = find(item.children[i], pred);
            if (hit)
                return hit;
        }
        return null;
    }
    function row(id) {
        return find(loader.item, i => i.settingId === id);
    }

    TestCase {
        name: "UqPortalPage"
        when: windowShown

        function init() {
            fake.calls = [];
            fake.confirms = true;
            fake.commands = root.answers;
            loader.source = "";
            loader.source = root.pageUrl;
            verify(loader.status === Loader.Ready, "the page loads");
            loader.item.ctx = fake.ctx;
        }

        function test_reads_status_and_config() {
            tryVerify(() => loader.item.status !== null && loader.item.config !== null);
            compare(loader.item.status.enabled, false);
            verify(find(loader.item, i => typeof i.text === "string" && i.text.indexOf("GTK's file picker") >= 0) !== null);
            compare(row("enabled").value, false);
            compare(row("folders_first").value, true);
        }

        function test_switch_enables() {
            tryVerify(() => loader.item.status !== null);
            row("enabled").chosen(true);
            tryVerify(() => fake.calls.some(c => c[0] === "run" && c[1] === "enable"));
        }

        function test_disable_declined_changes_nothing() {
            fake.commands = Object.assign({}, fake.commands, { status: { code: 0, output: { enabled: true } } });
            fake.confirms = false;
            fake.change("status");
            tryVerify(() => loader.item.status !== null && loader.item.status.enabled);
            row("enabled").chosen(false);
            tryVerify(() => !loader.item.working);
            compare(loader.item.note, "");
        }

        function test_setting_change() {
            tryVerify(() => loader.item.config !== null);
            row("show_hidden").chosen(true);
            tryVerify(() => fake.calls.some(c => c[0] === "run" && c[1] === "config-set" && c[2][0] === "show_hidden" && c[2][1] === "true"));
        }

        function test_file_manager_switches() {
            tryVerify(() => loader.item.config !== null);
            compare(row("single_click").value, false);
            compare(row("confirm_trash").value, false);
            row("single_click").chosen(true);
            tryVerify(() => fake.calls.some(c => c[0] === "run" && c[1] === "config-set" && c[2][0] === "single_click" && c[2][1] === "true"));
            tryVerify(() => !loader.item.working);
            row("confirm_trash").chosen(true);
            tryVerify(() => fake.calls.some(c => c[0] === "run" && c[1] === "config-set" && c[2][0] === "confirm_trash" && c[2][1] === "true"));
        }

        function test_bad_answer_shows_error() {
            fake.commands = Object.assign({}, fake.commands, { config: { error: "uqportal: not found" } });
            loader.source = "";
            loader.source = root.pageUrl;
            loader.item.ctx = fake.ctx;
            tryVerify(() => loader.item.readError === "uqportal: not found");
        }
    }
}
