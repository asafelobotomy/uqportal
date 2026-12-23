// Folder looks, the menu entries that can be left out, and Quick look's kinds (qml/extras.js).
import test from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const E = loadLogic(new URL("../../qml/extras.js", import.meta.url));

test("menu entries left out", () => {
    assert.deepEqual(E.hidden(""), []);
    assert.deepEqual(E.hidden("star,copy_path"), ["star", "copy_path"]);
    assert.equal(E.withHidden("", "star", true), "star");
    assert.equal(E.withHidden("star", "copy_path", true), "copy_path,star");
    assert.equal(E.withHidden("copy_path,star", "star", false), "copy_path");
    assert.equal(E.withHidden("copy_path,nonsense", "copy_path", false), "");
    for (const [name] of E.ENTRIES) assert.match(name, /^[a-z_]{1,24}$/);
});

test("folder looks are plain icon names", () => {
    assert.equal(E.LOOKS[0][0], "");
    for (const [icon] of E.LOOKS.slice(1)) assert.match(icon, /^folder-[a-z]+$/);
});

test("quick look", () => {
    assert.equal(E.lookKind("image/png", false), "picture");
    assert.equal(E.lookKind("video/mp4", false), "play");
    assert.equal(E.lookKind("audio/flac", false), "play");
    assert.equal(E.lookKind("application/pdf", false), "pdf");
    assert.equal(E.lookKind("text/plain", false), "");
    assert.equal(E.lookKind("inode/directory", true), "");
    assert.equal(E.clock(0), "0:00");
    assert.equal(E.clock(65400), "1:05");
    assert.equal(E.clock(3725000), "1:02:05");
});
