// The side list's sections (qml/side.js), in Node.
import { test } from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const S = loadLogic(new URL("../../qml/side.js", import.meta.url));

const fixed = [
  { name: "Home", path: "/home/u", section: "places" },
  { name: "Recent", path: "recent:", section: "places" },
  { name: "Recent locations", path: "recent:folders", section: "places" },
  { name: "Changed today", path: "changed:today", section: "places" },
  { name: "Pictures", path: "/home/u/Pictures", section: "places" },
  { name: "Trash", path: "trash:", section: "places" },
  { name: "Projects", path: "/home/u/Projects", section: "bookmarks" },
  { name: "Computer", path: "/", section: "drives" },
  { name: "stick", path: "/run/media/u/stick", section: "drives" },
];

test("Dolphin's sections, in order", () => {
  const rows = S.arrange(fixed, [{ name: "Data", id: "d1", removable: false }, { name: "Ventoy", id: "v", removable: true }], [{ name: "nas", id: "n" }]);
  assert.deepEqual(rows.map((r) => r.section + ":" + r.name), [
    "places:Home", "places:Pictures", "places:Projects", "places:Trash",
    "remote:nas", "remote:Connect to…",
    "recent:Recent", "recent:Recent locations", "recent:Changed today",
    "devices:Computer", "devices:Data",
    "removable:Ventoy",
  ]);
  assert.equal(rows[2].bookmark, true);
  assert.equal(fixed[6].section, "bookmarks"); // the input is left alone
});

test("without the disk service, /run/media drives are removable", () => {
  const rows = S.arrange(fixed, null, []);
  assert.deepEqual(rows.filter((r) => r.section === "removable").map((r) => r.name), ["stick"]);
  assert.deepEqual(rows.filter((r) => r.section === "devices").map((r) => r.name), ["Computer"]);
});

test("free text and fill", () => {
  const size = (b) => b + " B";
  assert.equal(S.freeText({ total: 100, free: 25 }, size), "25 B free of 100 B");
  assert.equal(S.freeText({}, size), "");
  assert.equal(S.usedOf({ total: 100, free: 25 }), 0.75);
  assert.equal(S.usedOf(null), -1);
});
