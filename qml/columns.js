.pragma library
// The list's columns after the name: which there are, which fit, and what each says. Pure, so
// Node tests it (tests/logic/columns.test.mjs). Zoom steps for the list and the grid are here too.

/// Every column the list can show after the name, in order: key, heading, usual width, sort key.
var ALL = [
    { key: "type", label: "Type", width: 150, sort: "type" },
    { key: "size", label: "Size", width: 80, sort: "size", right: true },
    { key: "modified", label: "Modified", width: 96, sort: "modified", right: true },
    { key: "created", label: "Created", width: 96, sort: "created", right: true },
    { key: "owner", label: "Owner", width: 90, sort: "" },
    { key: "perms", label: "Permissions", width: 96, sort: "", mono: true }
];
var USUAL = "type,size,modified";

/// Row height and icon size of the list, cell width, height and thumbnail of the grid, per zoom step 0-4.
var LIST_ROW = [28, 34, 44, 56, 72];
var LIST_ICON = [16, 22, 32, 44, 60];
var GRID_CELL = [84, 116, 148, 196, 260];
var GRID_THUMB = [56, 88, 120, 164, 224];

/// What the Size column says: a file's size (given ready as `sized`), a folder's number of things.
function sizeCell(sized, isDir, count) {
    if (!isDir)
        return sized;
    if (count === undefined || count === null || count < 0)
        return "";
    return count >= 10000 ? "10,000+ items" : count === 1 ? "1 item" : count + " items";
}

/// What the Type column says: a link says so, a broken one says that instead.
function typeCell(type, isLink, broken) {
    if (broken)
        return "Broken link";
    if (!isLink)
        return type;
    return type === "" ? "Link" : "Link to " + type.charAt(0).toLowerCase() + type.slice(1);
}

function zoomStep(value) {
    var z = parseInt(value, 10);
    return isNaN(z) ? 1 : Math.max(0, Math.min(4, z));
}

/// The columns to show: the chosen ones (a "type,size" list) in their usual order, each with its
/// width (kept widths over the usual), dropping from the right until the name keeps `minName`.
function fitting(chosen, widths, total, minName) {
    var keys = String(chosen || "").split(",");
    var out = [];
    for (var i = 0; i < ALL.length; i++)
        if (keys.indexOf(ALL[i].key) >= 0) {
            var c = Object.assign({}, ALL[i]);
            var w = widths && widths[c.key];
            c.width = w >= 40 && w <= 600 ? w : c.width;
            out.push(c);
        }
    var used = function () { return out.reduce(function (s, c) { return s + c.width + 8; }, 0); };
    while (out.length > 0 && total - used() < minName)
        out.pop();
    return out;
}

/// `chosen` with `key` turned on or off, in the usual order.
function toggled(chosen, key) {
    var keys = String(chosen || "").split(",").filter(function (k) { return k !== "" && k !== "none"; });
    var at = keys.indexOf(key);
    if (at >= 0)
        keys.splice(at, 1);
    else
        keys.push(key);
    var out = ALL.map(function (c) { return c.key; }).filter(function (k) { return keys.indexOf(k) >= 0; }).join(",");
    return out === "" ? "none" : out;
}

/// Folder columns (View › Folder columns): the folders above `folder` to show to its left, top
/// first. From home when the folder is in it, else from /. None for a list place, an archive or
/// a network address (they have no folders above them to walk).
function chain(folder, home) {
    folder = String(folder || "");
    if (folder.charAt(0) !== "/" || folder === "/" || folder === home)
        return [];
    var inHome = home && home !== "/" && folder.indexOf(home + "/") === 0;
    var out = [inHome ? home : "/"];
    var rest = folder.slice(inHome ? home.length + 1 : 1).split("/").filter(function (p) { return p !== ""; });
    for (var i = 0; i + 1 < rest.length; i++)
        out.push((out[out.length - 1] === "/" ? "" : out[out.length - 1]) + "/" + rest[i]);
    return out;
}

/// A heading's text: Recent says "Used", Recent locations "Opened" and the trash "Deleted" for the date.
function heading(col, place) {
    if (col.key === "modified" && place === "recent:")
        return "Used";
    if (col.key === "modified" && place === "recent:folders")
        return "Opened";
    if (col.key === "modified" && place === "trash:")
        return "Deleted";
    return col.label;
}
