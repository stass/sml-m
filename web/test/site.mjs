// SPDX-License-Identifier: BSD-2-Clause
//
// The build of the site refuses what it has to, each time for a copy of web/ with one
// fault in it:
//
//	node --test site.mjs
//
// Run where the repository begins.  In the environment are TABLES, TYPESCRIPT, MODULES,
// COMPILER, IMAGES and ENTRIES, as web/build/site.ts has them, SITE, which it wrote, and WORK, a
// directory of this test's own.

import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { randomBytes } from "node:crypto";
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join, relative } from "node:path";
import { test } from "node:test";
import { pictured } from "../build/boards.ts";
import { drawingPico } from "../build/drawing_pico.ts";
import { examples } from "../build/examples.ts";
import { pages } from "../build/guide.ts";
import { foreignIn } from "../build/origins.ts";
import { releaseOf } from "../build/release.ts";
import { drawnProgram, painted } from "../build/paint.ts";
import { playerOf } from "../build/player.ts";
import { heightWith, ledAt, places, waysTo } from "../wiring.ts";
import { overBudget } from "./budget.mjs";

const { TABLES, TYPESCRIPT, MODULES, COMPILER, IMAGES, ENTRIES, SITE, WORK } = process.env;

// Two versions, whatever that of these sources is.
const BEFORE = "0.1-dev";
const RELEASED = "0.1";

rmSync(WORK, { recursive: true, force: true });

function changed(path, right, wrong) {
  const text = readFileSync(path, "utf8");
  assert.ok(text.includes(right), `${path} has no ${right}`);
  writeFileSync(path, text.replace(right, wrong));
}

// What the build says of web/ and the tables with this fault, and of these images.
function saidOf(name, file, right, wrong, images = IMAGES) {
  const place = join(WORK, name);
  mkdirSync(place, { recursive: true });
  cpSync("web", join(place, "web"), { recursive: true });
  for (const name of ["page_tables.ts", "notices.txt"]) cpSync(join(TABLES, name), join(place, name));
  changed(join(place, file), right, wrong);
  const words = [join(place, "web/build/site.ts"), BEFORE, place, TYPESCRIPT, MODULES, COMPILER, images, ENTRIES, join(place, "work"), join(place, "site")];
  const { status, stderr } = spawnSync(process.execPath, words, { encoding: "utf8" });
  assert.equal(status, 1, stderr);
  assert.ok(!existsSync(join(place, "site")), "a site is written all the same");
  return stderr;
}

test("a file that names another site is refused", () => {
  const seeds = [
    ["script", "web/index.html", "<main>", '<script src="https://other.example/a.js"></script><main>'],
    ["bare_host", "web/page.css", 'url("fonts/archivo.woff2")', "url(//other.example/a.woff2)"],
    ["request", "web/player.ts", "new URL(name, import.meta.url)", '"wss://other.example"'],
    ["link", "web/index.html", 'href="license.txt"', 'href="https:&#47;&#47;other.example"'],
    ["like_ours", "web/index.html", '<a href="{{source}}">', '<a href="https://github.com/stass/sml-m.other.example/"></a><a href="{{source}}">'],
    ["way_out", "web/index.html", '<a href="{{source}}">', '<a href="{{source}}/../../../../other.example"></a><a href="{{source}}">'],
    ["guides_style", "web/guide.html", "</head>", "<style>@import url(https://other.example/a.css);</style></head>"],
    ["guides_picture", "web/guide.html", "<article>", '<article><img src="https://other.example/a.png">'],
    ["picture", "web/index.html", "<main>", '<img src="{{source}}/other.example.png"><main>'],
  ];
  for (const [name, file, right, wrong] of seeds) {
    assert.match(saidOf(name, file, right, wrong), /names another site: \S*other\.example/, name);
  }
});

test("a program of a page has a name that is no link's, and a board that the page draws", () => {
  const of = (name, board = "pico") =>
    () => playerOf([{ name, board, libraries: [], program: "", project: "" }], [{ board: "pico", picture: "" }]);
  assert.match(of("steps/2/blink")().sheets, /data-of="steps\/2\/blink"[^]*<b>blink\.toml</);
  for (const name of ["steps/0.1/blink", "shared", "blink?", "/blink", 'a"b']) assert.throws(of(name), /can be called/, name);
  assert.throws(of("blink", "microbit"), /does not draw/);
});

test("code that a message of the tables does not fit is refused", () => {
  assert.match(saidOf("tables", "page_tables.ts", "readonly leftOut: number;", "readonly leftOut: string;"),
    /not well typed:[^]*board\.ts/);
  assert.match(saidOf("message", "web/runs.ts", 'message: "ask"', 'message: "tell"'), /not well typed:[^]*runs\.ts/);
});

test("a picture with other contacts than the board's is refused", () => {
  assert.match(saidOf("strange", "web/wiring.ts", "GP12 GP13", "GP12 GP23"), /has not: GP23/);
  assert.match(saidOf("unread_module", "notices.txt", "interstate75w.wasm, a board", "pico.wasm, a board"), /the notices are not those of interstate75w\.wasm/);
  assert.match(saidOf("strange_button", "web/build/drawing_interstate75w.ts", 'line("SCL"', 'line("SLC"'), /has not: SLC/);
  assert.match(saidOf("strange_finger", "web/face.ts", "P13 P14", "P13 P17"), /has not: P17/);
  assert.match(saidOf("strange_row", "web/build/drawing_microbit.ts", 'data-contact="ROW${y + 1}"', 'data-contact="ROW${y + 2}"'), /has not: ROW6/);
  assert.match(saidOf("socket", "web/examples/flames.toml", 'at = "HUB75"', 'at = "HUB57"'), /flames\.toml names HUB57, which the board has not/);
  assert.match(saidOf("lacking", "web/wiring.ts", "GP12 GP13", "GP12 GND"), /lacks contacts of the board: GP13/);
  assert.match(saidOf("twice", "web/wiring.ts", "GP12 GP13 GND", "GP12 GP13 GP13"), /has a contact twice/);
  assert.match(saidOf("line", "web/examples/screen.toml", "GP17", "GP23"), /screen\.toml names GP23, which the board has not/);
  assert.match(saidOf("project", "web/examples/switch.toml", "GP14", "GP23"), /switch\.toml names GP23, which the board has not/);
});

test("code that writes markup into the page is refused", () => {
  assert.match(saidOf("markup", "web/text.ts", "element.textContent =", "element.innerHTML ="), /text\.ts writes markup/);
});

test("a site over the page's own source is refused", () => {
  const place = join(WORK, "over");
  cpSync("web", join(place, "web"), { recursive: true });
  const words = [join(place, "web/build/site.ts"), BEFORE, TABLES, TYPESCRIPT, MODULES, COMPILER, IMAGES, ENTRIES, join(place, "work"), join(place, "web")];
  assert.notEqual(spawnSync(process.execPath, words).status, 0);
  assert.ok(existsSync(join(place, "web/index.html")));
});

test("a part of the page's text without a place is refused", () => {
  assert.match(saidOf("no_place", "web/index.html", "{{tune}}", ""), /no place for tune/);
  assert.match(saidOf("no_part", "web/index.html", "{{tune}}", "{{song}}"), /not: song/);
});

test("a link to a page of docs/ that is not there is refused", () => {
  assert.match(saidOf("gone", "web/index.html", "/guide/4-a-button.md", "/guide/4-a-knob.md"), /index\.html leads to what is not there: docs\/guide\/4-a-knob\.md/);
});

// All that the page says of a release follows from the version: before the first, and of one.
test("the version alone makes the page a release's", () => {
  const [first, second] = [BEFORE, RELEASED].map((version) => {
    const site = join(WORK, version);
    const words = ["web/build/site.ts", version, TABLES, TYPESCRIPT, MODULES, COMPILER, IMAGES, ENTRIES, `${site}-work`, site];
    const { status, stderr } = spawnSync(process.execPath, words, { encoding: "utf8" });
    assert.equal(status, 0, stderr);
    return site;
  });
  const files = (site) => readdirSync(site, { recursive: true, withFileTypes: true }).filter((entry) => entry.isFile())
    .map(({ parentPath, name }) => relative(site, join(parentPath, name))).sort();
  assert.deepEqual(files(second), files(first));
  const differ = files(first).filter((name) => !readFileSync(join(first, name)).equals(readFileSync(join(second, name))));
  // A page of the guide leads to the sources of the version, and says nothing else of it.
  assert.ok(differ.includes("index.html"));
  const withoutSources = (site, name) => readFileSync(join(site, name), "utf8").replace(/(?<=\/(?:tree|blob)\/)(?:master|v0\.1)\b/g, "");
  for (const name of differ.filter((name) => name !== "index.html")) assert.equal(withoutSources(second, name), withoutSources(first, name));

  const before = readFileSync(join(first, "index.html"), "utf8");
  const after = readFileSync(join(second, "index.html"), "utf8");
  assert.match(before, /<p class="state">Nothing is released yet\./);
  assert.match(before, /There is no download yet/);
  assert.doesNotMatch(before, /releases\/|blob\/v|tree\/v/);
  assert.match(after, /<p class="state"><a href="[^"]*\/releases\/tag\/v0\.1">SML\/M 0\.1<\/a>\./);
  assert.doesNotMatch(after, /released yet|no download|\/master\b/);
  assert.equal(releaseOf("0.1; else"), undefined);
});

test("the policy of the page allows its own directory alone, and nothing in it is inline", () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const [, policy] = /http-equiv="Content-Security-Policy" content="([^"]*)"/.exec(page);
  const allowed = policy.split("; ").flatMap((directive) => directive.split(" ").slice(1));
  assert.deepEqual([...new Set(allowed)].sort(), ["'none'", "'self'"]);
  assert.match(policy, /^default-src 'none'/);
  assert.doesNotMatch(page, / style=| on\w+=|<style|<script(?![^>]* src=)/);
});

test("the site is within its budget of bytes, and a module without its optimization is not", () => {
  assert.deepEqual(overBudget(SITE), []);
  // What the module that clang makes at -O0 takes by gzip, about, in bytes that stay so.
  const large = randomBytes(3_500_000);
  const over = (name) => overBudget(SITE, { [name]: large }).map((said) => said.replace(/ takes .*/, ""));
  const tutorials = pages.filter(({ board }) => board === "pico").map(({ at }) => `${at}index.html with its board`).sort();
  assert.ok(tutorials.length > 0);
  assert.deepEqual(over("pico.wasm"), ["the first screen", "all for the first board", ...tutorials]);
  assert.deepEqual(over("page_compiler.js"), ["all for the first board"]);
  assert.deepEqual(over("interstate75w.wasm"), ["what interstate75w adds", "tutorials/asteroids-style-game/index.html with its board"]);
  assert.deepEqual(over("microbit.wasm"), ["what microbit adds", "tutorials/snake-on-a-microbit/index.html with its board", "tutorials/voice-messages-on-a-microbit/index.html with its board"]);
});

test("the page's foot leads to every notice that the site has", () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const notices = readdirSync(SITE, { recursive: true }).filter((name) => name.endsWith(".txt")).sort();
  assert.deepEqual([...page.matchAll(/href="([^"]*\.txt)"/g)].map(([, name]) => name).sort(), notices);
  assert.match(readFileSync(join(SITE, "notices.txt"), "utf8"), /^Parts that others hold$/m);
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

test("a stale image is refused: one that the page's compiler does not make of the texts", () => {
  // The texts changed, and smlmc was not asked again.
  assert.match(saidOf("stale_project", "web/examples/blink.toml", "GP15", "GP16"), /blink\.img is stale/);
  assert.match(saidOf("stale_step", "web/build/steps.ts", "program: text,", 'program: text.replace("fromMilliseconds 10)", "fromMilliseconds 20)"),'), /tutorials\/a-button-and-a-light\/1\/light\.img is stale/);
  const images = join(WORK, "images");
  cpSync(IMAGES, images, { recursive: true });
  const image = readFileSync(join(images, "melody.img"));
  image[image.length - 1] ^= 1;
  writeFileSync(join(images, "melody.img"), image);
  const same = ["web/page.css", "flat yellow", "flat yellow"];
  assert.match(saidOf("stale_image", ...same, images), /melody\.img is stale/);
  assert.match(saidOf("mistake", "web/examples/blink.toml", "led", "lamp"), /does not build blink: smlmc build: \S*blink\.toml:2:1: /);
});

test("the site names the libraries that the compiler read, however the file writes them", () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const tabs = [...page.matchAll(/data-of="(\w+)" data-libraries="([^"]*)"/g)].map(([, name, libraries]) => [name, libraries]);
  assert.deepEqual(tabs.map(([name]) => name), examples.map(({ name }) => name));
  assert.deepEqual(tabs.find(([name]) => name === "melody"), ["melody", "button tone"]);
});

const textIn = (html) => html.replace(/<[^>]*>/g, "").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&quot;/g, '"').replace(/&amp;/g, "&");

test("the text of a program is painted and never markup, and stays as it was", () => {
  assert.equal(painted('fun f x = "<&" (* a "b" *)\n'),
    '<span class="line"><span></span><span class="step"><b>fun</b> f x = &quot;&lt;&amp;&quot; <i>(* a &quot;b&quot; *)</i>\n</span></span>');
  assert.equal(painted("(* a\n   b *)"),
    '<span class="line"><span><i>(* </i></span><span><i>a</i>\n</span></span><span class="line"><span><i>   </i></span><span><i>b *)</i>\n</span></span>');
  for (const { name } of examples) {
    const program = readFileSync(join("examples", name, `${name}.sml`), "utf8");
    assert.equal(textIn(painted(program)), `${program.trimEnd()}\n`, name);
    assert.equal(textIn(drawnProgram(program)), `${program.trimEnd()}\n`, name);
  }
});

test("a wire leads from every pin to every part, along the lines of the breadboard", () => {
  const pins = pictured(drawingPico("GP15")).filter((name) => name !== "LED");
  for (const [part, { wires }] of Object.entries(places)) {
    wires.forEach(({ joins }, wire) => {
      const wayOf = (pin) => waysTo(part, wires.map(() => pin))[wire];
      for (const pin of pins) {
        const way = wayOf(pin);
        assert.deepEqual(way.at(-1), joins);
        way.slice(1).forEach(([u, v], i) => assert.ok((u === way[i][0]) !== (v === way[i][1]), `${part} on ${pin}: ${JSON.stringify(way)}`));
      }
      assert.equal(new Set(pins.map((pin) => String(wayOf(pin)[0]))).size, pins.length);
    });
  }
});

test("each LED of the longest strip has a place of its own, inside the picture", () => {
  const [top, height] = heightWith(false, 512);
  const all = Array.from({ length: 512 }, (_, i) => ledAt(i));
  assert.equal(new Set(all.map(String)).size, 512);
  all.forEach(([left, above], i) => {
    assert.ok(left >= 0 && left + 10 <= 336 && above >= 208 && above + 10 <= top + height, `LED ${i} is at ${left} ${above}`);
    const [before, over] = all[i - 1] ?? [left + 10, above];
    assert.equal(Math.abs(left - before) + Math.abs(above - over), 10, `LED ${i} is not beside the one before it`);
  });
});
