import QtQuick
import QtQuick.Controls
import UqPortal
import "logic.js" as Logic

// One folder on show: where it is, the way back and forward, what is picked, and the list
// itself. The file picker has one; the file manager has one per tab. The window around it is
// `host`, which says what a click and a double click mean (rowClicked, rowActivated), takes
// typed keys and dropped files, and owns the file menu (actions).
Item {
    id: pane
    required property var host
    property string folder
    property var backStack: []
    property var forwardStack: []
    property var selected: ({})
    /// Paths to pick again once the folder reloads (what was picked, or what was just made).
    property var keep: []
    /// The keyboard's row's file across a reload ("" for none).
    property string keepCurrent: ""
    property int anchorRow: -1
    property string search: ""
    /// The filter bar (Ctrl+I): only this folder's names holding the text, or fitting a * ? pattern.
    property bool filtering: false
    property string filterText: ""
    function toggleFilter() {
        filtering = !filtering;
        if (!filtering) {
            filterText = "";
            list.forceActiveFocus();
        }
    }
    /// The row that narrows a search by kind, date and size (NarrowBar.qml), and its choices.
    property bool narrowing: false
    property string kind: ""
    property string changed: ""
    property string sized: ""
    function toggleNarrow() {
        narrowing = !narrowing;
        if (!narrowing) {
            kind = changed = sized = "";
            list.forceActiveFocus();
        }
    }
    /// Runs a saved search ({folder, text, kind, when, size}) here.
    function runSearch(s) {
        if (s.folder !== folder)
            go(s.folder);
        narrowing = true;
        kind = s.kind;
        changed = s.when;
        sized = s.size;
        host.setSearch(s.text);
    }
    readonly property alias model: model
    readonly property var fs: App.fs
    readonly property var actions: host.actions
    readonly property var filter: host.filter
    readonly property bool pickFolder: host.pickFolder
    /// Recent, the trash and the inside of an archive are lists, not folders: nothing is made
    /// or pasted in them.
    readonly property bool trash: folder === "trash:"
    readonly property bool inArchive: folder.indexOf("archive:") === 0
    readonly property bool listed: Logic.isList(folder) || inArchive
    /// The folder changed by go(), back() or forward().
    signal navigated()
    signal said(string problem)
    /// A passing note for the bottom line (not a problem).
    signal noted(string text)
    /// The list took the keyboard (a click in it, or a key): with two folders side by side, this
    /// one is now the one the window works on.
    signal focused()

    FolderModel {
        id: model
        folder: pane.folder
        showHidden: App.config.show_hidden === "true"
        sortKey: pane.viewOf("sort")
        sortReverse: pane.viewOf("sort_reverse") === "true"
        groupBy: pane.listed ? "none" : pane.viewOf("group")
        foldersFirst: App.config.folders_first !== "false"
        dirsOnly: pane.pickFolder
        globs: pane.filter ? pane.filter.globs : []
        search: pane.filtering ? pane.filterText : pane.search
        searchBelow: !pane.filtering && App.config.search_below !== "false"
        searchInside: !pane.filtering && App.config.search_inside === "true"
        kind: pane.narrowing ? pane.kind : ""
        changed: pane.narrowing ? pane.changed : ""
        sized: pane.narrowing ? pane.sized : ""
        sizes: pane.host.manager && App.sizes.on ? App.sizes : null
        onFolderChanged: { if (pane.host.manager) App.sizes.moved(); pane.clearSelection(); pane.askScanner(); pane.askDots(); }
        onModelAboutToBeReset: {
            if (pane.keep.length === 0)
                pane.keep = model.pathsOf(pane.selectedRows());
            pane.keepCurrent = list.current >= 0 ? model.pathsOf([list.current])[0] : "";
        }
        onModelReset: { pane.restoreSelection(); pane.askScanner(); }
        // Recent locations (unless recent things aren't kept): a real folder that opened.
        onLoaded: if (model.error === "" && pane.folder.charAt(0) === "/" && App.config.show_recent !== "false") App.fs.noteFolder(pane.folder)
    }
    Component.onCompleted: askScanner()
    /// How this folder is shown (view, sort, sort_reverse, group, zoom_list, zoom_grid): its own
    /// choice with per-folder views on, else the config's (core/views). `revision` keeps it live.
    function viewOf(key) { return App.views.revision >= 0 ? App.views.get(folder, key) : ""; }
    function setView(key, value) { App.views.set(folder, key, value); }
    /// Bigger (1), smaller (-1) or back to the usual size (0): Ctrl+wheel, Ctrl++ / Ctrl+- / Ctrl+0.
    function zoom(step) { list.zoom(step); }
    /// What oysterAV knows about this folder (flagged files, its last scan): asked, not scanned.
    function askScanner() {
        if (App.scan.available && folder.charAt(0) === "/" && !fs.isSlow(folder))
            App.scan.look(folder);
    }
    /// Git state of each repo folder on show (name → clean, changed, ahead, behind, conflict),
    /// from a menu provider's Dots= (GutCheck), only with git_dots on and in the file manager.
    property var gitDots: ({})
    function askDots() {
        gitDots = {};
        if (dotsOn && host.manager && App.menus.hasDots && folder.charAt(0) === "/" && !fs.isSlow(folder))
            App.menus.askDots(folder);
    }
    Connections {
        target: App.menus
        function onDotsReady(folder, dots) { if (folder === pane.folder) pane.gitDots = dots; }
        function onApplied(id, result) { pane.askDots(); }
    }
    readonly property bool dotsOn: App.config.git_dots === "true"
    onDotsOnChanged: askDots()
    // A network folder isn't watched (it would be asked over and over), so after something was
    // done or undone here it is read again.
    Connections {
        target: App.jobs
        function onUndoChanged() { pane.rereadIfUnwatched(); }
        function onFinished(error, folder, note) { pane.rereadIfUnwatched(); }
        // Only the file manager: in a picker the file chosen stays the chosen one.
        function onMade(paths, folder) { if (folder === pane.folder && !pane.listed && pane.host.manager) pane.pickMade(paths); }
    }
    /// What was just pasted, duplicated, unpacked or linked here is picked and brought into view,
    /// now when the list has it already, else when it next reads the folder.
    property bool showKept: false
    function pickMade(paths) {
        keep = paths;
        showKept = true;
        if (model.rowsOf(paths).some(r => r >= 0))
            restoreSelection();
    }
    function rereadIfUnwatched() {
        if (!listed && fs.isSlow(folder))
            model.reload();
    }

    function go(path) {
        const p = fs.resolve(path, folder);
        // A network folder is opened without a look first: the list says if it doesn't answer.
        // Only the file manager looks inside archives: a picker must answer with real files.
        const archive = p.indexOf("archive:") === 0;
        if (archive && !host.manager || !Logic.isList(p) && !fs.isSlow(p) && !fs.isDir(p)) {
            said("“" + path + "” isn't a folder.");
            return;
        }
        const next = p.length > 1 && p.endsWith("/") ? p.slice(0, -1) : p;
        if (next !== folder) {
            backStack = backStack.concat([folder]);
            forwardStack = [];
        }
        folder = next;
        navigated();
        list.forceActiveFocus();
    }
    /// Back one place, or `steps` places at once (the Back button's list).
    function back(steps) {
        const n = Math.min(steps > 0 ? steps : 1, backStack.length), at = backStack.length - n;
        if (n === 0)
            return;
        const p = backStack[at];
        forwardStack = forwardStack.concat([folder], backStack.slice(at + 1).reverse());
        backStack = backStack.slice(0, at);
        folder = p;
        navigated();
    }
    function forward(steps) {
        const n = Math.min(steps > 0 ? steps : 1, forwardStack.length), at = forwardStack.length - n;
        if (n === 0)
            return;
        const p = forwardStack[at];
        backStack = backStack.concat([folder], forwardStack.slice(at + 1).reverse());
        forwardStack = forwardStack.slice(0, at);
        folder = p;
        navigated();
    }
    function up() {
        if (inArchive)
            go(fs.parentOf(folder));
        else if (listed)
            go(fs.home);
        else if (folder !== "/")
            go(fs.parentOf(folder));
    }
    function forceActiveFocus() { list.forceActiveFocus(); }
    /// Into the list, with the first row picked when none is.
    function focusList() {
        list.forceActiveFocus();
        if (selectedRows().length === 0 && model.count > 0) {
            list.setCurrent(0);
            clickRow(0, 0);
        }
    }
    function typeAhead(text) { host.typeAhead(text); }
    /// Space: the one thing picked, shown large (QuickLook.qml).
    function quickLook() {
        if (selectedRows().length === 1 && !selectedItems()[0].isDir)
            look.open();
    }
    /// Picks `row` alone and puts the keyboard's place on it; nothing when there is no such row.
    function pickRow(row) {
        if (row < 0 || row >= model.count)
            return;
        list.setCurrent(row);
        clickRow(row, 0);
    }
    /// Files dropped on the list; `onto` is the folder row they were let go over ("" for none).
    /// In the file manager "none" means this folder, which need not be the one the window works on.
    function dropped(paths, onto, copy, link) { return host.dropped(paths, onto === "" && host.manager ? folder : onto, copy, link); }
    function clearSelection() {
        selected = ({});
        anchorRow = -1;
    }
    function selectAll() {
        if (model.count > 0)
            selected = Logic.rangeSet(0, model.count - 1);
    }
    /// After a reload: the kept paths that are still in this folder are picked again.
    function restoreSelection() {
        const s = {};
        let last = -1;
        const rows = model.rowsOf(keep);
        for (let i = 0; i < rows.length; ++i) {
            // Only this folder's own files (a find below it isn't one of them).
            if (rows[i] >= 0 && (fs.parentOf(keep[i]) === folder || model.get(rows[i]).depth > 0)) {
                s[rows[i]] = true;
                last = rows[i];
            }
        }
        // Mid-load the kept paths may not be in yet: keep them for the next batch.
        if (!model.loading)
            keep = [];
        const show = showKept && last >= 0;
        selected = s;
        anchorRow = last;
        // A new list shows the picked file; the same list kept up to date stays where it was
        // on screen, with the keyboard still on the same file.
        if ((model.fresh || show) && last >= 0)
            list.setCurrent(last);
        if (show)
            showKept = false;
        else if (!model.fresh)
            list.current = keepCurrent !== "" ? model.rowsOf([keepCurrent])[0] : -1;
    }
    function selectedRows() {
        return Object.keys(selected).map(k => parseInt(k)).filter(r => selected[r]).sort((a, b) => a - b);
    }
    function selectedItems() {
        const items = selectedRows().map(r => model.get(r)).filter(i => !!i.name);
        if (items.length === 1)
            items[0].holds = list.holds(items[0]);
        return items;
    }
    /// A click on `row` with `mods` (Ctrl adds, Shift extends).
    function clickRow(row, mods) {
        if ((mods & Qt.ShiftModifier) && anchorRow >= 0) {
            selected = Logic.rangeSet(anchorRow, row);
        } else if (mods & Qt.ControlModifier) {
            const s = Object.assign({}, selected);
            s[row] = !s[row];
            selected = s;
            anchorRow = row;
        } else {
            const s = {};
            s[row] = true;
            selected = s;
            anchorRow = row;
        }
        host.rowClicked(model.get(row));
    }
    /// Middle click: a folder in a tab of its own, where there are tabs.
    function openInTab(row) {
        const item = model.get(row);
        if (host.manager && item.isDir)
            host.openTab(item.path, "");
    }
    /// Double click or Enter on a row.
    function activateRow(row) {
        if (model.get(row).name)
            host.rowActivated(row);
    }

    // The trash says how to empty it, where it shows, not only on the right-click menu.
    Rectangle {
        id: trashBar
        visible: pane.trash && !!pane.host.manager
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: visible ? 44 : 0
        color: Theme.surface
        Txt {
            anchors.left: parent.left
            anchors.leftMargin: Theme.gapOut
            anchors.right: emptyBtn.left
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
            muted: true
            small: true
            text: pane.model.count === 0 ? "The trash is empty." : "Things here can be restored until the trash is emptied."
        }
        Btn {
            id: emptyBtn
            anchors.right: parent.right
            anchors.rightMargin: Theme.gapOut
            anchors.verticalCenter: parent.verticalCenter
            implicitHeight: 30
            text: "Empty trash…"
            iconName: "edit-delete"
            enabled: pane.model.count > 0
            onClicked: pane.host.actions.emptyTrash()
        }
    }
    NarrowBar {
        id: narrowBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: trashBar.bottom
        visible: pane.narrowing
        pane: pane
    }
    // The Starred place follows the stars as they are given and taken.
    Connections {
        target: App.keeps
        function onChanged() { if (pane.folder === "starred:") model.reload(); }
    }
    // View › Folder columns: the folders above this one, to the list's left.
    ParentColumns {
        id: chainColumns
        anchors.left: parent.left
        anchors.top: narrowBar.bottom
        anchors.bottom: filterBar.top
        pane: pane
        active: pane.viewOf("view") === "columns"
    }
    FileList {
        id: list
        anchors.left: chainColumns.visible ? chainColumns.right : parent.left
        anchors.right: parent.right
        anchors.bottom: filterBar.top
        anchors.top: narrowBar.bottom
        dialog: pane
        folderModel: model
        onListFocusChanged: if (listFocus) pane.focused()
    }
    QuickLook { id: look; shown: pane }
    // Dolphin's filter bar: narrows this folder's list as you type; Esc or ✕ closes it.
    Rectangle {
        id: filterBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: pane.filtering ? 44 : 0
        visible: pane.filtering
        color: Theme.surface
        onVisibleChanged: if (visible) filterField.forceActiveFocus()
        Field {
            id: filterField
            anchors.left: parent.left
            anchors.right: closeFilter.left
            anchors.margins: Theme.gap
            anchors.verticalCenter: parent.verticalCenter
            placeholderText: "Filter names (*.jpg works too)"
            Accessible.name: "Filter names"
            text: pane.filterText
            onTextEdited: pane.filterText = text
            Keys.onEscapePressed: pane.toggleFilter()
            Keys.onDownPressed: pane.focusList()
            Keys.onReturnPressed: pane.focusList()
        }
        Btn {
            id: closeFilter
            anchors.right: parent.right
            anchors.rightMargin: Theme.gapOut
            anchors.verticalCenter: parent.verticalCenter
            implicitHeight: 30
            iconName: "window-close"
            ToolTip.text: "Close the filter (Esc)"
            Accessible.name: "Close the filter"
            onClicked: pane.toggleFilter()
        }
    }
}
