// The dialogs' pure helpers (qml/logic.js), in Node: node --test 'tests/**/*.test.mjs'
import { test } from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const L = loadLogic(new URL("../../qml/logic.js", import.meta.url));

test("sizes", () => {
  assert.equal(L.formatSize(0, false), "0 B");
  assert.equal(L.formatSize(1536, false), "1.5 KB");
  assert.equal(L.formatSize(50 * 1024 * 1024, false), "50 MB");
  assert.equal(L.formatSize(10, true), "");
});

test("hover preview", () => {
  assert.equal(L.countText(0, false), "Empty");
  assert.equal(L.countText(1, false), "1 item");
  assert.equal(L.countText(12, false), "12 items");
  assert.equal(L.countText(1001, true), "1000+ items");
  assert.equal(L.countText(-1, false), "");
  assert.deepEqual(L.tipPlace(100, 100, 200, 150, 800, 600), { x: 114, y: 122 });
  // Near the right and bottom edges it goes left of and above the pointer.
  assert.deepEqual(L.tipPlace(700, 550, 200, 150, 800, 600), { x: 490, y: 390 });
  // A pane smaller than the preview keeps it inside from the top left.
  assert.deepEqual(L.tipPlace(50, 50, 200, 150, 150, 100), { x: 4, y: 4 });
});

test("dates", () => {
  const now = new Date(2026, 11, 2, 15, 0).getTime();
  assert.equal(L.formatDate(new Date(2026, 11, 2, 9, 5).getTime(), now), "09:05");
  assert.equal(L.formatDate(new Date(2026, 11, 1, 23, 0).getTime(), now), "Yesterday");
  assert.equal(L.formatDate(new Date(2026, 2, 3).getTime(), now), "3 Mar");
  assert.equal(L.formatDate(new Date(2025, 2, 3).getTime(), now), "3 Mar 2025");
  assert.equal(L.formatDate(0, now), "");
});

test("crumbs", () => {
  assert.deepEqual(L.crumbs("/home/u/Documents/x", "/home/u").map((c) => c.label), ["Home", "Documents", "x"]);
  assert.equal(L.crumbs("/home/u/Documents/x", "/home/u")[2].path, "/home/u/Documents/x");
  assert.deepEqual(L.crumbs("recent:", "/home/u"), [{ label: "Recent", path: "recent:" }]);
  assert.deepEqual(L.crumbs("changed:today", "/home/u"), [{ label: "Changed today", path: "changed:today" }]);
  assert.equal(L.tabTitle("changed:yesterday", "/home/u"), "Changed yesterday");
  assert.ok(L.isList("trash:") && L.isList("recent:folders") && !L.isList("/tmp") && !L.isList("toString"));
  assert.deepEqual(L.crumbs("/usr/share", "/home/u").map((c) => c.path), ["/", "/usr", "/usr/share"]);
  assert.deepEqual(L.crumbs("/", "/home/u").map((c) => c.label), ["/"]);
  assert.deepEqual(L.crumbs("/home/user2", "/home/u").map((c) => c.label), ["/", "home", "user2"]);
});

test("completion prefix", () => {
  assert.equal(L.commonPrefix(["/a/Photos/", "/a/Pictures/"]), "/a/P");
  assert.equal(L.commonPrefix([]), "");
});

test("names follow the filter", () => {
  assert.equal(L.nameForFilter("page.html", ["*.pdf"]), "page.pdf");
  assert.equal(L.nameForFilter("photo.JPG", ["*.png", "*.jpg"]), "photo.JPG");
  assert.equal(L.nameForFilter("notes", ["*.txt"]), "notes.txt");
  assert.equal(L.nameForFilter("x.tar.gz", ["*"]), "x.tar.gz");
  assert.equal(L.filterExtension(["*.tar.gz"]), "");
});

test("labels", () => {
  assert.equal(L.acceptLabel({ kind: "open", acceptLabel: "_Upload" }), "Upload");
  assert.equal(L.acceptLabel({ kind: "open", directory: true }), "Select folder");
  assert.equal(L.acceptLabel({ kind: "savemany" }), "Save here");
  assert.equal(L.title({ kind: "open", multiple: true }), "Open files");
  assert.equal(L.subtitle({ appName: "Firefox" }), "Firefox is asking");
  assert.equal(L.openWithHeading({ uri: "https://x.org/a%20b.pdf" }), "Open “a b.pdf” with");
  assert.equal(L.openWithHeading({}), "Open with");
});

test("choices answer", () => {
  const choices = [{ id: "enc", options: [{ id: "utf8" }], initial: "utf8" }, { id: "ro", options: [], initial: "" }];
  assert.deepEqual(L.choiceAnswers(choices, { ro: "true" }), [["enc", "utf8"], ["ro", "true"]]);
  assert.deepEqual(L.choiceAnswers(choices, {}), [["enc", "utf8"], ["ro", "false"]]);
});

test("paths, ranges and app search", () => {
  assert.ok(L.isPath("~/x") && L.isPath("/") && !L.isPath("x"));
  assert.deepEqual(L.rangeSet(3, 1), { 1: true, 2: true, 3: true });
  const apps = [{ id: "a", name: "Image Viewer" }, { id: "b", name: "Viewer" }, { id: "c", name: "Kate", comment: "views text" }];
  assert.deepEqual(L.filterApps(apps, "view").map((a) => a.id), ["b", "a", "c"]);
  assert.equal(L.filterApps(apps, "").length, 3);
});

test("file URIs for drags, and paths from drops", () => {
  assert.equal(L.fileUri("/home/u/my file#1.png"), "file:///home/u/my%20file%231.png");
  assert.deepEqual(
    L.pathsFromUris(["file:///home/u/my%20file%231.png", "https://x.org/a", "file://localhost/tmp/b", "file://host/c", " file:///d\r"]),
    ["/home/u/my file#1.png", "/tmp/b", "/d"]);
});

test("conflictText says what is here, what comes in and which is newer", () => {
    const now = new Date(2026, 11, 4, 12, 0).getTime();
    const c = { name: "a.txt", dir: false, sourceSize: 2048, targetSize: 12, left: 2,
        sourceTime: new Date(2026, 11, 4, 9, 5).getTime(), targetTime: new Date(2026, 11, 2, 9, 5).getTime() };
    const t = L.conflictText(c, now);
    assert.equal(t.heading, "“a.txt” is already here");
    assert.equal(t.here, "12 B, changed 2 Dec");
    assert.equal(t.coming, "2.0 KB, changed 09:05");
    assert.equal(t.hint, "The one coming in is newer.");
    assert.match(t.replaceNote, /file that is here to the trash/);
    const d = L.conflictText({ ...c, dir: true, sourceSize: -1, targetSize: -1, sourceTime: c.targetTime }, now);
    assert.equal(d.here, "changed 2 Dec");
    assert.equal(d.hint, "");
    assert.match(d.replaceNote, /folder/);
});

test("waitingText", () => {
    assert.equal(L.waitingText(0), "");
    assert.equal(L.waitingText(1), "1 more waiting");
    assert.equal(L.waitingText(3), "3 more waiting");
});

test("tabIcon", () => {
    assert.equal(L.tabIcon("/home/u", "/home/u"), "user-home");
    assert.equal(L.tabIcon("trash:", "/home/u"), "user-trash");
    assert.equal(L.tabIcon("recent:", "/home/u"), "document-open-recent");
    assert.equal(L.tabIcon("/", "/home/u"), "drive-harddisk");
    assert.equal(L.tabIcon("/run/media/u/STICK", "/home/u"), "drive-removable-media");
    assert.equal(L.tabIcon("/run/media/u/STICK/Photos", "/home/u"), "folder");
    assert.equal(L.tabIcon("/x/y", "/home/u", { top: "/x", name: "srv" }), "folder-network");
    assert.equal(L.tabIcon("/home/u/Music", "/home/u"), "folder");
});

test("tabTitle", () => {
    assert.equal(L.tabTitle("/home/u", "/home/u"), "Home");
    assert.equal(L.tabTitle("/home/u/Music", "/home/u"), "Music");
    assert.equal(L.tabTitle("/", "/home/u"), "Computer");
    assert.equal(L.tabTitle("recent:", "/home/u"), "Recent");
});

test("what a search's find says", () => {
    assert.equal(L.findText("Reports/2025", ""), "in Reports/2025");
    assert.equal(L.findText("", "the quarterly numbers"), "“the quarterly numbers”");
    assert.equal(L.findText("a", "b"), "in a · “b”");
    assert.equal(L.findText("", ""), "");
});

test("flagged by oysterAV", () => {
    assert.equal(L.flaggedText("Eicar-Test"), "Flagged by oysterAV: Eicar-Test");
    assert.equal(L.flaggedText("a threat"), "Flagged by oysterAV");
    assert.equal(L.flaggedText("something inside"), "oysterAV flagged something inside");
    assert.equal(L.flaggedCount(0), "");
    assert.equal(L.flaggedCount(1), "1 file flagged by oysterAV");
    assert.equal(L.flaggedCount(3), "3 files flagged by oysterAV");
});

test("statusText", () => {
    assert.equal(L.statusText(0, [], true), "Loading…");
    assert.equal(L.statusText(0, [], false), "No items");
    assert.equal(L.statusText(1, [], false), "1 item");
    assert.equal(L.statusText(14, [], false), "14 items");
    assert.equal(L.statusText(14, [{ name: "a.txt", isDir: false, size: 2048 }], false), "“a.txt” selected, 2.0 KB");
    assert.equal(L.statusText(14, [{ name: "a", isDir: false, size: 1024 }, { name: "b", isDir: false, size: 1024 }], false),
        "2 of 14 selected, 2.0 KB");
    // A folder's size isn't known, so no total is claimed.
    assert.equal(L.statusText(14, [{ name: "Docs", isDir: true, size: 0 }, { name: "b", isDir: false, size: 1024 }], false),
        "2 of 14 selected");
});

test("trash and properties texts", () => {
    assert.equal(L.tabTitle("trash:", "/home/u"), "Trash");
    assert.deepEqual(L.crumbs("trash:", "/home/u"), [{ label: "Trash", path: "trash:" }]);
    assert.equal(L.eraseText(["a.txt"]), "“a.txt” will be deleted for good. This can't be undone.");
    assert.equal(L.eraseText(["a", "b", "c"]), "3 items will be deleted for good. This can't be undone.");
    assert.equal(L.totalText({ done: false }, false), "Counting…");
    assert.equal(L.totalText({ done: true, bytes: 512, files: 1, folders: 0, whole: true }, true), "512 B");
    assert.equal(L.totalText({ done: true, bytes: 2048, files: 1, folders: 0, whole: true }, true), "2.0 KB (2048 bytes)");
    assert.equal(L.totalText({ done: true, bytes: 2048, files: 3, folders: 1, whole: true }, false), "2.0 KB in 3 files and 1 folder");
    assert.equal(L.totalText({ done: true, bytes: 2048, files: 1, folders: 0, whole: false }, false), "2.0 KB or more in 1 file");
    assert.equal(L.formatFullDate(new Date(2026, 11, 4, 14, 5).getTime()), "4 Dec 2026, 14:05");
});

test("tilde", () => {
    assert.equal(L.tilde("/home/u", "/home/u"), "~");
    assert.equal(L.tilde("/home/u/Documents", "/home/u"), "~/Documents");
    assert.equal(L.tilde("/home/user2/x", "/home/u"), "/home/user2/x");
    assert.equal(L.tilde("/srv/x", "/home/u"), "/srv/x");
});

test("network folders in crumbs and titles", () => {
    const top = "/run/user/1000/gvfs/sftp:host=nas";
    const net = {top: top, name: "nas"};
    assert.deepEqual(L.crumbs(top + "/srv/www", "/home/me", net), [
        {label: "nas", path: top}, {label: "srv", path: top + "/srv"}, {label: "www", path: top + "/srv/www"}]);
    assert.deepEqual(L.crumbs(top, "/home/me", net), [{label: "nas", path: top}]);
    assert.deepEqual(L.crumbs("/etc", "/home/me", {}), [{label: "/", path: "/"}, {label: "etc", path: "/etc"}]);
    assert.equal(L.tabTitle(top, "/home/me", net), "nas");
    assert.equal(L.tabTitle(top + "/srv", "/home/me", net), "srv");
    assert.equal(L.tabTitle("/etc", "/home/me", {}), "etc");
});

test("trashText", () => {
    assert.equal(L.trashText(["a.txt"]), "“a.txt” will go to the trash. You can restore it from there.");
    assert.equal(L.trashText(["a", "b"]), "2 items will go to the trash. You can restore them from there.");
});

test("lookLine", () => {
    assert.equal(L.lookLine("Plain text document", "6 B", "18:05"), "Plain text document · 6 B · Modified 18:05");
    assert.equal(L.lookLine("Folder", "", ""), "Folder");
});

test("archiveBase", () => {
    assert.equal(L.archiveBase([]), "");
    assert.equal(L.archiveBase([{name: "notes.txt", isDir: false}]), "notes");
    assert.equal(L.archiveBase([{name: "v1.2", isDir: true}]), "v1.2");
    assert.equal(L.archiveBase([{name: ".bashrc", isDir: false}]), ".bashrc");
    assert.equal(L.archiveBase([{name: "a", isDir: false}, {name: "b", isDir: true}]), "Archive");
});

test("sharedMime", () => {
    assert.equal(L.sharedMime([]), "");
    assert.equal(L.sharedMime([{mime: "text/plain"}, {mime: "text/plain"}]), "text/plain");
    assert.equal(L.sharedMime([{mime: "text/plain"}, {mime: "image/png"}]), "");
    assert.equal(L.sharedMime([{mime: ""}]), "");
});

test("renamePlan", () => {
    const names = ["IMG_1.jpg", "IMG_2.jpg", "notes"];
    let p = L.renamePlan(names, {mode: "replace", find: "IMG_", replace: "Rome "}, names);
    assert.deepEqual(p.map(x => x.to), ["Rome 1.jpg", "Rome 2.jpg", "notes"]);
    assert.equal(L.renameProblem(p), "");
    p = L.renamePlan(names, {mode: "number", pattern: "Trip ##", start: 9}, names);
    assert.deepEqual(p.map(x => x.to), ["Trip 09.jpg", "Trip 10.jpg", "Trip 11"]);
    p = L.renamePlan(names, {mode: "number", pattern: "Trip", start: 1}, names);
    assert.deepEqual(p.map(x => x.to), ["Trip 1.jpg", "Trip 2.jpg", "Trip 3"]);
    // Nothing typed yet, a clash with a file that is there, two with one name, an empty name.
    assert.match(L.renameProblem(L.renamePlan(names, {mode: "replace", find: "", replace: "x"}, names)), /Nothing/);
    assert.match(L.renameProblem(L.renamePlan(["a.txt"], {mode: "replace", find: "a", replace: "b"}, ["a.txt", "b.txt"])), /already here/);
    assert.match(L.renameProblem(L.renamePlan(["a-1", "a_1"], {mode: "replace", find: "-", replace: "_"}, [])), /Two of them/);
    assert.match(L.renameProblem(L.renamePlan(["a", "b"], {mode: "replace", find: "a", replace: ""}, ["a", "b"])), /without a name/);
    assert.match(L.renameProblem(L.renamePlan([".hidden"], {mode: "number", pattern: "x #", start: 1}, [])), /^$/);
});

test("inside an archive", () => {
    assert.deepEqual(L.crumbs("archive:/home/u/a.zip//docs/x", "/home/u"), [
        {label: "Home", path: "/home/u"}, {label: "a.zip", path: "archive:/home/u/a.zip"},
        {label: "docs", path: "archive:/home/u/a.zip//docs"}, {label: "x", path: "archive:/home/u/a.zip//docs/x"}]);
    assert.deepEqual(L.crumbs("archive:/a.zip", "/home/u").map((c) => c.path), ["/", "archive:/a.zip"]);
    assert.equal(L.tabTitle("archive:/home/u/a.zip", "/home/u"), "a.zip");
    assert.equal(L.tabTitle("archive:/home/u/a.zip//docs/x", "/home/u"), "x");
    assert.ok(L.browsesArchive([]));
    assert.ok(L.browsesArchive([{id: "io.github.asafelobotomy.uqportal.archives.desktop"}, {id: "org.kde.ark"}]));
    assert.ok(!L.browsesArchive([{id: "org.kde.ark"}, {id: "io.github.asafelobotomy.uqportal.archives"}]));
});

test("the folder an archive is taken out into", () => {
    assert.equal(L.archiveStem("archive:/a/photos.tar.gz"), "photos");
    assert.equal(L.archiveStem("archive:/a/v1.2.zip"), "v1.2");
    assert.equal(L.archiveStem("archive:/a/.zip"), ".zip");
});

test("the archive an address is in", () => {
    assert.equal(L.archiveOf("archive:/a/b.zip//x/y"), "/a/b.zip");
    assert.equal(L.archiveOf("archive:/a/b.zip"), "/a/b.zip");
});

test("select matching", () => {
  const names = ["IMG_1.jpg", "img_2.JPG", "notes.txt", "a.jpg.bak"];
  const of = (r) => names[r];
  assert.deepEqual(Object.keys(L.matchingRows("*.jpg", 4, of)), ["0", "1"]);
  assert.deepEqual(Object.keys(L.matchingRows("img_?.*", 4, of)), ["0", "1"]);
  assert.deepEqual(Object.keys(L.matchingRows("NOTES", 4, of)), ["2"]);
  assert.deepEqual(L.matchingRows("  ", 4, of), {});
});
