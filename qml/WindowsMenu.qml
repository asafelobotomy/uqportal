import QtQuick
import UqPortal

// uQexec's submenu (winapps.h): for a Windows program, install it, run it once or inside an
// installed app, add it to the app menu; for a Wine prefix, open its C: drive and its Windows
// tools. Filled by FileActions.fillOpens(); hidden while empty, as every AppsMenu.
AppsMenu {
    id: sub
    required property var acts
    /// The one of a window's menus that says what a quick command did.
    property bool reports: false
    title: "uQexec"
    onPicked: e => {
        if (e.go)
            sub.acts.pane.go(e.go);
        else
            sub.acts.report(App.windows.run(e));
    }

    Connections {
        target: App.windows
        enabled: sub.reports
        function onFinished(error, note) {
            if (error !== "")
                sub.acts.report(error);
            else if (sub.acts.host.say)
                sub.acts.host.say(note);
        }
    }
}
