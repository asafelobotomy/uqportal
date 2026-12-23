.pragma library
// The dialogs' pure helpers: no Qt calls, so Node tests them (tests/logic/logic.test.mjs).

var UNITS = ["B", "KB", "MB", "GB", "TB"];
var MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

/// A folder's count for the hover preview: "Empty", "1 item", "12 items", "1000+ items".
function countText(n, more) {
    if (n === undefined || n < 0)
        return "";
    return more ? n - 1 + "+ items" : n === 0 ? "Empty" : n === 1 ? "1 item" : n + " items";
}

/// Where the hover preview goes: below and right of the pointer, else above or left, inside the area.
function tipPlace(x, y, w, h, areaW, areaH) {
    var px = x + 14 + w <= areaW - 4 ? x + 14 : x - 10 - w;
    var py = y + 22 + h <= areaH - 4 ? y + 22 : y - 10 - h;
    return { x: Math.max(4, Math.min(px, areaW - w - 4)), y: Math.max(4, Math.min(py, areaH - h - 4)) };
}

/// 1536 → "1.5 KB"; folders show nothing.
function formatSize(bytes, isDir) {
    if (isDir || bytes === undefined || bytes === null || bytes < 0)
        return "";
    var n = bytes, u = 0;
    while (n >= 1000 && u < UNITS.length - 1) {
        n /= 1024;
        u++;
    }
    if (u === 0)
        return n + " B";
    return (n < 10 ? n.toFixed(1) : Math.round(n)) + " " + UNITS[u];
}

function pad(n) {
    return n < 10 ? "0" + n : "" + n;
}

/// A file's time, short: "14:03" today, "Yesterday", "3 Dec" this year, "3 Dec 2025" before.
function formatDate(ms, nowMs) {
    if (!ms)
        return "";
    var d = new Date(ms), now = new Date(nowMs);
    var day = new Date(d.getFullYear(), d.getMonth(), d.getDate()).getTime();
    var today = new Date(now.getFullYear(), now.getMonth(), now.getDate()).getTime();
    if (day === today)
        return pad(d.getHours()) + ":" + pad(d.getMinutes());
    if (today - day === 86400000)
        return "Yesterday";
    var s = d.getDate() + " " + MONTHS[d.getMonth()];
    return d.getFullYear() === now.getFullYear() ? s : s + " " + d.getFullYear();
}

/// The places that are lists, not folders: [label, icon].
var LISTS = {
    "recent:": ["Recent", "document-open-recent"], "recent:folders": ["Recent locations", "folder-open-recent"], "trash:": ["Trash", "user-trash"],
    "changed:today": ["Changed today", "view-calendar-day"], "changed:yesterday": ["Changed yesterday", "view-calendar-day"]
};

/// Whether `path` is one of those lists (Recent, Recent locations, the trash, Changed today or yesterday).
function isList(path) {
    return Object.prototype.hasOwnProperty.call(LISTS, path);
}

/// The path bar's buttons for `path`: [{label, path}], starting at Home when the path is in it.
function crumbs(path, home, net) {
    if (isList(path))
        return [{ label: LISTS[path][0], path: path }];
    if (path.indexOf("archive:") === 0) {
        // The archive's folder, the archive, then the folders in it ("archive:/a/b.zip//x/y").
        var cut = path.indexOf("//", 8);
        var file = cut < 0 ? path.slice(8) : path.slice(8, cut);
        var at = crumbs(file.slice(0, file.lastIndexOf("/")) || "/", home, net);
        var inside = "archive:" + file;
        at.push({ label: file.slice(file.lastIndexOf("/") + 1), path: inside });
        var names = cut < 0 ? [] : path.slice(cut + 2).split("/").filter(function (p) { return p !== ""; });
        for (var n = 0; n < names.length; n++) {
            inside += (n === 0 ? "//" : "/") + names[n];
            at.push({ label: names[n], path: inside });
        }
        return at;
    }
    var out = [];
    var rest = path;
    var base = "";
    var top = net && net.top && (path === net.top || path.indexOf(net.top + "/") === 0) ? net.top : "";
    if (top !== "") {
        // A network folder starts at its own name, not at gvfs's folder for it.
        out.push({ label: net.name, path: top });
        rest = path.slice(top.length);
        base = top;
    } else if (home && (path === home || path.indexOf(home + "/") === 0)) {
        out.push({ label: "Home", path: home });
        rest = path.slice(home.length);
        base = home;
    } else {
        out.push({ label: "/", path: "/" });
    }
    var parts = rest.split("/").filter(function (p) { return p !== ""; });
    for (var i = 0; i < parts.length; i++) {
        base = base + "/" + parts[i];
        out.push({ label: parts[i], path: base });
    }
    return out;
}

/// The longest text every entry of `list` starts with (Tab completion).
function commonPrefix(list) {
    if (!list || list.length === 0)
        return "";
    var p = list[0];
    for (var i = 1; i < list.length && p !== ""; i++)
        while (list[i].indexOf(p) !== 0)
            p = p.slice(0, -1);
    return p;
}

/// The extension a filter's first glob gives ("*.png" → ".png"), or "" for "*" and the like.
function filterExtension(globs) {
    if (!globs || globs.length === 0)
        return "";
    var m = /^\*(\.[A-Za-z0-9_+-]+)$/.exec(globs[0]);
    return m ? m[1] : "";
}

/// The name to save as when the filter changes: the old extension swapped for the filter's, and
/// kept when it is already one the filter matches.
function nameForFilter(name, globs) {
    var ext = filterExtension(globs);
    if (!ext || !name)
        return name;
    var lower = name.toLowerCase();
    for (var i = 0; i < globs.length; i++) {
        var m = /^\*(\.[^*?[\]]+)$/.exec(globs[i]);
        if (m && lower.length > m[1].length && lower.slice(-m[1].length) === m[1].toLowerCase())
            return name;
    }
    var dot = name.lastIndexOf(".");
    var stem = dot > 0 ? name.slice(0, dot) : name;
    return stem + ext;
}

/// The words on the dialog's main button.
function acceptLabel(req) {
    if (req.acceptLabel)
        return req.acceptLabel.replace(/_/g, "");
    if (req.kind === "save")
        return "Save";
    if (req.kind === "savemany")
        return "Save here";
    return req.directory ? "Select folder" : "Open";
}

/// The window's title when the app gives none.
function title(req) {
    if (req.title)
        return req.title;
    if (req.kind === "save")
        return "Save file";
    if (req.kind === "savemany")
        return "Choose where to save";
    if (req.directory)
        return "Choose a folder";
    return req.multiple ? "Open files" : "Open file";
}

/// The text under the title: which app asks.
function subtitle(req) {
    return req.appName ? req.appName + " is asking" : "";
}

/// Whether a typed text is a place to go rather than a name or a search: it starts with "/" or
/// "~".
function isPath(text) {
    return text.length > 0 && (text[0] === "/" || text[0] === "~");
}

/// The answer's choices: [[id, value]] from the dialog's values by id, check boxes as
/// "true"/"false".
function choiceAnswers(choices, values) {
    var out = [];
    for (var i = 0; i < choices.length; i++) {
        var c = choices[i];
        var v = values[c.id];
        if (v === undefined)
            v = c.initial;
        if (c.options.length === 0)
            v = v === true || v === "true" ? "true" : "false";
        out.push([c.id, "" + v]);
    }
    return out;
}

/// The selected rows between `a` and `b` (Shift+click), as a set {row: true}.
function rangeSet(a, b) {
    var s = {};
    var lo = Math.min(a, b), hi = Math.max(a, b);
    for (var i = lo; i <= hi; i++)
        s[i] = true;
    return s;
}

/// The Open with dialog's heading for what is being opened.
function openWithHeading(req) {
    var what = req.filename || "";
    if (!what && req.uri) {
        var parts = req.uri.split("/");
        what = decodeURIComponent(parts[parts.length - 1] || req.uri);
    }
    return what ? "Open “" + what + "” with" : "Open with";
}

/// Apps whose name, id or description holds `query`, names that start with it first.
function filterApps(apps, query) {
    var q = (query || "").trim().toLowerCase();
    if (!q)
        return apps;
    var starts = [], holds = [];
    for (var i = 0; i < apps.length; i++) {
        var a = apps[i], n = (a.name || "").toLowerCase();
        if (n.indexOf(q) === 0)
            starts.push(a);
        else if (n.indexOf(q) >= 0 || (a.id || "").toLowerCase().indexOf(q) >= 0
                 || (a.comment || "").toLowerCase().indexOf(q) >= 0)
            holds.push(a);
    }
    return starts.concat(holds);
}

/// A local path as a file:// URI (each part percent-encoded, "/" kept).
function fileUri(path) {
    return "file://" + path.split("/").map(encodeURIComponent).join("/");
}

/// The local paths among dropped URIs (file:// only, decoded).
function pathsFromUris(uris) {
    var out = [];
    for (var i = 0; i < uris.length; i++) {
        var u = String(uris[i]).trim();
        if (u.indexOf("file://") !== 0)
            continue;
        var rest = u.slice(7);
        var slash = rest.indexOf("/");
        if (slash < 0 || (slash > 0 && rest.slice(0, slash) !== "localhost"))
            continue;
        try {
            out.push(decodeURIComponent(rest.slice(slash)));
        } catch (e) {
        }
    }
    return out;
}

/// A name clash, in words: {heading, here, coming, hint}. `c` is Jobs.conflict (times in ms).
function conflictText(c, nowMs) {
    function line(size, ms) {
        var parts = [];
        var s = formatSize(size, size < 0);
        if (s !== "")
            parts.push(s);
        var d = formatDate(ms, nowMs);
        if (d !== "")
            parts.push("changed " + (d === "Yesterday" ? "yesterday" : d));
        return parts.join(", ");
    }
    var hint = "";
    if (c.sourceTime && c.targetTime && c.sourceTime !== c.targetTime)
        hint = c.sourceTime > c.targetTime ? "The one coming in is newer." : "The one here is newer.";
    return {
        heading: "“" + c.name + "” is already here",
        here: line(c.targetSize, c.targetTime),
        coming: line(c.sourceSize, c.sourceTime),
        hint: hint,
        // Replace says where the old one goes, so it never reads as a loss.
        replaceNote: (c.merge ? "Merge puts what is coming into the folder that is here. " : "")
            + "Replace moves the " + (c.dir ? "folder" : "file") + " that is here to the trash."
    };
}

/// "2 more copies waiting" under a running job, or "".
function waitingText(n) {
    return n <= 0 ? "" : n === 1 ? "1 more waiting" : n + " more waiting";
}

/// The one type all of `rows` ([{mime}]) share, which "Open with" goes by; "" when they differ
/// or nothing is selected.
function sharedMime(rows) {
    if (rows.length === 0 || !rows[0].mime)
        return "";
    return rows.every(r => r.mime === rows[0].mime) ? rows[0].mime : "";
}

/// What a new archive of `rows` is called, without its ending: one thing gives its own name
/// (a file's without its last ending), several give "Archive". "" for nothing.
function archiveBase(rows) {
    if (rows.length === 0)
        return "";
    if (rows.length > 1)
        return "Archive";
    const name = rows[0].name;
    const dot = name.lastIndexOf(".");
    return rows[0].isDir || dot <= 0 ? name : name.slice(0, dot);
}

/// Whether Enter on an archive shows what is in it here: no app opens it, or uQportal's own
/// archive entry is the default. `apps` is App.opener.appsFor(its type).
function browsesArchive(apps) {
    return apps.length === 0 || apps[0].id.replace(/\.desktop$/, "") === "io.github.asafelobotomy.uqportal.archives";
}

/// The archive file an address in one is in: "archive:/a/b.zip//x" is "/a/b.zip".
function archiveOf(address) {
    var a = address.slice(8);
    var cut = a.indexOf("//");
    return cut < 0 ? a : a.slice(0, cut);
}

/// An archive's name without its ending, for the folder it is taken out into:
/// "archive:/a/photos.tar.gz" is "photos".
function archiveStem(address) {
    var name = address.slice(address.lastIndexOf("/") + 1);
    var m = /\.(tar\.[a-z0-9]+|t[gbx]z2?|tzst|[a-z0-9]+)$/i.exec(name);
    return m && m.index > 0 ? name.slice(0, m.index) : name;
}

/// What a tab (and the window) is called for `folder`. `net` is {top, name} for a folder on
/// the network (App.network.placeFor).
function tabTitle(folder, home, net) {
    if (net && net.top === folder)
        return net.name;
    if (isList(folder))
        return LISTS[folder][0];
    if (folder === home)
        return "Home";
    if (folder === "/" || folder === "")
        return "Computer";
    return folder.slice(folder.lastIndexOf("/") + 1);
}

/// The icon of a tab showing `folder`: the same one the side list gives that place.
function tabIcon(folder, home, net) {
    if (net && net.top !== undefined)
        return "folder-network";
    if (isList(folder))
        return LISTS[folder][1];
    if (folder === home)
        return "user-home";
    if (folder === "/" || folder === "")
        return "drive-harddisk";
    if (/^\/run\/media\/[^/]+\/[^/]+$/.test(folder) || /^\/media\/[^/]+$/.test(folder))
        return "drive-removable-media";
    return "folder";
}

/// Properties' Size line from a count {bytes, files, folders, whole, done}: "Counting…" until it
/// is done, a plain size for one file, else the size and what it is made of.
function totalText(total, oneFile) {
    if (!total || !total.done)
        return "Counting…";
    var size = formatSize(total.bytes, false) + (total.whole ? "" : " or more");
    if (oneFile)
        return total.bytes >= 1000 ? size + " (" + total.bytes + " bytes)" : size;
    var parts = [total.files === 1 ? "1 file" : total.files + " files"];
    if (total.folders > 0)
        parts.push(total.folders === 1 ? "1 folder" : total.folders + " folders");
    return size + " in " + parts.join(" and ");
}

/// A date in full: "4 Dec 2026, 14:05".
function formatFullDate(ms) {
    var d = new Date(ms);
    return d.getDate() + " " + MONTHS[d.getMonth()] + " " + d.getFullYear() + ", " + pad(d.getHours()) + ":" + pad(d.getMinutes());
}

/// What the trash's delete question says for `names` (the things picked).
function eraseText(names) {
    var what = names.length === 1 ? "“" + names[0] + "”" : names.length + " items";
    return what + " will be deleted for good. This can't be undone.";
}

/// What the question before moving `names` to the trash says (the confirm_trash setting).
function trashText(names) {
    var what = names.length === 1 ? "“" + names[0] + "”" : names.length + " items";
    return what + " will go to the trash. You can restore " + (names.length === 1 ? "it" : "them") + " from there.";
}

/// Quick look's line under the name: the parts that are known, with dots between.
function lookLine(type, size, modified) {
    return [type, size, modified ? "Modified " + modified : ""].filter(function (s) { return !!s; }).join(" · ");
}

/// The status line: how many items the folder shows, or what is selected (with its size when
/// only files are; a folder's size isn't known without counting it).
function statusText(count, picked, loading) {
    if (picked.length === 0) {
        if (count === 0)
            return loading ? "Loading…" : "No items";
        return count === 1 ? "1 item" : count + " items";
    }
    var bytes = 0, dirs = false;
    for (var i = 0; i < picked.length; i++) {
        dirs = dirs || picked[i].isDir;
        bytes += picked[i].size > 0 ? picked[i].size : 0;
    }
    var what = picked.length === 1 ? "“" + picked[0].name + "” selected" : picked.length + " of " + count + " selected";
    return dirs ? what : what + ", " + formatSize(bytes, false);
}

/// What a flagged file's row says: oysterAV's name for the threat, or that it is inside.
function flaggedText(threat) {
    if (threat === "something inside")
        return "oysterAV flagged something inside";
    return threat === "a threat" ? "Flagged by oysterAV" : "Flagged by oysterAV: " + threat;
}

/// The status bar's words on how many files oysterAV flagged here ("" for none).
function flaggedCount(n) {
    return n <= 0 ? "" : n === 1 ? "1 file flagged by oysterAV" : n + " files flagged by oysterAV";
}

/// A path with the home folder written "~", for places where room is short.
function tilde(path, home) {
    if (home && path === home)
        return "~";
    return home && path.indexOf(home + "/") === 0 ? "~" + path.slice(home.length) : path;
}

/// The new names for a rename of several things at once. `opts.mode` "replace" swaps
/// `opts.find` for `opts.replace` in each name; "number" names them after `opts.pattern`, where
/// a run of # is the number (as many digits as there are #, counted from `opts.start`) and each
/// keeps its ending (".jpg"). `taken` are the names already in the folder.
/// → [{from, to, problem}], problem "" when that one is fine.
function renamePlan(names, opts, taken) {
    const here = {};
    for (const t of taken)
        here[t] = true;
    const start = Math.max(0, parseInt(opts.start) || 0);
    const plan = names.map((from, i) => {
        let to = from;
        if (opts.mode === "replace") {
            if (opts.find)
                to = from.split(opts.find).join(opts.replace || "");
        } else {
            const dot = from.lastIndexOf(".");
            const ending = dot > 0 ? from.slice(dot) : "";
            const n = String(start + i);
            const pattern = (opts.pattern || "").trim();
            const run = pattern.match(/#+/);
            to = (run ? pattern.replace(run[0], n.padStart(run[0].length, "0")) : pattern + " " + n).trim() + ending;
            if (pattern === "")
                to = from;
        }
        return { from: from, to: to, problem: "" };
    });
    const seen = {};
    for (const p of plan) {
        if (p.to === "" || p.to === "." || p.to === ".." || p.to.indexOf("/") >= 0)
            p.problem = "not a name";
        else if (seen[p.to])
            p.problem = "twice";
        else if (p.to !== p.from && here[p.to])
            p.problem = "already here";
        seen[p.to] = true;
    }
    return plan;
}

/// What stands in the way of a rename plan ("" when nothing does), and whether it changes anything.
function renameProblem(plan) {
    const bad = plan.filter(p => p.problem !== "");
    if (bad.length === 0)
        return plan.some(p => p.to !== p.from) ? "" : "Nothing would change yet.";
    const first = bad[0];
    if (first.problem === "twice")
        return "Two of them would be called “" + first.to + "”.";
    if (first.problem === "already here")
        return "“" + first.to + "” is already here.";
    return "“" + first.from + "” would be left without a name.";
}

/// What a search's find says beside its name: where it is ("in Reports/2025"), the line found
/// inside it in quotes, or both.
function findText(where, line) {
    const parts = [];
    if (where)
        parts.push("in " + where);
    if (line)
        parts.push("“" + line + "”");
    return parts.join(" · ");
}

/// Select matching…: the rows (0..count-1) whose name fits `pattern`, as {row: true}. With * or ?
/// a pattern for the whole name, any case; otherwise any name holding the text.
function matchingRows(pattern, count, nameOf) {
    var p = String(pattern || "").trim(), s = {}, re = null;
    if (p === "")
        return s;
    if (/[*?]/.test(p))
        re = new RegExp("^" + p.replace(/[.+^${}()|[\]\\]/g, "\\$&").replace(/\*/g, ".*").replace(/\?/g, ".") + "$", "i");
    for (var r = 0; r < count; r++) {
        var n = String(nameOf(r));
        if (re ? re.test(n) : n.toLowerCase().indexOf(p.toLowerCase()) >= 0)
            s[r] = true;
    }
    return s;
}
