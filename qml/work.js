.pragma library
// Words for work in progress and for where a drag lands: how fast a copy goes and how long it
// still needs, what a drop would do, the names of pasted pictures and text. Pure, so Node tests
// it (tests/logic/work.test.mjs).

var UNITS = ["B", "KB", "MB", "GB", "TB"];

/// 3400000 → "3.2 MB/s"; "" while the pace isn't known.
function rateText(bytesPerSecond) {
    if (!(bytesPerSecond > 0))
        return "";
    var n = bytesPerSecond, u = 0;
    while (n >= 1000 && u < UNITS.length - 1) {
        n /= 1024;
        u++;
    }
    return (u === 0 ? Math.round(n) : n < 10 ? n.toFixed(1) : Math.round(n)) + " " + UNITS[u] + "/s";
}

/// 95 → "about 2 minutes left"; "" while not known. Rounded the way a person would say it.
function leftText(seconds) {
    if (seconds === undefined || seconds === null || seconds < 0)
        return "";
    if (seconds < 5)
        return "a few seconds left";
    if (seconds < 55)
        return "about " + Math.round(seconds / 5) * 5 + " seconds left";
    var minutes = Math.round(seconds / 60);
    if (minutes < 55)
        return minutes === 1 ? "about a minute left" : "about " + minutes + " minutes left";
    var hours = Math.round(seconds / 360) / 10;
    return hours === 1 ? "about an hour left" : "about " + hours + " hours left";
}

/// The job bar's small print: "3.2 MB/s · about 2 minutes left", or "Paused".
function paceText(rate, seconds, paused) {
    if (paused)
        return "Paused";
    return [rateText(rate), leftText(seconds)].filter(function (s) { return s !== ""; }).join(" · ");
}

/// What letting go of a drag does: "move", "copy", "link" or "ask" (the menu).
/// `button` right always asks; Ctrl+Shift links, Ctrl copies, Shift moves; with no key held it is
/// a move within one drive and a copy across drives, as before.
function dropAction(rightButton, ctrl, shift, sameDrive) {
    if (rightButton)
        return "ask";
    if (ctrl && shift)
        return "link";
    if (ctrl)
        return "copy";
    if (shift)
        return "move";
    return sameDrive ? "move" : "copy";
}

/// The name a pasted picture or text gets.
function pastedName(kind) {
    return kind === "picture" ? "Pasted picture.png" : "Pasted text.txt";
}

/// The places Back (or Forward) can go, nearest first, for its menu: [{label, path, steps}].
/// `stack` is oldest first, as Pane keeps it. At most `max`.
function historyList(stack, home, max) {
    var out = [];
    for (var i = stack.length - 1; i >= 0 && out.length < (max || 12); i--) {
        var p = stack[i];
        var label = p === home ? "Home" : p === "/" ? "/" : p === "trash:" ? "Trash" : p.indexOf("recent:") === 0 ? "Recent"
            : p.replace(/\/+$/, "").split("/").pop();
        out.push({ label: label, path: p, steps: stack.length - i });
    }
    return out;
}
