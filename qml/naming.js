.pragma library
// New names for a rename of several things at once (RenamePopup.qml), and the search row's
// choices. Pure, so Node tests it (tests/logic/naming.test.mjs).

/// The ways to rename several things: [mode, button].
var WAYS = [["replace", "Replace text"], ["number", "Number them"], ["case", "Change case"], ["add", "Add text"], ["date", "Add date"]];
var CASES = [["lower", "lower case"], ["upper", "UPPER CASE"], ["title", "Each Word"], ["first", "First letter"]];

/// [value, label] for the search row's three choices (FolderModel's kind, changed, sized).
var KINDS = [["", "Any kind"], ["folder", "Folders"], ["document", "Documents"], ["picture", "Pictures"], ["music", "Music"], ["video", "Videos"], ["archive", "Archives"]];
var WHENS = [["", "Any time"], ["today", "Today"], ["week", "This week"], ["month", "This month"], ["year", "This year"]];
var SIZES = [["", "Any size"], ["small", "Under 1 MB"], ["medium", "1 to 100 MB"], ["large", "100 MB to 1 GB"], ["huge", "Over 1 GB"]];

/// A name as [stem, ending]: "a.tar.gz" keeps ".tar.gz", a dot file is all stem.
function split(name) {
    var m = /^(.+?)((?:\.tar)?\.[^.\s]{1,10})$/.exec(name);
    return m ? [m[1], m[2]] : [name, ""];
}

function recase(stem, how) {
    if (how === "upper")
        return stem.toUpperCase();
    if (how === "lower")
        return stem.toLowerCase();
    if (how === "first")
        return stem.charAt(0).toUpperCase() + stem.slice(1).toLowerCase();
    return stem.toLowerCase().replace(/(^|[\s_\-.(])(\S)/g, function (m, gap, c) { return gap + c.toUpperCase(); });
}

/// 2026-12-23 for a time in ms (the day it is here, not in UTC).
function dayOf(ms) {
    var d = new Date(ms);
    function two(n) { return n < 10 ? "0" + n : "" + n; }
    return d.getFullYear() + "-" + two(d.getMonth() + 1) + "-" + two(d.getDate());
}

/// The new names. `opts.mode`: "replace" swaps `opts.find` for `opts.replace` in each name;
/// "number" names them after `opts.pattern`, where a run of # is the number (as many digits as
/// there are #, counted from `opts.start`); "case" changes the letters (`opts.how`: lower, upper,
/// title, first); "add" puts `opts.text` before or after the name (`opts.after`); "date" does
/// that with the day each was last changed (`opts.dates`, ms, one per name). All but "replace"
/// leave the ending (".jpg") as it is. `taken` are the names already in the folder.
/// → [{from, to, problem}], problem "" when the name can be given, else "not a name", "twice"
/// or "already here".
function renamePlan(names, opts, taken) {
    var here = {};
    taken.forEach(function (t) { here[t] = true; });
    var start = Math.max(0, parseInt(opts.start) || 0);
    var plan = names.map(function (from, i) {
        var to = from, parts = split(from), stem = parts[0], ending = parts[1];
        if (opts.mode === "replace") {
            if (opts.find)
                to = from.split(opts.find).join(opts.replace || "");
        } else if (opts.mode === "number") {
            var dot = from.lastIndexOf(".");
            var end = dot > 0 ? from.slice(dot) : "";
            var n = String(start + i);
            var pattern = (opts.pattern || "").trim();
            var run = pattern.match(/#+/);
            to = (run ? pattern.replace(run[0], n.padStart(run[0].length, "0")) : pattern + " " + n).trim() + end;
            if (pattern === "")
                to = from;
        } else if (opts.mode === "case") {
            to = recase(stem, opts.how || "lower") + ending;
        } else if (opts.mode === "add" || opts.mode === "date") {
            var text = opts.mode === "date" ? (opts.dates && opts.dates[i] > 0 ? dayOf(opts.dates[i]) : "") : (opts.text || "");
            var gap = opts.mode === "date" && text !== "" ? " " : "";
            to = opts.after ? stem + gap + text + ending : text + gap + from;
        }
        return { from: from, to: to, problem: "" };
    });
    var seen = {};
    plan.forEach(function (p) {
        if (p.to === "" || p.to === "." || p.to === ".." || p.to.indexOf("/") >= 0)
            p.problem = "not a name";
        else if (seen[p.to])
            p.problem = "twice";
        else if (p.to !== p.from && here[p.to])
            p.problem = "already here";
        seen[p.to] = true;
    });
    return plan;
}

/// Why a plan can't be done yet, as a sentence, or "".
function renameProblem(plan) {
    var bad = plan.filter(function (p) { return p.problem !== ""; });
    if (bad.length === 0)
        return plan.some(function (p) { return p.to !== p.from; }) ? "" : "Nothing would change yet.";
    var first = bad[0];
    if (first.problem === "twice")
        return "Two of them would be called “" + first.to + "”.";
    if (first.problem === "already here")
        return "“" + first.to + "” is already here.";
    return "“" + first.from + "” would be left without a name.";
}

/// Where `value` is in one of the choice lists above (0 when it isn't).
function indexOf(list, value) {
    for (var i = 0; i < list.length; i++)
        if (list[i][0] === value)
            return i;
    return 0;
}
