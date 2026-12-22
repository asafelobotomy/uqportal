// The list's columns and zoom steps (qml/columns.js), in Node.
import { test } from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const C = loadLogic(new URL("../../qml/columns.js", import.meta.url));

test("fitting columns", () => {
  assert.deepEqual(C.fitting("type,size,modified", {}, 1000, 200).map((c) => c.key), ["type", "size", "modified"]);
  // Chosen order doesn't matter, kept widths do, silly widths don't.
  const cols = C.fitting("modified,owner", { owner: 140, modified: 5 }, 1000, 200);
  assert.deepEqual(cols.map((c) => [c.key, c.width]), [["modified", 96], ["owner", 140]]);
  // Too narrow: the rightmost go first.
  assert.deepEqual(C.fitting("type,size,modified", {}, 420, 200).map((c) => c.key), ["type"]);
  assert.deepEqual(C.fitting("type", {}, 100, 200), []);
});

test("toggling columns", () => {
  assert.equal(C.toggled("type,size,modified", "size"), "type,modified");
  assert.equal(C.toggled("modified", "type"), "type,modified");
  assert.equal(C.toggled("", "perms"), "perms");
  assert.equal(C.toggled("perms", "perms"), "none");
  assert.equal(C.toggled("none", "size"), "size");
});

test("zoom and headings", () => {
  assert.equal(C.zoomStep("3"), 3);
  assert.equal(C.zoomStep("9"), 4);
  assert.equal(C.zoomStep(undefined), 1);
  assert.equal(C.LIST_ROW[1], 34);
  assert.equal(C.GRID_CELL[1], 116);
  assert.equal(C.heading(C.ALL[2], "recent:"), "Used");
  assert.equal(C.heading(C.ALL[2], "recent:folders"), "Opened");
  assert.equal(C.heading(C.ALL[2], "/home"), "Modified");
});

test("folder columns: the folders above, from home or from /", () => {
  assert.deepEqual(C.chain("/home/u/Documents/Reports/2026", "/home/u"), ["/home/u", "/home/u/Documents", "/home/u/Documents/Reports"]);
  assert.deepEqual(C.chain("/home/u/Documents", "/home/u"), ["/home/u"]);
  assert.deepEqual(C.chain("/home/u", "/home/u"), []);
  assert.deepEqual(C.chain("/usr/share/icons", "/home/u"), ["/", "/usr", "/usr/share"]);
  assert.deepEqual(C.chain("/usr", "/home/u"), ["/"]);
  assert.deepEqual(C.chain("/", "/home/u"), []);
  assert.deepEqual(C.chain("/home/user2/x", "/home/u"), ["/", "/home", "/home/user2"]);
  assert.deepEqual(C.chain("recent:", "/home/u"), []);
  assert.deepEqual(C.chain("archive:/a.zip//x", "/home/u"), []);
});
