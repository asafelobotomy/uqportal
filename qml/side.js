.pragma library
// The side list's sections, as Dolphin has them: Places (home, user folders, bookmarks, the
// trash), Remote (network folders, Connect to…), Recent (Recent files, Changed today and
// yesterday), Devices (the computer's own drives) and Removable devices. Pure, so Node tests it
// (tests/logic/side.test.mjs).

/// Section keys in the order they show, and their headings.
var ORDER = ["places", "remote", "recent", "devices", "removable"];
var HEADINGS = { places: "Places", remote: "Remote", recent: "Recent", devices: "Devices", removable: "Removable devices" };

/// The rows of the side list, each with its `section` set, in section order. `fixed` is
/// App.fs.places() ([{name, path, icon, section}], section places/bookmarks/drives), `drives`
/// the disk service's list (or null when it isn't there: then /run/media from `fixed`), `net`
/// the network folders. A bookmark keeps `bookmark: true` for its menu.
function arrange(fixed, drives, net) {
    var out = { places: [], remote: [], recent: [], devices: [], removable: [] };
    var trash = null;
    fixed.forEach(function (p) {
        var r = Object.assign({}, p);
        if (p.path.indexOf("recent:") === 0 || p.path.indexOf("changed:") === 0)
            r.section = "recent";
        else if (p.path === "trash:")
            trash = r;
        else if (p.section === "bookmarks") {
            r.section = "places";
            r.bookmark = true;
        } else if (p.section === "drives") {
            if (p.path !== "/" && drives)
                return;
            r.section = p.path === "/" ? "devices" : "removable";
        } else
            r.section = "places";
        if (r !== trash)
            out[r.section].push(r);
    });
    if (trash) {
        trash.section = "places";
        out.places.push(trash);
    }
    (drives || []).forEach(function (d) {
        var r = Object.assign({}, d);
        r.section = d.removable ? "removable" : "devices";
        out[r.section].push(r);
    });
    (net || []).forEach(function (n) {
        var r = Object.assign({}, n);
        r.section = "remote";
        out.remote.push(r);
    });
    out.remote.push({ name: "Connect to…", path: "", icon: "network-server", section: "remote", connect: true });
    var all = [];
    ORDER.forEach(function (k) { all = all.concat(out[k]); });
    return all;
}

/// "57 GB free of 238 GB" for a drive's {total, free}; "" when unknown.
function freeText(cap, formatSize) {
    if (!cap || !(cap.total > 0))
        return "";
    return formatSize(cap.free, false) + " free of " + formatSize(cap.total, false);
}

/// How full a drive is, 0 to 1 (-1 when unknown).
function usedOf(cap) {
    return cap && cap.total > 0 ? Math.max(0, Math.min(1, 1 - cap.free / cap.total)) : -1;
}
