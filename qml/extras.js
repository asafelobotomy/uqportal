.pragma library
// Choices for a folder's look and for which right-click entries show. Pure, so Node tests it
// (tests/logic/extras.test.mjs).

/// A folder's colours and symbols: [icon name, what it is called]. "" is the usual folder.
var LOOKS = [["", "Usual"], ["folder-red", "Red"], ["folder-orange", "Orange"], ["folder-yellow", "Yellow"], ["folder-green", "Green"],
    ["folder-teal", "Teal"], ["folder-cyan", "Cyan"], ["folder-blue", "Blue"], ["folder-indigo", "Indigo"], ["folder-violet", "Violet"],
    ["folder-magenta", "Magenta"], ["folder-pink", "Pink"], ["folder-brown", "Brown"], ["folder-grey", "Grey"], ["folder-black", "Black"],
    ["folder-documents", "Documents"], ["folder-pictures", "Pictures"], ["folder-music", "Music"], ["folder-videos", "Videos"],
    ["folder-download", "Downloads"], ["folder-games", "Games"], ["folder-development", "Code"], ["folder-git", "Git"],
    ["folder-cloud", "Cloud"], ["folder-favorites", "Favourites"]];

/// The right-click entries that can be left out: [name in menu_hide, what the popup calls it].
var ENTRIES = [["copy_path", "Copy path"], ["copy_to", "Copy to… and Move to…"], ["duplicate", "Duplicate"],
    ["link", "Make a link and Paste as link"], ["invert", "Invert selection"], ["bookmark", "Add to bookmarks"], ["star", "Star"],
    ["versions", "Earlier versions…"], ["terminal", "Open terminal here"], ["run", "Run and Run in terminal"],
    ["select_matching", "Select matching…"], ["filter", "Filter names…"]];

/// menu_hide ("star,copy_path") as a list of names.
function hidden(config) {
    return (config || "").split(",").filter(function (n) { return n !== ""; });
}

/// menu_hide with `name` left out of the menus (`hide`) or back in them, in ENTRIES' order.
function withHidden(config, name, hide) {
    var now = hidden(config).filter(function (n) { return n !== name; });
    if (hide)
        now.push(name);
    return ENTRIES.map(function (e) { return e[0]; }).filter(function (n) { return now.indexOf(n) >= 0; }).join(",");
}

/// "1:05" for a place in a film or song, in ms.
function clock(ms) {
    var s = Math.max(0, Math.floor(ms / 1000));
    var tail = Math.floor(s / 60) % 60 + ":" + (s % 60 < 10 ? "0" : "") + s % 60;
    return s >= 3600 ? Math.floor(s / 3600) + ":" + (Math.floor(s / 60) % 60 < 10 ? "0" : "") + tail : tail;
}

/// What Quick look does with a file of this type: "picture", "play" (film or song), "pdf",
/// or "" (text, a thumbnail or the icon).
function lookKind(mime, isDir) {
    if (isDir || !mime)
        return "";
    if (mime.indexOf("image/") === 0)
        return "picture";
    if (mime.indexOf("video/") === 0 || mime.indexOf("audio/") === 0)
        return "play";
    return mime === "application/pdf" ? "pdf" : "";
}
