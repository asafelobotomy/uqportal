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

/// The view menu's and Settings' choices: [value, words].
var SORTS = [["name", "Name"], ["modified", "Newest first"], ["size", "Largest first"], ["type", "Type"],
    ["created", "Newest made first"], ["ending", "Ending (.jpg, .pdf)"]];
var GROUPS = [["none", "Nothing"], ["date", "Date"], ["type", "Type"], ["size", "Size"], ["name", "First letter"]];
var STARTS = [["last", "Where the app was last"], ["home", "My home folder"]];
var FOLDER_SIZES = [["off", "Off (number of items)"], ["1", "1 level deep"], ["3", "3 levels deep"], ["5", "5 levels deep"],
    ["10", "10 levels deep"], ["all", "Everything"]];

/// The three views as icons (ViewIcons.qml): `now` is the one in effect, `choose(value)` picks one.
function viewIcons(now, choose) {
    return [["list", "List", "Ctrl+1"], ["grid", "Grid", "Ctrl+2"], ["columns", "Folder columns", "Ctrl+3"]].map(function (v) {
        return { icon: v[0], name: v[1], keys: v[2], on: v[0] === now, act: function () { choose(v[0]); } };
    });
}

/// The words for `value` in one of the lists above ("" when it isn't there).
function wordsFor(choices, value) {
    for (var i = 0; i < choices.length; i++)
        if (choices[i][0] === value)
            return choices[i][1];
    return "";
}

/// What a folder holds, from App.sizes.of(): `sized` is the size in words. "4.2 GB+" when some of
/// it was too deep to count, "" when it isn't known (yet).
function holds(sum, sized) {
    return !sum || !sum.known ? "" : sized + (sum.whole ? "" : "+");
}
