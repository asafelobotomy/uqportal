// The shortcuts list (qml/KeysHelp.qml) names every key the file manager's QML files give the
// window, and no key that none of them has.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const root = new URL("../../qml/", import.meta.url);
const files = ["Manager.qml", "FileActions.qml", "MoreActions.qml", "Everyday.qml", "TopBar.qml"];
const help = readFileSync(new URL("KeysHelp.qml", root), "utf8");

// What Qt's standard keys are on Linux.
const standard = {
    Cancel: "Esc", Find: "Ctrl+F", ZoomIn: "Ctrl++", ZoomOut: "Ctrl+-", Refresh: "F5", AddTab: "Ctrl+T",
    New: "Ctrl+N", Copy: "Ctrl+C", Paste: "Ctrl+V", SelectAll: "Ctrl+A", Undo: "Ctrl+Z", Delete: "Del",
};
// Second spellings of a key that is already listed.
const same = { "Ctrl+=": "Ctrl++" };

function bound() {
    const out = new Set();
    for (const f of files) {
        const text = readFileSync(new URL(f, root), "utf8");
        for (const m of text.matchAll(/sequences?:\s*(\[[^\]]*\]|"[^"]+"|StandardKey\.\w+)/g)) {
            for (const q of m[1].matchAll(/"([^"]+)"|StandardKey\.(\w+)/g)) {
                const k = q[1] || standard[q[2]];
                assert.ok(k, `StandardKey.${q[2]} (${f}) has no entry in this test`);
                out.add(same[k] || k);
            }
        }
    }
    return out;
}
function listed() {
    const out = new Set();
    for (const m of help.matchAll(/\["([^"]+)",\s*"/g))
        for (const k of m[1].split("  "))
            out.add(k);
    return out;
}

test("every file manager key is in the shortcuts list", () => {
    const shown = listed();
    assert.deepEqual([...bound()].filter(k => !shown.has(k)), []);
});

test("the shortcuts list names no key the file manager doesn't have", () => {
    const real = bound();
    assert.deepEqual([...listed()].filter(k => !real.has(k)), []);
});
