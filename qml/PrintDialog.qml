import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal
import "logic.js" as Logic

// An app prints: the printer (or a file), how many copies, which pages, the paper, two-sided and
// colour, for what the printer offers. Print or Cancel. The answer is ctl.accept([choice]), the
// choice as printsettings.h's toMap.
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req
    readonly property var start: req.choice
    readonly property string toFile: "Print to File"
    readonly property var printerList: (req.printers || []).concat([{ name: toFile, label: "Print to a file", location: "",
                                                                       duplex: false, color: true, media: [] }])
    readonly property var printer: printerList[printerBox.currentIndex] || printerList[printerList.length - 1]
    readonly property bool fileOut: printer.name === toFile
    readonly property var paperList: (req.papers || []).filter(p => printer.media.length === 0 || printer.media.indexOf(p.pwg) >= 0
                                                                     || p.name === start.paper)
    readonly property var pageKinds: [{ id: "all", label: "All pages" }]
        .concat(req.hasCurrentPage ? [{ id: "current", label: "Current page" }] : [])
        .concat(req.hasSelection ? [{ id: "selection", label: "Selection" }] : [])
        .concat([{ id: "ranges", label: "Pages" }])
    readonly property string pageKind: pageKinds[pagesBox.currentIndex].id
    readonly property bool rangesOk: pageKind !== "ranges" || /^\s*\d+\s*(-\s*\d*\s*)?(,\s*\d+\s*(-\s*\d*\s*)?)*$/.test(ranges.text)
    // The file is typed as a plain path ("~/" works); the app is handed its file:// address.
    readonly property string filePath: App.fs.resolve(file.text.trim(), App.fs.home)
    readonly property string fileProblem: !fileOut ? ""
        : filePath === "" || filePath.endsWith("/") ? "Type a file name."
        : App.fs.isDir(filePath) ? "That's a folder. Type a file name."
        : !App.fs.isWritableDir(App.fs.parentOf(filePath)) ? "Can't write in " + App.fs.parentOf(filePath) + "."
        : ""
    readonly property bool fileOk: fileProblem === ""
    readonly property bool replaces: fileOut && fileOk && App.fs.exists(filePath)

    title: req.title ? "Print “" + req.title + "”" : "Print"
    width: 520
    height: Math.max(420, column.implicitHeight + 2 * Theme.gapOut)
    minimumWidth: 440
    minimumHeight: 380
    color: Theme.bg
    flags: Qt.Dialog
    modality: Qt.ApplicationModal

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.button: Theme.surface
    palette.buttonText: Theme.text
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText

    function indexOf(list, key, value) {
        return Math.max(0, list.findIndex(x => x[key] === value));
    }

    function choice() {
        return {
            printer: printer.name,
            copies: copies.value,
            collate: collate.checked,
            reverse: reverse.checked,
            pages: pageKind,
            ranges: ranges.text,
            pageSet: ["all", "odd", "even"][pageSet.currentIndex],
            numberUp: [1, 2, 4, 6, 9, 16][numberUp.currentIndex],
            paper: (paperList[paperBox.currentIndex] || { name: start.paper }).name,
            landscape: orientation.currentIndex === 1,
            duplex: printer.duplex ? ["simplex", "vertical", "horizontal"][duplex.currentIndex] : "simplex",
            color: printer.color && colour.checked,
            outputUri: fileOut ? Logic.fileUri(filePath) : "",
            outputFormat: req.formats[format.currentIndex]
        };
    }

    function send() {
        if (rangesOk && fileOk)
            ctl.accept([choice()]);
    }

    /// `path` with the home folder written as "~".
    function shortPath(path) {
        return path.startsWith(App.fs.home + "/") ? "~" + path.slice(App.fs.home.length) : path;
    }
    function fileFor(uri, format) {
        return uri.replace(/\.(pdf|ps|svg)$/, "") + "." + format;
    }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: win.ctl.cancel() }

    component Key: Txt { Layout.alignment: Qt.AlignRight | Qt.AlignVCenter; muted: true }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap
        // A closed menu leaves Return to the window: it prints.
        Keys.onReturnPressed: win.send()
        Keys.onEnterPressed: win.send()

        Txt {
            Layout.fillWidth: true
            text: win.title
            elide: Text.ElideRight
            font.pointSize: Theme.headingSize * 0.8
            font.weight: Font.DemiBold
        }
        Txt {
            Layout.fillWidth: true
            visible: !!win.req.appName
            text: (win.req.appName || "") + " is printing."
            muted: true
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Theme.gap
            rowSpacing: Theme.gapIn

            Key { text: "Printer" }
            UqCombo {
                id: printerBox
                Layout.fillWidth: true
                model: win.printerList.map(p => p.location ? p.label + " (" + p.location + ")" : p.label)
                currentIndex: win.indexOf(win.printerList, "name", win.start.printer)
                font.family: Theme.fontUi
                Accessible.name: "Printer"
            }

            Key { text: "File"; visible: win.fileOut }
            Field {
                id: file
                Layout.fillWidth: true
                visible: win.fileOut
                text: win.shortPath(Logic.pathsFromUris([win.start.outputUri || win.req.fileUri])[0] || "")
                Accessible.name: "File"
            }
            Item { width: 1; height: 1; visible: fileNote.visible }
            Txt {
                id: fileNote
                Layout.fillWidth: true
                visible: win.fileOut && (!win.fileOk || win.replaces)
                text: win.fileOk ? "There is a file of that name already. Printing replaces it." : win.fileProblem
                color: win.fileOk ? Theme.textMuted : Theme.error
                wrapMode: Text.Wrap
                small: true
            }
            Key { text: "Format"; visible: win.fileOut && win.req.formats.length > 1 }
            UqCombo {
                id: format
                Layout.fillWidth: true
                visible: win.fileOut && win.req.formats.length > 1
                model: win.req.formats.map(f => ({ pdf: "PDF", ps: "PostScript", svg: "SVG" })[f])
                currentIndex: Math.max(0, win.req.formats.indexOf(win.start.outputFormat))
                font.family: Theme.fontUi
                onActivated: i => file.text = win.fileFor(file.text, win.req.formats[i])
                Accessible.name: "Format"
            }

            Key { text: "Copies" }
            RowLayout {
                spacing: Theme.gap
                SpinBox {
                    id: copies
                    from: 1
                    to: 999
                    value: win.start.copies
                    editable: true
                    font.family: Theme.fontUi
                    Accessible.name: "Copies"
                }
                CheckBox { id: collate; text: "Collate"; checked: win.start.collate; enabled: copies.value > 1; font.family: Theme.fontUi }
                CheckBox { id: reverse; text: "Last page first"; checked: win.start.reverse; font.family: Theme.fontUi }
            }

            Key { text: "Pages" }
            RowLayout {
                spacing: Theme.gap
                UqCombo {
                    id: pagesBox
                    model: win.pageKinds.map(k => k.label)
                    currentIndex: win.indexOf(win.pageKinds, "id", win.start.pages)
                    font.family: Theme.fontUi
                    Accessible.name: "Pages"
                }
                Field {
                    id: ranges
                    Layout.fillWidth: true
                    visible: win.pageKind === "ranges"
                    text: win.start.ranges
                    placeholderText: "1-3, 5"
                    color: win.rangesOk ? Theme.text : Theme.error
                    Accessible.name: "Page ranges"
                }
            }

            Key { text: "Only print" }
            UqCombo {
                id: pageSet
                Layout.fillWidth: true
                model: ["All sheets", "Odd pages", "Even pages"]
                currentIndex: Math.max(0, ["all", "odd", "even"].indexOf(win.start.pageSet))
                font.family: Theme.fontUi
                Accessible.name: "Only print"
            }

            Key { text: "Pages per sheet" }
            UqCombo {
                id: numberUp
                Layout.fillWidth: true
                model: ["1", "2", "4", "6", "9", "16"]
                currentIndex: Math.max(0, [1, 2, 4, 6, 9, 16].indexOf(win.start.numberUp))
                font.family: Theme.fontUi
                Accessible.name: "Pages per sheet"
            }

            Key { text: "Paper" }
            UqCombo {
                id: paperBox
                Layout.fillWidth: true
                model: win.paperList.map(p => p.display)
                currentIndex: win.indexOf(win.paperList, "name", win.start.paper)
                font.family: Theme.fontUi
                Accessible.name: "Paper"
            }

            Key { text: "Orientation" }
            UqCombo {
                id: orientation
                Layout.fillWidth: true
                model: ["Portrait", "Landscape"]
                currentIndex: win.start.landscape ? 1 : 0
                font.family: Theme.fontUi
                Accessible.name: "Orientation"
            }

            Key { text: "Two-sided"; visible: win.printer.duplex }
            UqCombo {
                id: duplex
                Layout.fillWidth: true
                visible: win.printer.duplex
                model: ["One side", "Flip on long edge", "Flip on short edge"]
                currentIndex: Math.max(0, ["simplex", "vertical", "horizontal"].indexOf(win.start.duplex))
                font.family: Theme.fontUi
                Accessible.name: "Two-sided"
            }

            Item { width: 1; height: 1; visible: win.printer.color && !win.fileOut }
            CheckBox {
                id: colour
                visible: win.printer.color && !win.fileOut
                text: "Colour"
                checked: win.start.color
                font.family: Theme.fontUi
            }
        }

        Txt {
            Layout.fillWidth: true
            visible: (win.req.printers || []).length === 0
            text: "No printers are set up, so this can only print to a file."
            wrapMode: Text.Wrap
            muted: true
            small: true
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: win.ctl.cancel() }
            Btn {
                primary: true
                text: (win.req.acceptLabel || "Print").replace("_", "")
                enabled: win.rangesOk && win.fileOk
                focus: true
                onClicked: win.send()
                Keys.onReturnPressed: win.send()
                Keys.onEnterPressed: win.send()
            }
        }
    }
}
