// Words for jobs in progress and drops (qml/work.js), in Node.
import test from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const W = loadLogic(new URL("../../qml/work.js", import.meta.url));

test("a copy's pace", () => {
    assert.equal(W.rateText(0), "");
    assert.equal(W.rateText(900), "900 B/s");
    assert.equal(W.rateText(3.2 * 1024 * 1024), "3.2 MB/s");
    assert.equal(W.rateText(120 * 1024 * 1024), "120 MB/s");
    assert.equal(W.leftText(-1), "");
    assert.equal(W.leftText(2), "a few seconds left");
    assert.equal(W.leftText(23), "about 25 seconds left");
    assert.equal(W.leftText(70), "about a minute left");
    assert.equal(W.leftText(95), "about 2 minutes left");
    assert.equal(W.leftText(3600), "about an hour left");
    assert.equal(W.leftText(9000), "about 2.5 hours left");
    assert.equal(W.paceText(3.2 * 1024 * 1024, 95, false), "3.2 MB/s · about 2 minutes left");
    assert.equal(W.paceText(0, -1, false), "");
    assert.equal(W.paceText(5, 5, true), "Paused");
});

test("what a drop does", () => {
    assert.equal(W.dropAction(false, false, false, true), "move");
    assert.equal(W.dropAction(false, false, false, false), "copy");
    assert.equal(W.dropAction(false, true, false, true), "copy");
    assert.equal(W.dropAction(false, false, true, false), "move");
    assert.equal(W.dropAction(false, true, true, true), "link");
    assert.equal(W.dropAction(true, true, false, true), "ask");
});

test("where Back can go", () => {
    const list = W.historyList(["/home/me", "/home/me/Documents", "/", "trash:"], "/home/me", 3);
    assert.deepEqual(list.map(e => e.label), ["Trash", "/", "Documents"]);
    assert.deepEqual(list.map(e => e.steps), [1, 2, 3]);
    assert.equal(W.pastedName("picture"), "Pasted picture.png");
    assert.equal(W.pastedName("text"), "Pasted text.txt");
});

test("the view menu's icons and what a folder holds", () => {
    const chosen = [];
    const icons = W.viewIcons("grid", v => chosen.push(v));
    assert.deepEqual([...icons].map(i => [i.icon, i.on]), [["list", false], ["grid", true], ["columns", false]]);
    icons[2].act();
    assert.deepEqual(chosen, ["columns"]);
    assert.equal(W.wordsFor(W.FOLDER_SIZES, "10"), "10 levels deep");
    assert.equal(W.wordsFor(W.FOLDER_SIZES, "7"), "");
    assert.equal(W.holds({ known: true, whole: true }, "4.2 GB"), "4.2 GB");
    assert.equal(W.holds({ known: true, whole: false }, "4.2 GB"), "4.2 GB+");
    assert.equal(W.holds({ known: false }, "0 B"), "");
});
