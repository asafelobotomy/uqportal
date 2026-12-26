.pragma library
.import "uq-page.js" as UqPage
// Pure helpers for uqportal's uQ Settings page: no Qt calls, so tests/uq/logic.test.mjs runs
// them with Node.

/// `uqportal status` -> {ok, enabled, summary}, or {ok: false, error}. `notRouted` names the
/// dialogs added since `uqportal enable` last ran.
function parseStatus(result) {
    if (!result || result.error)
        return { ok: false, error: (result && result.error) || "No answer from uQportal" };
    var o = result.output;
    if (!UqPage.isObject(o) || typeof o.enabled !== "boolean")
        return { ok: false, error: "uQportal gave an answer this page doesn't understand" };
    var summary = o.enabled
        ? "Firefox, Brave, Electron and Flatpak apps open and save files with uQ's picker, and ask which app to open a file with in uQ's Open with dialog."
        : "Apps that ask the desktop portal get GTK's file picker.";
    var newer = Array.isArray(o.notRouted) ? o.notRouted.filter(n => typeof n === "string") : [];
    if (o.enabled && newer.length > 0)
        summary += " This uQportal also has " + newer.join(", ") + ", still answered by GTK: switch this off and on again to use them.";
    return { ok: true, enabled: o.enabled, summary: summary };
}

/// `uqportal config` -> {ok, values}, or {ok: false, error}.
function parseConfig(result) {
    if (!result || result.error)
        return { ok: false, error: (result && result.error) || "No answer from uQportal" };
    if (!UqPage.isObject(result.output))
        return { ok: false, error: "uQportal gave an answer this page doesn't understand" };
    return { ok: true, values: result.output };
}

/// The choices of the two drop-downs: [value, label].
var SORTS = [["name", "By name"], ["modified", "Newest first"], ["size", "Largest first"], ["type", "By type"], ["created", "Newest made first"], ["ending", "By ending"]];
var VIEWS = [["list", "List"], ["grid", "Grid of thumbnails"], ["columns", "Folder columns"]];
var GROUPS = [["none", "No groups"], ["date", "By date"], ["type", "By type"], ["size", "By size"], ["name", "By first letter"]];
var STARTS = [["last", "Where the app was last time"], ["home", "My home folder"]];
var FOLDER_SIZES = [["off", "Off"], ["1", "1 level deep"], ["3", "3 levels deep"], ["5", "5 levels deep"], ["10", "10 levels deep"], ["all", "Everything"]];

/// The row of `value` in `choices` (0 when unknown).
function indexOf(choices, value) {
    for (var i = 0; i < choices.length; i++)
        if (choices[i][0] === value)
            return i;
    return 0;
}

/// A failed command's message, one line.
function failure(result) {
    if (UqPage.isCancelled(result))
        return "";
    return UqPage.clip((result && result.error) || "uQportal couldn't make that change.");
}

/// The rows that aren't at their default, {key: the default in words}, from `uqportal config`
/// (its `defaults`; none from an older uQportal): Settings marks them. The rest of the settings
/// are changed in uQportal's own window and have no row here.
function changed(config) {
    var words = { sort: SORTS, view: VIEWS, group: GROUPS, start_in: STARTS, folder_sizes: FOLDER_SIZES };
    for (var k in words)
        words[k] = [words[k].map(c => c[0]), words[k].map(c => c[1])];
    var out = UqPage.changedFrom(UqPage.asSettings(config, config && config.defaults), words);
    ["zoom_list", "zoom_grid", "columns"].forEach(k => delete out[k]);
    return out;
}
