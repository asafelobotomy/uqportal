// uqportal's page in uQ Settings (docs/settings-pages.md in the uQ repository), laid out like
// Settings' own pages (uq_api = 2). Every read and change is a `uqportal` command declared in
// page.toml; all text goes through UqLabel. The pure parts live in logic.js.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.uq.settings
import "logic.js" as Logic

SettingsPage {
    id: page

    property var ctx
    property string highlight
    property var status: null
    property var config: null
    /// The rows that aren't at their default: Settings marks them and puts one back.
    readonly property var changedSettings: Logic.changed(page.config)
    property string readError: ""
    property string note: ""
    property bool working: false
    property bool dead: false
    property var watches: []

    pageId: "uqportal"

    Component.onDestruction: {
        dead = true;
        if (ctx)
            for (const w of watches)
                ctx.command.unwatch(w);
    }

    onCtxChanged: {
        if (!ctx)
            return;
        page.watches.push(ctx.command.watch("status", r => {
            if (page.dead)
                return;
            const s = Logic.parseStatus(r);
            page.status = s.ok ? s : null;
            page.readError = s.ok ? page.readError : s.error;
        }));
        page.watches.push(ctx.command.watch("config", r => {
            if (page.dead)
                return;
            const c = Logic.parseConfig(r);
            page.config = c.ok ? c.values : null;
            page.readError = c.ok ? "" : c.error;
        }));
    }

    function resetSetting(settingId) {
        page.run("config-set", [settingId, page.config.defaults[settingId]]);
    }

    function value(key) {
        return page.config ? page.config[key] : undefined;
    }

    function run(id, args) {
        if (!ctx || page.working)
            return;
        page.working = true;
        page.note = "";
        ctx.command.run(id, args, r => {
            if (page.dead)
                return;
            page.working = false;
            if (r.error || r.cancelled)
                page.note = Logic.failure(r);
        });
    }

    headerItems: [
        QQC2.Button {
            text: "Open uQportal"
            onClicked: page.ctx.openApp("io.github.asafelobotomy.uqportal.files.desktop")
        }
    ]

    banners: [
        ErrorCard {
            visible: page.readError !== ""
            title: "Couldn't read the file picker's settings"
            detail: page.readError
        }
    ]

    SettingsTab {
        title: "Files"
        iconName: "io.github.asafelobotomy.uqportal"

        SettingsCard {
            title: "uQ's file picker"
            iconName: "document-open"
            help: "Browsers, Electron apps and Flatpak apps ask the desktop portal for their Open, Save and Open with dialogs. uQ answers with its own, in your theme."

            SwitchRow {
                settingId: "enabled"
                label: "Use uQ's file picker and Open with dialog"
                iconName: "document-open"
                highlight: page.highlight
                value: !!page.status && page.status.enabled
                enabled: page.status !== null && !page.working
                onChosen: v => page.run(v ? "enable" : "disable", [])
            }
            UqLabel {
                text: page.note !== "" ? page.note : (page.status ? page.status.summary : "Checking…")
                color: page.note !== "" ? ((page.ctx && page.ctx.theme.colors && page.ctx.theme.colors.error) || "red")
                                        : ((page.ctx && page.ctx.theme.colors && page.ctx.theme.colors.text_muted) || "gray")
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }

        SettingsCard {
            title: "Files"
            iconName: "folder"

            SwitchRow {
                settingId: "show_hidden"
                label: "Show hidden files"
                iconName: "view-hidden"
                highlight: page.highlight
                value: page.value("show_hidden") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["show_hidden", v ? "true" : "false"])
                HelpTip { tip: "Ctrl+H in the picker does the same." }
            }
            SwitchRow {
                settingId: "folders_first"
                label: "List folders before files"
                iconName: "folder"
                highlight: page.highlight
                value: page.value("folders_first") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["folders_first", v ? "true" : "false"])
            }
            SwitchRow {
                settingId: "preview"
                label: "Show a preview when the pointer rests on a file"
                iconName: "view-preview"
                highlight: page.highlight
                value: page.value("preview") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["preview", v ? "true" : "false"])
            }
            SwitchRow {
                settingId: "thumbnails"
                label: "Show thumbnails"
                iconName: "image-x-generic"
                highlight: page.highlight
                value: page.value("thumbnails") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["thumbnails", v ? "true" : "false"])
                HelpTip { tip: "Pictures, and videos and documents that have a thumbnailer, from the cache Dolphin and Nautilus share." }
            }
            SwitchRow {
                settingId: "search_below"
                label: "Search subfolders too"
                iconName: "folder-open"
                highlight: page.highlight
                value: page.value("search_below") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["search_below", v ? "true" : "false"])
            }
            SwitchRow {
                settingId: "search_inside"
                label: "Search inside files too"
                iconName: "edit-find"
                highlight: page.highlight
                value: page.value("search_inside") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["search_inside", v ? "true" : "false"])
                HelpTip { tip: "Typing three or more letters also finds text files that hold them, and shows the line. Files over 4 MB are not read." }
            }
            SettingRow {
                settingId: "view"
                label: "Show files as"
                iconName: "view-list-icons"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.VIEWS.map(c => c[1])
                    currentIndex: Logic.indexOf(Logic.VIEWS, page.value("view"))
                    enabled: page.config !== null && !page.working
                    onActivated: i => page.run("config-set", ["view", Logic.VIEWS[i][0]])
                }
            }
            SettingRow {
                settingId: "group"
                label: "Group files"
                iconName: "view-group"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.GROUPS.map(c => c[1])
                    currentIndex: Logic.indexOf(Logic.GROUPS, page.value("group"))
                    enabled: page.config !== null && !page.working
                    onActivated: i => page.run("config-set", ["group", Logic.GROUPS[i][0]])
                }
            }
            SwitchRow {
                settingId: "per_folder_view"
                label: "Remember the view of each folder"
                iconName: "folder-favorites"
                highlight: page.highlight
                value: page.value("per_folder_view") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["per_folder_view", v ? "true" : "false"])
                HelpTip { tip: "List or grid, sort, groups and zoom chosen in a folder stay with that folder. Use the usual view here, in the view menu, forgets them." }
            }
            SettingRow {
                settingId: "sort"
                label: "Sort files"
                iconName: "view-sort"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.SORTS.map(c => c[1])
                    currentIndex: Logic.indexOf(Logic.SORTS, page.value("sort"))
                    enabled: page.config !== null && !page.working
                    onActivated: i => page.run("config-set", ["sort", Logic.SORTS[i][0]])
                }
            }
            SwitchRow {
                settingId: "sort_reverse"
                label: "Sort the other way round"
                iconName: "view-sort-descending"
                highlight: page.highlight
                value: page.value("sort_reverse") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["sort_reverse", v ? "true" : "false"])
                HelpTip { tip: "Z to A, oldest first, smallest first. A click on the sorted column's heading turns it round too." }
            }
            SettingRow {
                settingId: "start_in"
                label: "Start in"
                iconName: "go-home"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.STARTS.map(c => c[1])
                    currentIndex: Logic.indexOf(Logic.STARTS, page.value("start_in"))
                    enabled: page.config !== null && !page.working
                    onActivated: i => page.run("config-set", ["start_in", Logic.STARTS[i][0]])
                }
            }
        }

        SettingsCard {
            title: "File manager"
            iconName: "system-file-manager"
            help: "These only change uQportal's own window, not the picker other apps open."

            SettingRow {
                settingId: "folder_sizes"
                label: "Folder sizes"
                iconName: "drive-harddisk"
                highlight: page.highlight
                UqComboBox {
                    model: Logic.FOLDER_SIZES.map(c => c[1])
                    currentIndex: Logic.indexOf(Logic.FOLDER_SIZES, page.value("folder_sizes"))
                    enabled: page.config !== null && !page.working
                    onActivated: i => page.run("config-set", ["folder_sizes", Logic.FOLDER_SIZES[i][0]])
                }
                HelpTip { tip: "How much each folder holds, counted this many folders deep. A + after a size means there is more further down." }
            }
            SwitchRow {
                settingId: "single_click"
                label: "Open files and folders with one click"
                iconName: "input-mouse"
                highlight: page.highlight
                value: page.value("single_click") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["single_click", v ? "true" : "false"])
                HelpTip { tip: "Ctrl+click and Shift+click still pick things without opening them." }
            }
            SwitchRow {
                settingId: "restore_tabs"
                label: "Open last time's tabs"
                iconName: "tab-duplicate"
                highlight: page.highlight
                value: page.value("restore_tabs") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["restore_tabs", v ? "true" : "false"])
                HelpTip { tip: "Opening uQportal without a folder shows the tabs it had when it last closed. Ctrl+Shift+T reopens a tab you closed." }
            }
            SwitchRow {
                settingId: "show_recent"
                label: "Show Recent in the side list"
                iconName: "document-open-recent"
                highlight: page.highlight
                value: page.value("show_recent") !== "false"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["show_recent", v ? "true" : "false"])
                HelpTip { tip: "Recent lists the files apps used lately. Every app's file picker shows it, so turn it off to keep one app's files out of another's picker. Apps still keep their own list." }
            }
            SwitchRow {
                settingId: "git_dots"
                label: "Show git state dots on repo folders"
                iconName: "vcs-normal"
                highlight: page.highlight
                value: page.value("git_dots") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["git_dots", v ? "true" : "false"])
                HelpTip { tip: "Needs GutCheck. A dot by each repo folder: green nothing to do, yellow changes not committed, blue commits to push or pull, red a conflict. Read from local git only." }
            }
            SwitchRow {
                settingId: "confirm_trash"
                label: "Ask before moving things to the trash"
                iconName: "user-trash"
                highlight: page.highlight
                value: page.value("confirm_trash") === "true"
                enabled: page.config !== null && !page.working
                onChosen: v => page.run("config-set", ["confirm_trash", v ? "true" : "false"])
            }
        }
    }
}
