.pragma library
.import "uq-page.js" as UqPage
// Pure helpers for uqportal's uQ Settings page: no Qt calls, so tests/uq/logic.test.mjs runs
// them with Node.

/// `uqportal status` -> {ok, enabled, summary}, or {ok: false, error}.
function parseStatus(result) {
    if (!result || result.error)
        return { ok: false, error: (result && result.error) || "No answer from uqportal" };
    var o = result.output;
    if (!UqPage.isObject(o) || typeof o.enabled !== "boolean")
        return { ok: false, error: "uqportal gave an answer this page doesn't understand" };
    return {
        ok: true,
        enabled: o.enabled,
        summary: o.enabled
            ? "Firefox, Brave, Electron and Flatpak apps open and save files with uQ's picker, and ask which app to open a file with in uQ's Open with dialog."
            : "Apps that ask the desktop portal get GTK's file picker."
    };
}

/// `uqportal config` -> {ok, values}, or {ok: false, error}.
function parseConfig(result) {
    if (!result || result.error)
        return { ok: false, error: (result && result.error) || "No answer from uqportal" };
    if (!UqPage.isObject(result.output))
        return { ok: false, error: "uqportal gave an answer this page doesn't understand" };
    return { ok: true, values: result.output };
}

/// The choices of the two drop-downs: [value, label].
var SORTS = [["name", "By name"], ["modified", "Newest first"], ["size", "Largest first"]];
var VIEWS = [["list", "List"], ["grid", "Grid of thumbnails"]];
var STARTS = [["last", "Where the app was last time"], ["home", "My home folder"]];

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
    return UqPage.clip((result && result.error) || "uqportal couldn't make that change.");
}
