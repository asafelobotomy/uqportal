// Renaming several things and the search row's choices (qml/naming.js), in Node.
import test from "node:test";
import assert from "node:assert/strict";
import { loadLogic } from "../uq/load-logic.mjs";

const N = loadLogic(new URL("../../qml/naming.js", import.meta.url));

test("renamePlan", () => {
    const names = ["IMG_1.jpg", "IMG_2.jpg", "notes"];
    let p = N.renamePlan(names, {mode: "replace", find: "IMG_", replace: "Rome "}, names);
    assert.deepEqual(p.map(x => x.to), ["Rome 1.jpg", "Rome 2.jpg", "notes"]);
    assert.equal(N.renameProblem(p), "");
    p = N.renamePlan(names, {mode: "number", pattern: "Trip ##", start: 9}, names);
    assert.deepEqual(p.map(x => x.to), ["Trip 09.jpg", "Trip 10.jpg", "Trip 11"]);
    p = N.renamePlan(names, {mode: "number", pattern: "Trip", start: 1}, names);
    assert.deepEqual(p.map(x => x.to), ["Trip 1.jpg", "Trip 2.jpg", "Trip 3"]);
    // Nothing typed yet, a clash with a file that is there, two with one name, an empty name.
    assert.match(N.renameProblem(N.renamePlan(names, {mode: "replace", find: "", replace: "x"}, names)), /Nothing/);
    assert.match(N.renameProblem(N.renamePlan(["a.txt"], {mode: "replace", find: "a", replace: "b"}, ["a.txt", "b.txt"])), /already here/);
    assert.match(N.renameProblem(N.renamePlan(["a-1", "a_1"], {mode: "replace", find: "-", replace: "_"}, [])), /Two of them/);
    assert.match(N.renameProblem(N.renamePlan(["a", "b"], {mode: "replace", find: "a", replace: ""}, ["a", "b"])), /without a name/);
    assert.match(N.renameProblem(N.renamePlan([".hidden"], {mode: "number", pattern: "x #", start: 1}, [])), /^$/);
});

test("case, added text and dates keep the ending", () => {
    const names = ["holiday PHOTO.JPG", "my_notes.tar.gz", ".profile"];
    const to = o => N.renamePlan(names, o, names).map(x => x.to);
    assert.deepEqual(to({mode: "case", how: "lower"}), ["holiday photo.JPG", "my_notes.tar.gz", ".profile"]);
    assert.deepEqual(to({mode: "case", how: "upper"}), ["HOLIDAY PHOTO.JPG", "MY_NOTES.tar.gz", ".PROFILE"]);
    assert.deepEqual(to({mode: "case", how: "title"}), ["Holiday Photo.JPG", "My_Notes.tar.gz", ".profile"]);
    assert.deepEqual(to({mode: "case", how: "first"}), ["Holiday photo.JPG", "My_notes.tar.gz", ".profile"]);
    assert.deepEqual(to({mode: "add", text: "Rome - "}), ["Rome - holiday PHOTO.JPG", "Rome - my_notes.tar.gz", "Rome - .profile"]);
    assert.deepEqual(to({mode: "add", text: " (old)", after: true}), ["holiday PHOTO (old).JPG", "my_notes (old).tar.gz", ".profile (old)"]);
    const day = new Date(2026, 2, 9, 15, 0).getTime();
    assert.deepEqual(to({mode: "date", dates: [day, day, 0]}), ["2026-03-09 holiday PHOTO.JPG", "2026-03-09 my_notes.tar.gz", ".profile"]);
    assert.deepEqual(to({mode: "date", dates: [day, day, day], after: true}), ["holiday PHOTO 2026-03-09.JPG", "my_notes 2026-03-09.tar.gz", ".profile 2026-03-09"]);
    assert.match(N.renameProblem(N.renamePlan(["a.txt"], {mode: "add", text: ""}, ["a.txt"])), /Nothing/);
    assert.match(N.renameProblem(N.renamePlan(["A.txt", "a.txt"], {mode: "case", how: "lower"}, ["A.txt", "a.txt"])), /already here/);
});

test("the search row's choices", () => {
    assert.equal(N.indexOf(N.KINDS, "picture"), 3);
    assert.equal(N.indexOf(N.WHENS, "nope"), 0);
    assert.equal(N.SIZES[N.indexOf(N.SIZES, "huge")][1], "Over 1 GB");
});
