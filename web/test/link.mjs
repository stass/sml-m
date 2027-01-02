// SPDX-License-Identifier: BSD-2-Clause
//
// A program in a link, from the texts to the fragment of an address and back into the
// editor, as the site has it:
//
//	node --test link.mjs
//
// SITE is the site's directory and WORK a directory of this test's own, in the
// environment.  Run where the repository begins.

import assert from "node:assert/strict";
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { deflateRawSync } from "node:zlib";
import { examples } from "../build/examples.ts";
import { Plain } from "./elements.mjs";
import { changed, check, deflated, madeRandom, plain } from "./fuzz_link.mjs";

const { SITE, WORK } = process.env;
const of = (site, name) => import(pathToFileURL(resolve(site, name)));
const link = await of(SITE, "link.js");
const tables = await of(SITE, "page_tables.js");
const { constants } = tables;
const { linkChars, programBytes, projectBytes } = constants;

const PROJECT = '[devices]\nled = "GP15"\n';
const PROGRAM = "fun main {led : Pin.output} = Pin.set (led, true)\n";
const encoded = (bytes) => Buffer.from(bytes).toString("base64url");
const pressed = (text) => encoded(deflateRawSync(text));
const image = readFileSync(join(SITE, "blink.img"));

// A fragment for each that the specification reads.
const FRAGMENTS = {
  plain: plain(PROJECT, PROGRAM),
  deflated: deflated(PROJECT, PROGRAM),
  empty: "tp..",
  longest: plain("a".repeat(projectBytes), "b".repeat(programBytes)),
  one_longer: `${plain("a".repeat(projectBytes), "b".repeat(programBytes))}A`,
  later_form: plain(PROJECT, PROGRAM).replace("t", "e"),
  other_board: plain(PROJECT, PROGRAM).replace("p", "i"),
  unknown_board: plain(PROJECT, PROGRAM).replace("p", "z"),
  heading: "download",
  nothing: "",
  one_text: `tp.${encoded(PROJECT)}`,
  cut_plain: `tp.${encoded(PROJECT)}.${encoded(PROGRAM).slice(0, 41)}`,
  cut_deflated: `dp.${pressed(PROJECT)}.${encoded(deflateRawSync(PROGRAM).subarray(0, 30))}`,
  bomb: deflated(PROJECT, "b".repeat(programBytes + 1)),
  bomb_unfinished: `dp.${pressed(PROJECT)}.${encoded(deflateRawSync("b".repeat(50_000_000)).subarray(0, 40_000))}`,
  long_project: plain("a".repeat(projectBytes + 1), PROGRAM),
  image: plain(PROJECT, image),
  several: `dp.${encoded(deflateRawSync(Buffer.alloc(9000, 0xff)))}.${encoded(deflateRawSync(PROGRAM).subarray(0, 30))}`,
};

async function assertRead({ read }) {
  const cases = readFileSync("spec/page/cases/links.dl", "utf8");
  const expected = Object.fromEntries([...cases.matchAll(/^expected_reading\(link: :(\w+), reading: :(\w+)\)/gm)].map(([, id, reading]) => [id, reading]));
  assert.deepEqual(Object.keys(FRAGMENTS).sort(), Object.keys(expected).sort());
  for (const [id, reading] of Object.entries(expected)) {
    const given = await read(FRAGMENTS[id]);
    assert.equal(typeof given === "string" ? given : "two_texts", reading, id);
  }
}

test("a fragment is read as the specification has it", async () => {
  await assertRead(link);
  assert.equal(FRAGMENTS.longest.length, linkChars);
});

test("the two texts come back as they went in, each by a short link", async () => {
  const shipped = examples.map(({ name }) => [readFileSync(join("web/examples", `${name}.toml`), "utf8"), readFileSync(join("examples", name, `${name}.sml`), "utf8")]);
  const noise = Array.from({ length: programBytes }, ((random) => () => String.fromCharCode(33 + random(94)))(madeRandom(1))).join("");
  const strange = [["", ""], ["\ufeff\r\n", "<b>&amp;</b>\0\u202e\u{1f600}"], [noise.slice(0, projectBytes), noise], ["a".repeat(projectBytes), "\u00e9".repeat(programBytes / 2)]];
  for (const [project, program] of [...shipped, ...strange]) {
    const board = project.includes("HUB75") ? "interstate75w" : project.includes("ROW1") ? "microbit" : "pico";
    const fragment = await link.written({ board, project, program });
    assert.match(fragment, /^[td][pim]\.[\w-]*\.[\w-]*$/);
    assert.ok(fragment.length <= Math.min(linkChars, plain(project, program).length));
    assert.deepEqual(await link.read(fragment), { board, project, program });
  }
  // The longer of two forms is not taken, and a browser that compresses nothing has a link too.
  assert.equal(await link.written({ board: "pico", project: "", program: "x" }), "tp..eA");
  const { CompressionStream } = globalThis;
  try {
    globalThis.CompressionStream = class { constructor() { throw new TypeError("no such format"); } };
    assert.equal(await link.written({ board: "pico", project: PROJECT, program: PROGRAM.repeat(9) }), plain(PROJECT, PROGRAM.repeat(9)));
  } finally {
    globalThis.CompressionStream = CompressionStream;
  }
});

test("a browser that unpacks nothing refuses a packed link and reads another", async () => {
  const { DecompressionStream } = globalThis;
  try {
    globalThis.DecompressionStream = undefined;
    assert.equal(await link.read(FRAGMENTS.deflated), "not_expanded");
    assert.deepEqual(await link.read(FRAGMENTS.plain), { board: "pico", project: PROJECT, program: PROGRAM });
  } finally {
    globalThis.DecompressionStream = DecompressionStream;
  }
});

// The bytes that the reader has unpacked, at the most, of a link that never ends.
async function unpackedOf(reader) {
  const { DecompressionStream } = globalThis;
  let bytes = 0;
  globalThis.DecompressionStream = class {
    constructor(form) {
      const inner = new DecompressionStream(form);
      const count = new TransformStream({ transform(piece, to) { bytes += piece.length; to.enqueue(piece); } }, undefined, { highWaterMark: 0 });
      this.writable = inner.writable;
      this.readable = inner.readable.pipeThrough(count);
    }
  };
  try {
    await reader.read(FRAGMENTS.bomb_unfinished);
    return bytes;
  } finally {
    globalThis.DecompressionStream = DecompressionStream;
  }
}

test("a small link that unpacks to much is given up at the bound", async () => {
  const bytes = await unpackedOf(link);
  assert.ok(bytes > programBytes && bytes < 8 * programBytes, `${bytes} bytes`);
});

// A copy of the site's modules with one fault in it.
function seeded(name, file, right, wrong, ...files) {
  const site = join(WORK, name);
  rmSync(site, { recursive: true, force: true });
  mkdirSync(site, { recursive: true });
  for (const each of [file, "page_tables.js", ...files]) cpSync(join(SITE, each), join(site, each));
  const code = readFileSync(join(site, file), "utf8");
  assert.ok(code.includes(right), `the seed ${name} has no place`);
  writeFileSync(join(site, file), code.replace(right, wrong));
  return of(site, file);
}

test("a reader with no bound, or with another fault, is seen", async () => {
  const unbounded = await seeded("unbounded", "link.js", "length > most", "false");
  await assert.rejects(assertRead(unbounded), { name: "AssertionError", message: /^bomb_unfinished/ });
  assert.ok(await unpackedOf(unbounded) > 100 * programBytes);
  const seeds = [
    ["length", "fragment.length > constants.linkChars", "false"],
    ["text", "fatal: true", "fatal: false"],
    ["rank", "refusal[one].rank - refusal[other].rank", "refusal[other].rank - refusal[one].rank"],
    ["more", "pieces.length > 2", "false"],
    ["any_board", "each].marker === marker.slice(1)", "each].marker !== marker.slice(1)"],
  ];
  for (const [name, right, wrong] of seeds) {
    const other = await seeded(name, "link.js", right, wrong);
    await assert.rejects(async () => {
      await assertRead(other);
      await check(other, tables, `${FRAGMENTS.plain}.`);
    }, assert.AssertionError, name);
  }
});

test("links changed at random are refused, or are the texts that they hold", async () => {
  const random = madeRandom(20_261_231);
  const met = new Map();
  for (let i = 0; i < 3000; i++) {
    const reading = await check(link, tables, changed(random));
    met.set(reading, (met.get(reading) ?? 0) + 1);
  }
  // Each reading there is was met, so the changes reach behind every check.
  assert.deepEqual([...met.keys()].sort(), ["no_program", "two_texts", ...Object.keys(tables.refusal)].sort());
});

// The page's side of a link that is opened, and what it did.
function madeVisit({ madeOpening }, last) {
  const did = [];
  let fragment = "";
  let shown;
  let held;
  const follow = madeOpening({
    fragment: () => fragment, shown: () => shown,
    last() { visit.atLast?.(); return last; },
    hold(link, texts) { held = link; did.push(`hold ${link} ${texts.program}`); },
    show() { shown = held; did.push("show"); },
    begin: () => did.push("begin"), say: (text) => did.push(text === "" ? "silence" : text),
  });
  const go = (to) => { fragment = to; return follow(); };
  const visit = { go, did: () => did.splice(0), leave: () => { shown = undefined; } };
  return visit;
}

test("a link is followed when the page begins and whenever the address changes", async () => {
  const opening = await of(SITE, "opening.js");
  const [A, B, damaged] = ["tp..eA", "tp..eQ", "tp..e"];
  const { go, did, leave } = madeVisit(opening);
  await go(A);
  // The page's own program does not begin beneath it.
  assert.deepEqual(did(), [`hold ${A} x`, "show"]);
  await go("guide");
  assert.deepEqual(did(), []);
  await go(damaged);
  assert.match(did().join(), /^The link is damaged/);
  // Back at the link that is shown, what was said of the other is gone.
  await go(A);
  assert.deepEqual(did(), ["silence"]);
  // What was said of a link that the visitor made stays.
  await go("guide");
  await go(A);
  assert.deepEqual(did(), []);
  leave();
  await go(A);
  assert.deepEqual(did(), [`hold ${A} x`, "show"]);
  // Of two at once the later is shown.
  await Promise.all([go(B), go(FRAGMENTS.plain)]);
  assert.deepEqual(did(), [`hold ${FRAGMENTS.plain} ${PROGRAM}`, "show"]);

  // With no link, and with one that is refused, the page begins as it does, once.
  const plainly = madeVisit(opening);
  await Promise.all([plainly.go("begin"), plainly.go("guide")]);
  assert.deepEqual(plainly.did(), ["begin"]);
  for (const [id, reading] of Object.entries({ one_longer: "too_long", later_form: "unknown_form", image: "not_text", bomb: "text_too_long" })) {
    const refused = madeVisit(opening);
    await refused.go(FRAGMENTS[id]);
    const [begun, said] = refused.did();
    assert.equal(begun, "begin");
    assert.match(said, /^The link[^\n]*\.$/, reading);
  }
  // A link's program that the visitor changed is at hand, and is not shown unasked.
  const later = madeVisit(opening, B);
  await later.go("guide");
  assert.deepEqual(later.did(), ["begin", `hold ${B} y`]);
  await later.go(damaged);
  await later.go("");
  assert.equal(later.did().at(-1), "silence");
  // It does not take the place of one that came while it was read.
  const both = madeVisit(opening, B);
  let other;
  both.atLast = () => { other = both.go(A); };
  await both.go("guide");
  await other;
  assert.deepEqual(both.did(), ["begin", `hold ${A} x`, "show"]);
});

test("a shared link holds the texts as they are, and goes when they change", async () => {
  const { madeSharing } = await of(SITE, "sharing.js");
  const [button, field, told] = [new Plain(), new Plain(), new Plain()];
  Object.assign(field, { focus: () => field.dispatchEvent(new Event("focus")), select() { this.isSelected = true; } });
  let copied = true;
  let texts = { board: "interstate75w", project: PROJECT, program: PROGRAM };
  globalThis.document = { execCommand: (command) => copied && command === "copy" && field.isSelected };
  const sharing = madeSharing({ button, field, told, address: () => "http://page.example/dir/?from=1#tp..eA", texts: () => texts });
  const press = async (meanwhile = () => {}) => {
    button.dispatchEvent(new Event("click"));
    meanwhile();
    await new Promise((resolve) => setTimeout(resolve, 100));
  };
  await press();
  const [address, fragment] = field.value.split("#");
  assert.equal(address, "http://page.example/dir/");
  assert.deepEqual(await link.read(fragment), texts);
  assert.equal(field.hidden, false);
  assert.match(told.textContent, /^Copied\./);
  sharing.forget();
  assert.deepEqual([field.hidden, told.textContent], [true, ""]);
  // A browser that copies nothing leaves it to the visitor's hand.
  copied = false;
  await press();
  assert.match(told.textContent, /^Copy this link\./);
  // A change while the link is made: it is of texts that are there no more.
  await press(() => sharing.forget());
  assert.deepEqual([field.hidden, told.textContent], [true, ""]);
  texts = "too long";
  await press();
  assert.deepEqual([field.hidden, told.textContent], [true, "too long"]);
});

// The desk of the site over this storage, with two examples or the steps of a tutorial, each of
// which has its own way back, and stand-ins for its page.
function madePage({ madeDesk }, storage, steps) {
  const names = steps ?? ["blink", "switch", "shared"];
  const back = new Plain("Put the example back");
  const backs = new Map(names.map((name) => [name, steps === undefined ? back : new Plain("Put it back")]));
  const places = new Map(names.map((name) => [name, Object.fromEntries(["program", "project"].map((kind) => {
    const place = new Plain();
    place.append(new Plain(name === "shared" ? "" : `${name}\n`));
    return [kind, place];
  }))]));
  globalThis.document = { createElement: () => new Plain() };
  const told = [];
  const desk = madeDesk(names, {
    place: (name, kind) => places.get(name)[kind], back: (name) => backs.get(name), storage,
    changed: (name) => told.push(["changed", name]), replaced: (name) => told.push(["replaced", name]), run: (name) => told.push(["run", name]),
  });
  const type = (program, name = desk.name()) => {
    const field = places.get(name).program.children[1];
    field.value = program;
    field.dispatchEvent(new Event("input"));
  };
  const press = (name = desk.name()) => backs.get(name).dispatchEvent(new Event("click"));
  const inks = () => ({ program: places.get(desk.name()).program.children[0] });
  const texts = () => desk.texts(desk.name());
  return { desk, texts, type, press, back, backs, inks, told };
}
function madeStorage() {
  const items = new Map();
  return { getItem: (key) => items.get(key) ?? null, setItem: (key, value) => void items.set(key, value) };
}

// Shows what a link holds, as the page does it.
function open(desk, link, texts) {
  desk.hold(link, texts);
  desk.choose("shared");
}

function assertKept(code) {
  const storage = madeStorage();
  const one = { project: "p1", program: "one" };
  const two = { project: "p2", program: "two" };
  const { desk, texts, type, press, back } = madePage(code, storage);
  assert.ok(desk.isShipped("blink"));
  type("mine");
  open(desk, "tp.one", one);
  // What a link brought is no text of the site's, which alone runs unasked.
  assert.deepEqual([desk.name(), texts(), desk.isShipped("shared"), desk.isOfLink(), back.hidden], ["shared", one, false, true, true]);
  assert.deepEqual([desk.link(), desk.lastLink()], ["tp.one", undefined]);
  desk.choose("blink");
  assert.deepEqual([texts().program, desk.link()], ["mine", undefined]);
  // A change to a link's program goes back to it, and is found again behind it.
  desk.choose("shared");
  type("one of mine");
  assert.deepEqual([desk.isShipped("shared"), desk.isOfLink(), back.textContent], [false, false, "Put the link's program back"]);
  open(desk, "tp.two", two);
  assert.deepEqual([texts(), back.hidden], [two, true]);
  type("two of mine");
  open(desk, "tp.one", one);
  assert.equal(texts().program, "one of mine");
  press();
  assert.deepEqual([texts(), desk.isOfLink(), back.textContent], [one, true, "Take my text again"]);
  // Every end of a line is one in an editor, and that is no change.
  open(desk, "tp.ends", { project: "a\r\nb", program: "c\rd" });
  assert.deepEqual([texts(), desk.isOfLink()], [{ project: "a\nb", program: "c\nd" }, true]);
  // The page loaded again: at its own address with the visitor's example, and at the
  // link with what was put aside.
  const again = madePage(code, storage);
  assert.deepEqual([again.desk.name(), again.texts().program, again.desk.lastLink()], ["blink", "mine", "tp.two"]);
  open(again.desk, "tp.one", one);
  assert.deepEqual(again.texts(), one);
  again.press();
  assert.equal(again.texts().program, "one of mine");
  open(again.desk, "tp.two", two);
  assert.equal(again.texts().program, "two of mine");
  // What another page of the site keeps, for the same file as here, is no example and no link.
  const step = madePage(code, storage, ["steps/2/blink"]);
  assert.equal(step.texts().program, "steps/2/blink");
  step.type("a step of mine");
  assert.equal(step.desk.lastLink(), "tp.one");
  const third = madePage(code, storage);
  assert.deepEqual([third.desk.name(), third.texts().program, third.desk.lastLink()], ["blink", "mine", "tp.one"]);
}

test("a link's program takes the place of no text of the visitor's, and does not run unasked", async () => {
  assertKept(await of(SITE, "desk.js"));
  const files = ["editor.js", "link.js", "page_tables.js", "paint.js", "text.js", "texts.js"];
  const seeds = [
    ["runs", "!isShared(exampleOf(name)) && ", ""],
    ["over", "ofLink.key = link;", ""],
    ["step", "kept.last(isLink)", "kept.last((last) => !names.includes(last))"],
  ];
  for (const [name, right, wrong] of seeds) {
    const code = await seeded(name, "desk.js", right, wrong, ...files);
    assert.throws(() => assertKept(code), assert.AssertionError, name);
  }
});

// Two steps in one page: each has its own text and its own way back, whichever of them runs.
function assertApart(code) {
  const storage = madeStorage();
  const [one, two] = ["a/1/light", "a/2/light"];
  const { desk, type, press, backs, told } = madePage(code, storage, [one, two]);
  type("mine", two);
  assert.deepEqual([desk.name(), desk.isShipped(one), desk.isShipped(two)], [one, true, false]);
  assert.deepEqual([backs.get(one).hidden, backs.get(two).hidden], [true, false]);
  type("mine too", one);
  press(two);
  assert.deepEqual([desk.texts(one).program, desk.texts(two).program], ["mine too", two]);
  press(two);
  assert.deepEqual(told, [["changed", two], ["changed", one], ["replaced", two], ["replaced", two]]);
  // The page loaded again has both, and the way back of both.
  const again = madePage(code, storage, [one, two]);
  assert.deepEqual([one, two].map((name) => [again.desk.texts(name).program, again.backs.get(name).hidden]), [["mine too", false], ["mine", false]]);
}

test("a step keeps its own text and its way back, whichever step runs", async () => {
  assertApart(await of(SITE, "desk.js"));
  const files = ["editor.js", "link.js", "page_tables.js", "paint.js", "text.js", "texts.js"];
  const seeds = [
    ["told_shown", "page.changed(example.name,", "page.changed(shown.name,"],
    ["back_shown", "page.back(shown.name) === back", "true"],
    ["not_offered", "offerBack(ofButton(back));", ""],
  ];
  for (const [name, right, wrong] of seeds) {
    const code = await seeded(name, "desk.js", right, wrong, ...files);
    assert.throws(() => assertApart(code), assert.AssertionError, name);
  }
});

test("whatever a link's program is made of, it is shown whole", async () => {
  const { desk, texts: shown, inks } = madePage(await of(SITE, "desk.js"), madeStorage());
  for (const sign of ["\u0001", "\n", "x ", "\u202e\n", "(*"]) {
    const texts = { project: sign.repeat(projectBytes / 4), program: sign.repeat(programBytes / Buffer.byteLength(sign)) };
    desk.hold("tp.many", texts);
    desk.choose("shared");
    assert.deepEqual(shown(), texts);
    // Its lines are drawn one below another, with no sign between them.
    assert.equal(inks().program.textContent, texts.program.replaceAll("\n", ""));
  }
});
