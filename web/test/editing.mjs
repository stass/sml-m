// SPDX-License-Identifier: BSD-2-Clause
//
// A text that a visitor changes, from the editor to the compiler's worker and back, as
// the site has them:
//
//	node --test editing.mjs
//
// SITE is the site's directory and WORK a directory of this test's own, in the
// environment.  Run where the repository begins.

import assert from "node:assert/strict";
import { cpSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { examples } from "../build/examples.ts";
import { madeCompiler } from "./compiler.mjs";

const { SITE, WORK } = process.env;
const ofSite = (name) => import(pathToFileURL(join(SITE, name)));
const { MOST_SECONDS, madeBuilder } = await ofSite("builder.js");
const { MOST_SILENT_SECONDS, madeRuns } = await ofSite("runs.js");
const { covered, cut } = await ofSite("editor.js");
const { named, unseenIn } = await ofSite("text.js");
const { paintedProgram, paintedProject } = await ofSite("paint.js");
const { madeKept } = await ofSite("texts.js");
const { library } = await ofSite("page_tables.js");

const shipped = (name) => ({
  name,
  program: readFileSync(join("examples", name, `${name}.sml`), "utf8"),
  project: readFileSync(join("web/examples", `${name}.toml`), "utf8"),
});
const blink = shipped("blink");

// What the page hears of these texts, one after another, from the compiler of the site.
async function answers(site, ...texts) {
  const { builder, answer, end } = await madeCompiler(site);
  const all = [];
  for (const text of texts) {
    builder.build(text);
    all.push(await answer());
  }
  await end();
  return all;
}

test("the compiler's worker makes of the examples' texts what the site ships", async () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const all = await answers(SITE, ...examples.map(({ name }) => shipped(name)));
  all.forEach(({ what, image, places, libraries }, i) => {
    const { name } = examples[i];
    assert.equal(what, "built", name);
    assert.deepEqual(Buffer.from(image), readFileSync(join(SITE, `${name}.img`)), name);
    assert.deepEqual(Buffer.from(places), readFileSync(join(SITE, `${name}.places`)), name);
    const named = new RegExp(`data-of="${name}" data-libraries="([^"]*)"`).exec(page)[1];
    // Of those that the tables have, which tell a part.
    assert.deepEqual(libraries, named.split(" ").filter((each) => Object.hasOwn(library, each)), name);
  });
});

// A mistake and the place that it has to be marked at, with what is under the mark.
const MISTAKES = [
  [{ program: blink.program.replace("(led, false)", "(led, 7)") }, "program", "(led, 7)", /type mismatch/],
  [{ program: "(* \u00e9\u{1f600} *) val x = 1 + true\nfun main {led : Pin.output} = ()\n" }, "program", "1 + true", /type mismatch/],
  [{ project: blink.project.replace("led", "lamp") }, "project", 'lamp = "GP15"', /no entry of the program takes a device of this name/],
  [{ project: `libraries = ["nowhere"]\n${blink.project}` }, "project", 'libraries = ["nowhere"]', /there is no such library/],
  [{ project: `${blink.project}pull : 3\n` }, "project", ": 3", /not TOML/],
];

async function assertMarked(site) {
  const all = await answers(site, ...MISTAKES.map(([change]) => ({ ...blink, ...change })));
  all.forEach(({ what, said, marks }, i) => {
    const [change, source, under, words] = MISTAKES[i];
    assert.equal(what, "failed");
    assert.match(said, words);
    assert.equal(marks.length, 1, said);
    const [mark] = marks;
    const line = { ...blink, ...change }[source].split("\n")[mark.line - 1];
    assert.equal(mark.source, source);
    assert.equal(line.slice(...covered(line, mark)), under);
    // The words say the place too.
    assert.ok(said.startsWith(`smlmc build: blink.${source === "program" ? "sml" : "toml"}:${mark.line}:${mark.from}: `), said);
  });
}

test("a mistake is marked at its line, in smlmc's words", () => assertMarked(SITE));

// A copy, for a fault, of what the site has for a build.
function copied(name) {
  const site = join(WORK, name);
  rmSync(site, { recursive: true, force: true });
  mkdirSync(site, { recursive: true });
  for (const file of ["builder.js", "compile.js", "compiler.js", "compiler_worker.js", "page_tables.js", "page_compiler.js", "page_compiler.assets"]) {
    cpSync(join(SITE, file), join(site, file), { recursive: true });
  }
  return site;
}

test("a worker that marks another place is seen", async () => {
  const seeds = [
    ["line", "{ source: \"program\", ...place }", "{ source: \"program\", ...place, line: place.line + 1 }"],
    ["source", "path === project ? [{ source: \"project\"", "path === project ? [{ source: \"program\""],
    ["none", "message: \"failed\", build, said, marks }", "message: \"failed\", build, said, marks: [] }"],
  ];
  for (const [name, right, wrong] of seeds) {
    const site = copied(`marks_${name}`);
    const code = readFileSync(join(site, "compile.js"), "utf8");
    assert.ok(code.includes(right), `the seed ${name} has no place`);
    writeFileSync(join(site, "compile.js"), code.replace(right, wrong));
    await assert.rejects(assertMarked(site), assert.AssertionError, name);
  }
});

test("a program too deep for the stack ends its worker, and the next is built by another", async (t) => {
  const deep = { ...blink, program: `fun main {led : Pin.output} = ignore (List.length [${Array(30_000).fill("1").join(",")}])\n` };
  const { builder, answer, workers, end } = await madeCompiler(SITE);
  t.after(end);
  builder.build(deep);
  assert.deepEqual(await answer(), { what: "gave up", why: "deep" });
  builder.build(blink);
  assert.equal((await answer()).what, "built");
  assert.equal(workers(), 2);
  // One that nobody waits for any more says nothing, and the next is not held up by it.
  builder.build(deep);
  builder.callOff();
  builder.build(blink);
  assert.equal((await answer()).what, "built");
});

test("a build that takes too long ends its worker at work, and the next is built by another", async (t) => {
  // A function of so many tests is at work for seconds.
  const tests = Array.from({ length: 1500 }, (_, i) => `  val x${i + 1} = if x${i} > 0 then x${i} - 1 else x${i} * 3\n`);
  const long = { ...blink, program: `fun main {led : Pin.output} = let\n  val x0 = 7\n${tests.join("")}  in ignore x1500 end\n` };
  const { builder, answer, workers, end } = await madeCompiler(SITE);
  t.after(end);
  builder.build(blink);
  assert.equal((await answer()).what, "built");
  builder.build(long);
  // So long that the worker has begun, and far less than the build takes.
  await new Promise((done) => setTimeout(done, 200));
  for (let i = 0; i < MOST_SECONDS; i++) builder.second();
  assert.deepEqual(await answer(), { what: "gave up", why: "long" });
  builder.build(blink);
  assert.equal((await answer()).what, "built");
  assert.equal(workers(), 2);
});

// A module that begins with a type of a form that no engine has.
const OF_NO_ENGINE = Uint8Array.of(0, 0x61, 0x73, 0x6d, 1, 0, 0, 0, 1, 2, 1, 0x40);

test("a browser that cannot run the compiler is told from files that do not come", async () => {
  const worker = (site) => join(site, "compiler_worker.js");
  const wasm = (site) => {
    const assets = join(site, "page_compiler.assets");
    return join(assets, readdirSync(assets).find((name) => name.endsWith(".wasm")));
  };
  const cases = [
    ["no_such_type", { what: "unable" }, (site) => writeFileSync(wasm(site), OF_NO_ENGINE)],
    ["no_tags", { what: "unable" }, (site) =>
      writeFileSync(worker(site), `delete WebAssembly.Tag; delete WebAssembly.JSTag;\n${readFileSync(worker(site), "utf8")}`)],
    ["not_come", { what: "gave up", why: "lost" }, (site) => rmSync(wasm(site))],
  ];
  for (const [name, expected, change] of cases) {
    const site = copied(name);
    change(site);
    assert.deepEqual(await answers(site, blink), [expected], name);
  }
});

// A page's side with no worker, and what it did.
function alone() {
  const did = [];
  const builder = madeBuilder({
    renew: () => did.push("renew"),
    send: ({ message, build, name }) => did.push(name === undefined ? `${message} ${build}` : `${message} ${build} ${name}`),
    built: ({ build }) => did.push(`built ${build}`),
    failed: ({ build }) => did.push(`failed ${build}`),
    gaveUp: (why) => did.push(`gave up: ${why}`),
    unable: () => did.push("unable"),
  });
  const passed = () => did.splice(0);
  return { builder, passed };
}

test("a build waits for the compiler, and one that does not answer in its time is given up", () => {
  const { builder, passed } = alone();
  builder.load();
  builder.build({ name: "a" });
  // Its files may be long in coming.
  for (let i = 0; i < 2 * MOST_SECONDS; i++) builder.second();
  assert.deepEqual(passed(), ["renew", "load 1"]);
  builder.take({ message: "ready", build: 1 });
  for (let i = 1; i < MOST_SECONDS; i++) builder.second();
  assert.deepEqual(passed(), ["build 2 a"]);
  builder.second();
  assert.deepEqual(passed(), ["gave up: long", "renew", "load 3"]);
  builder.take({ message: "ready", build: 3 });
  builder.build({ name: "b" });
  // The older one is of no use, and its worker may be long at it.
  builder.build({ name: "c" });
  builder.take({ message: "built", build: 4 });
  assert.deepEqual(passed(), ["build 4 b", "renew", "load 5"]);
  builder.take({ message: "ready", build: 5 });
  builder.take({ message: "failed", build: 6 });
  assert.deepEqual(passed(), ["build 6 c", "failed 6"]);
});

test("what ends the compiler's worker is heard whatever build it names, and once", () => {
  const { builder, passed } = alone();
  builder.build({ name: "a" });
  builder.fell();
  assert.deepEqual(passed(), ["renew", "load 1", "gave up: lost"]);
  builder.build({ name: "b" });
  builder.take({ message: "ready", build: 2 });
  builder.fell();
  assert.deepEqual(passed(), ["renew", "load 2", "build 3 b", "gave up: defect", "renew", "load 4"]);
  builder.take({ message: "ready", build: 4 });
  builder.build({ name: "c" });
  builder.take({ message: "too_deep", build: 3 });
  builder.take({ message: "ready", build: 6 });
  assert.deepEqual(passed(), ["build 5 c", "renew", "load 6", "build 7 c"]);
  builder.take({ message: "unable", build: 1 });
  builder.build({ name: "d" });
  builder.load();
  assert.deepEqual(passed(), ["unable", "unable", "unable"]);
});

test("a board that does not answer is given up, and one that never did is waited for", () => {
  const did = [];
  const runs = madeRuns({
    send: ({ message, run }) => did.push(`${message} ${run}`), atFrame: (work) => work(),
    started() {}, refused() {}, shown() {}, silent: () => did.push("silent"),
  });
  const pass = (seconds) => { for (let i = 0; i < seconds; i++) runs.second(); };
  runs.run(blink, 1);
  pass(3 * MOST_SILENT_SECONDS);
  assert.deepEqual(did, ["run 1"]);
  runs.take({ message: "started", run: 1 });
  pass(MOST_SILENT_SECONDS - 1);
  assert.deepEqual(did, ["run 1", "ask 1"]);
  pass(1);
  assert.deepEqual(did, ["run 1", "ask 1", "silent"]);
  // What it says after all is of no run any more.
  runs.take({ message: "shown", run: 1, changes: [], lines: [] });
  pass(3 * MOST_SILENT_SECONDS);
  assert.equal(did.length, 3);
  // The board in its place is held to the same, and an older run's answer is none of it.
  runs.run(blink, 1);
  pass(MOST_SILENT_SECONDS - 1);
  runs.take({ message: "shown", run: 1, changes: [], lines: [] });
  pass(1);
  assert.deepEqual(did.slice(3), ["run 2", "silent"]);
});

test("what is drawn is the text, whatever it is, and is drawn in one pass", () => {
  const joined = (painted) => painted.map((line) => line.map(({ text }) => text).join("")).join("\n");
  const texts = ["", "\n\n", '"a (* b" c (* "d', "(* a\nb", 'val x = "\\', "fun\tf x' = fn", ...examples.map(({ name }) => shipped(name).program)];
  for (const text of texts) {
    assert.equal(joined(paintedProgram(text)), text);
    assert.equal(joined(paintedProject(text)), text);
  }
  assert.deepEqual(paintedProgram("(* a\nb *) fun"), [[{ text: "(* a", tag: "i" }], [{ text: "b *)", tag: "i" }, { text: " " }, { text: "fun", tag: "b" }]]);
  for (const piece of ["(*", '\\"', '"', "(", "*)", "a'"]) {
    const from = performance.now();
    paintedProgram(piece.repeat(65_536 / piece.length));
    assert.ok(performance.now() - from < 1000, `${piece} takes ${performance.now() - from} ms`);
  }
});

test("a mark covers the letters whose bytes it names", () => {
  assert.deepEqual(covered("abc", { from: 0, to: 0 }), [0, 3]);
  assert.deepEqual(covered("a\u00e9c d", { from: 4, to: 4 }), [2, 3]);
  assert.deepEqual(covered("  abc", { from: 3, to: 0 }), [2, 5]);
  assert.deepEqual(covered("abc", { from: 4, to: 4 }), [2, 3]);
  assert.deepEqual(covered("", { from: 1, to: 1 }), [0, 1]);
  assert.deepEqual(covered("a\u{1f600}", { from: 6, to: 6 }), [1, 3]);
  assert.deepEqual(covered("\ufeffab", { from: 4, to: 4 }), [1, 2]);
  assert.deepEqual(cut([{ text: "abc", tag: "b" }, { text: "def" }], [1, 3, 5]).map(({ text }) => text), ["a", "bc", "de", "f"]);
});

test("a sign that does not show is named", () => {
  const names = (text) => unseenIn(text).map(({ sign, index }) => `${index} ${named(sign)}`);
  assert.deepEqual(names("a\tb\n\u202e\u200b"), ["4 U+202E", "5 U+200B"]);
  // A family is one picture; the sign that joins it is a hidden one among letters.
  assert.deepEqual(names("\u{1f468}\u200d\u{1f469}\u200d\u{1f467} \u2764\ufe0f"), []);
  assert.deepEqual(names("a\u200db\ufe0f"), ["1 U+200D", "3 U+FE0F"]);
});

test("the visitor's last texts are found again, and nothing else is taken for one", () => {
  const items = new Map();
  const storage = { getItem: (key) => items.get(key) ?? null, setItem: (key, value) => void items.set(key, value) };
  const kept = madeKept(storage);
  const own = (program, isAside = false) => ({ project: "p", program, isAside });
  const names = ["blink", "switch", "dimmer", "melody"];
  const isExample = (name) => names.includes(name);
  assert.equal(kept.last(isExample), undefined);
  assert.ok(kept.keep("blink", own("<b>\u0000\ud800")));
  assert.ok(kept.keep("switch", own("r")));
  const again = madeKept(storage);
  assert.deepEqual(again.of("blink"), own("<b>\u0000\ud800"));
  assert.equal(again.last(isExample), "switch");
  // A link's program is none of the names, and the page does not begin with it.
  assert.equal(again.last((name) => name === "blink"), "blink");
  // Two tabs of the page change an example each.
  again.keep("dimmer", own("s"));
  kept.keep("melody", own("t"));
  assert.deepEqual(names.map((name) => madeKept(storage).of(name)?.program), ["<b>\u0000\ud800", "r", "s", "t"]);
  // One that is put aside is there, and is not what the page opens with.
  kept.keep("melody", own("t", true));
  again.forget("switch");
  assert.equal(madeKept(storage).last(isExample), "dimmer");
  assert.deepEqual(madeKept(storage).of("melody"), own("t", true));
  assert.equal(items.size, 1);
  for (const strange of ["null", "{}", '[["blink",1,"x",false],["blink"],7]', "{"]) {
    items.set([...items.keys()][0], strange);
    assert.equal(madeKept(storage).last(isExample), undefined, strange);
  }
  // A browser that keeps nothing for a page has the texts until the page is left.
  const full = { getItem() { throw new Error(); }, setItem() { throw new Error(); } };
  for (const none of [undefined, full]) {
    const here = madeKept(none);
    assert.equal(here.keep("blink", own("q")), false);
    assert.equal(here.of("blink").program, "q");
  }
  // One with no room for a text has an older one, and the newer is found while the page is
  // there.  What fits is kept all the same.
  const small = {
    getItem: storage.getItem,
    setItem(key, value) {
      if (value.length > 200) throw new Error("full");
      storage.setItem(key, value);
    },
  };
  const page = madeKept(small);
  items.clear();
  assert.ok(page.keep("blink", own("older")));
  assert.equal(page.keep("blink", own("n".repeat(200))), false);
  assert.equal(page.of("blink").program.length, 200);
  assert.equal(page.last(isExample), "blink");
  assert.ok(page.keep("switch", own("s")));
  assert.deepEqual([madeKept(small).of("blink").program, madeKept(small).of("switch").program], ["older", "s"]);
  assert.ok(page.keep("blink", own("newer")));
  assert.equal(madeKept(small).of("blink").program, "newer");
  // One that takes nothing more does not forget either, and the page does.
  const closed = madeKept({ getItem: storage.getItem, setItem: full.setItem });
  closed.forget("blink");
  assert.equal(closed.of("blink"), undefined);
});
