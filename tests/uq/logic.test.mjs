// uqportal's Settings page logic and manifest, in Node: node --test 'tests/**/*.test.mjs'
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { loadLogic } from "./load-logic.mjs";
import { parseToml } from "./toml-lite.mjs";

const Logic = loadLogic(new URL("../../uq/pages/uqportal/logic.js", import.meta.url));
const page = parseToml(readFileSync(new URL("../../uq/pages/uqportal/page.toml", import.meta.url), "utf8"));

test("status", () => {
  assert.equal(Logic.parseStatus({ output: { enabled: true } }).enabled, true);
  assert.match(Logic.parseStatus({ output: { enabled: false } }).summary, /GTK/);
  assert.equal(Logic.parseStatus({ error: "boom" }).ok, false);
  assert.equal(Logic.parseStatus({ output: { enabled: "yes" } }).ok, false);
  assert.match(Logic.parseStatus({ output: { enabled: true, notRouted: ["Access"] } }).summary, /has Access, still answered by GTK: switch this off and on/);
  assert.doesNotMatch(Logic.parseStatus({ output: { enabled: true, notRouted: [] } }).summary, /off and on/);
  assert.doesNotMatch(Logic.parseStatus({ output: { enabled: false, notRouted: ["Access"] } }).summary, /off and on/);
});

test("config", () => {
  assert.deepEqual(Logic.parseConfig({ output: { sort: "name" } }), { ok: true, values: { sort: "name" } });
  assert.equal(Logic.parseConfig({ output: [] }).ok, false);
});

test("choices", () => {
  assert.equal(Logic.indexOf(Logic.SORTS, "size"), 2);
  assert.equal(Logic.indexOf(Logic.SORTS, "nope"), 0);
  assert.equal(Logic.failure({ cancelled: true, error: "Cancelled" }), "");
  assert.equal(Logic.failure({ error: "x" }), "x");
});

test("every setting the page sets is one config-set allows", () => {
  const set = page.command.find((c) => c.id === "config-set");
  const keys = new RegExp(set.args[0].pattern);
  const values = new RegExp(set.args[1].pattern);
  for (const id of ["show_hidden", "folders_first", "preview", "thumbnails", "view", "sort", "start_in", "search_below", "search_inside", "single_click", "confirm_trash", "sort_reverse", "show_recent", "git_dots"]) assert.ok(keys.test(id), id);
  for (const [v] of Logic.SORTS.concat(Logic.STARTS, Logic.VIEWS)) assert.ok(values.test(v), v);
  assert.ok(!keys.test("show_hidden; rm"));
});

test("manifest", () => {
  assert.equal(page.uq_api, 2);
  assert.equal(page.id, "uqportal");
  for (const c of page.command) assert.match(c.argv[0], /^\/usr\/bin\/uqportal$/);
});

test("changed names the default of each row that isn't at it", () => {
  const defaults = { view: "grid", show_hidden: "false", zoom_grid: "1", sort: "name" };
  assert.deepEqual({ ...Logic.changed({ view: "list", show_hidden: "true", zoom_grid: "3", sort: "name", defaults }) },
                   { view: "Grid of thumbnails", show_hidden: "Off" });
  assert.deepEqual({ ...Logic.changed({ view: "list" }) }, {});
  assert.deepEqual({ ...Logic.changed(null) }, {});
});
