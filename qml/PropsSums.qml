import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Properties › Checksums: MD5, SHA-1, SHA-256 and SHA-512 of a file, worked out on another
// thread when the page opens, each with a copy button. Paste a checksum from a download page
// to see whether one of them matches.
ColumnLayout {
    id: page
    required property string path
    readonly property var sums: App.props.sums
    readonly property bool ready: sums.path === path && !!sums.done
    readonly property string match: {
        const t = compare.text.trim().toLowerCase();
        if (t === "" || !ready)
            return "";
        for (const k of ["md5", "sha1", "sha256", "sha512"])
            if (sums[k] === t)
                return k;
        return "none";
    }
    readonly property var names: ({ md5: "MD5", sha1: "SHA-1", sha256: "SHA-256", sha512: "SHA-512" })
    spacing: Theme.gap
    Component.onCompleted: if (App.props.sums.path !== path) App.props.sum(path)

    Txt {
        visible: !page.ready
        text: "Working them out…"
        muted: true
    }
    Txt {
        Layout.fillWidth: true
        visible: page.ready && !!page.sums.error
        text: page.sums.error || ""
        color: Theme.error
        wrapMode: Text.Wrap
    }
    Repeater {
        model: page.ready && !page.sums.error ? ["md5", "sha1", "sha256", "sha512"] : []
        delegate: RowLayout {
            required property string modelData
            Layout.fillWidth: true
            spacing: Theme.gap
            Txt {
                Layout.preferredWidth: 70
                Layout.alignment: Qt.AlignTop
                text: page.names[parent.modelData]
                muted: true
                font.weight: page.match === parent.modelData ? Font.DemiBold : Font.Normal
            }
            Txt {
                Layout.fillWidth: true
                text: page.sums[parent.modelData]
                font.family: Theme.fontMono
                small: true
                wrapMode: Text.WrapAnywhere
                color: page.match === parent.modelData ? Theme.accent : Theme.text
                Accessible.name: page.names[parent.modelData] + ": " + text
            }
            UqCopy {
                Layout.alignment: Qt.AlignTop
                copyText: page.sums[parent.modelData]
                Accessible.name: "Copy the " + page.names[parent.modelData]
            }
        }
    }
    Field {
        id: compare
        Layout.fillWidth: true
        enabled: page.ready && !page.sums.error
        placeholderText: "Paste a checksum to compare"
        Accessible.name: "Checksum to compare"
    }
    Txt {
        Layout.fillWidth: true
        visible: page.match !== ""
        text: page.match === "none" ? "It doesn't match any of these." : "It matches the " + page.names[page.match] + "."
        color: page.match === "none" ? Theme.error : Theme.accent
        wrapMode: Text.Wrap
    }
}
