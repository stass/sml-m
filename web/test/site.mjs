// SPDX-License-Identifier: BSD-2-Clause
//
// The build of the site refuses what it has to, each time for a copy of web/ with one
// fault in it:
//
//	node --test site.mjs
//
// Run where the repository begins.  In the environment are TABLES, TYPESCRIPT, MODULE
// and IMAGES, as web/build/site.ts has them, SITE, which it wrote, and WORK, a
// directory of this test's own.

import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { drawing, pictured } from "../build/drawing.ts";
import { foreignIn } from "../build/origins.ts";
import { painted } from "../build/paint.ts";

const { TABLES, TYPESCRIPT, MODULE, IMAGES, SITE, WORK } = process.env;

rmSync(WORK, { recursive: true, force: true });

function changed(path, right, wrong) {
  const text = readFileSync(path, "utf8");
  assert.ok(text.includes(right), `${path} has no ${right}`);
  writeFileSync(path, text.replace(right, wrong));
}

// What the build says of web/ and the tables with this fault.
function saidOf(name, file, right, wrong) {
  const place = join(WORK, name);
  mkdirSync(place, { recursive: true });
  cpSync("web", join(place, "web"), { recursive: true });
  cpSync(join(TABLES, "page_tables.ts"), join(place, "page_tables.ts"));
  changed(join(place, file), right, wrong);
  const words = [join(place, "web/build/site.ts"), place, TYPESCRIPT, MODULE, IMAGES, join(place, "work"), join(place, "site")];
  const { status, stderr } = spawnSync(process.execPath, words, { encoding: "utf8" });
  assert.equal(status, 1, stderr);
  assert.ok(!existsSync(join(place, "site")), "a site is written all the same");
  return stderr;
}

test("a file that names another site is refused", () => {
  const seeds = [
    ["script", "web/index.html", "<main>", '<script src="https://other.example/a.js"></script><main>'],
    ["bare_host", "web/page.css", 'url("fonts/archivo.woff2")', "url(//other.example/a.woff2)"],
    ["request", "web/page.ts", "new URL(FIRST, import.meta.url)", '"wss://other.example"'],
    ["link", "web/index.html", 'href="license.txt"', 'href="https:&#47;&#47;other.example"'],
  ];
  for (const [name, file, right, wrong] of seeds) {
    assert.match(saidOf(name, file, right, wrong), /names another site: \S*other\.example/, name);
  }
});

test("code that a message of the tables does not fit is refused", () => {
  assert.match(saidOf("tables", "page_tables.ts", "readonly leftOut: number;", "readonly leftOut: string;"),
    /not well typed:[^]*board\.ts/);
  assert.match(saidOf("message", "web/player.ts", 'message: "ask"', 'message: "tell"'), /not well typed:[^]*player\.ts/);
});

test("a picture with other contacts than the board's is refused", () => {
  assert.match(saidOf("strange", "web/build/drawing.ts", "GP14 GP15", "GP14 GP23"), /has not: GP23/);
  assert.match(saidOf("lacking", "web/build/drawing.ts", "GP14 GP15", "GP14 GND"), /lacks contacts of the board: GP15/);
  assert.match(saidOf("twice", "web/build/drawing.ts", "GP13 GND GP14 GP15", "GP13 GP15 GP14 GP15"), /has a contact twice/);
  assert.match(saidOf("project", "web/examples/blink.toml", "GP15", "GP23"), /names GP23, which the board has not/);
});

test("code that writes markup into the page is refused", () => {
  assert.match(saidOf("markup", "web/text.ts", "element.textContent =", "element.innerHTML ="), /text\.ts writes markup/);
});

test("a site over the page's own source is refused", () => {
  const place = join(WORK, "over");
  cpSync("web", join(place, "web"), { recursive: true });
  const words = [join(place, "web/build/site.ts"), TABLES, TYPESCRIPT, MODULE, IMAGES, join(place, "work"), join(place, "web")];
  assert.notEqual(spawnSync(process.execPath, words).status, 0);
  assert.ok(existsSync(join(place, "web/index.html")));
});

test("a part of the page's text without a place is refused", () => {
  assert.match(saidOf("no_place", "web/index.html", "{{tune}}", ""), /no place for tune/);
  assert.match(saidOf("no_part", "web/index.html", "{{tune}}", "{{song}}"), /not: song/);
});

test("the policy of the page allows its own directory alone, and nothing in it is inline", () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const [, policy] = /http-equiv="Content-Security-Policy" content="([^"]*)"/.exec(page);
  const allowed = policy.split("; ").flatMap((directive) => directive.split(" ").slice(1));
  assert.deepEqual([...new Set(allowed)].sort(), ["'none'", "'self'", "'wasm-unsafe-eval'"]);
  assert.match(policy, /^default-src 'none'/);
  assert.doesNotMatch(page, / style=| on\w+=|<style|<script(?![^>]* src=)/);
});

test("each font has its license beside it", () => {
  const fonts = readdirSync(join(SITE, "fonts"));
  const named = fonts.filter((name) => name.endsWith(".woff2"));
  assert.ok(named.length > 0);
  for (const name of named) assert.ok(fonts.includes(name.replace(".woff2", "-OFL.txt")), name);
});

test("an address is told from a comment and from the name of SVG", () => {
  assert.deepEqual(foreignIn('// a comment\nx("http://www.w3.org/2000/svg")'), []);
  assert.deepEqual(foreignIn("a('//b.example/c') blob://d"), ["//b.example/c", "blob://d"]);
  for (const other of ["//localhost/a.js", "//[::1]/a", "https:/b.example", "https:\\/\\/b.example", "\\2f\\2f b.example", "&#x2f;&#47;b"]) {
    assert.equal(foreignIn(`x("${other}")`).length, 1, other);
  }
});

test("the text of a program is painted and never markup", () => {
  assert.equal(painted('fun f x = "<&" (* a "b" *)\n'), "<b>fun</b> f x = &quot;&lt;&amp;&quot; <i>(* a &quot;b&quot; *)</i>");
});

test("the picture wires the light to the contact it is given", () => {
  const picture = drawing("GP16");
  const wired = [...picture.matchAll(/data-wire="(\w+)"( class="unused")?/g)];
  assert.deepEqual(wired.filter(([, , unused]) => unused === undefined).map(([, name]) => name), ["GP16"]);
  assert.deepEqual(wired.map(([, name]) => name).sort(), pictured(picture).filter((name) => name !== "LED").sort());
});
