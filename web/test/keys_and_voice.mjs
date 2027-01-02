// SPDX-License-Identifier: BSD-2-Clause
//
// The page for a visitor who has a keyboard alone, or does not see the board: the keys of
// the editor, and what a screen reader is given to say:
//
//	node --test keys_and_voice.mjs
//
// SITE is the site's directory and WORK a directory of this test's own, in the
// environment.

import assert from "node:assert/strict";
import { mkdirSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { Plain, Stand } from "./elements.mjs";
import { seeded } from "./seeded.mjs";

const { SITE, WORK } = process.env;
const ofSite = (name) => import(pathToFileURL(join(SITE, name)));
const editors = await ofSite("editor.js");
const { madeHands } = await ofSite("hands.js");
const { paintedProject } = await ofSite("paint.js");
const tellers = await ofSite("teller.js");
const { colorNamed, often } = tellers;
mkdirSync(WORK, { recursive: true });

// An editor of the text, and the field that the browser has for it.
function editorOf(text, { madeEditor } = editors) {
  globalThis.document = { createElement: () => new Plain(), activeElement: undefined };
  const place = new Plain();
  place.append(new Plain(text));
  const did = [];
  const editor = madeEditor(place, "The text", paintedProject, () => did.push("changed"), () => did.push("run"));
  const field = place.children[1];
  const press = (key, more = {}) => {
    const event = Object.assign(new Event("keydown", { cancelable: true }), { key, ...more });
    field.dispatchEvent(event);
    return event.defaultPrevented;
  };
  return { editor, field, press, did };
}

function assertKeysLeft(made) {
  const { field, press, did } = editorOf("led = 1\n", made);
  for (const more of [{}, { shiftKey: true }]) assert.equal(press("Tab", more), false, "the Tab key stays in the editor");
  for (const key of ["Escape", "Enter", "a", "ArrowDown", "PageUp"]) assert.equal(press(key), false, key);
  assert.deepEqual([field.value, did], ["led = 1", []]);
  assert.deepEqual([press("Enter", { ctrlKey: true }), press("Enter", { metaKey: true })], [true, true]);
  assert.deepEqual(did, ["run", "run"]);
}

test("the editor leaves the browser its keys, Tab among them, but the one for Run", async () => {
  assertKeysLeft();
  const right = 'if (event.key !== "Enter"';
  const keepsTab = await seeded("editor.js", "keeps_tab", right, `if (event.key === "Tab") event.preventDefault();\n${right}`);
  assert.throws(() => assertKeysLeft(keepsTab), /the Tab key stays in the editor/);
});

test("the page tells of the editor's keys, and nothing in it is out of the Tab key's way", () => {
  const page = readFileSync(join(SITE, "index.html"), "utf8");
  const [, keys] = /<p [^>]*id="keys">([^<]*)</.exec(page);
  assert.match(keys, /Tab/);
  assert.match(keys, /Ctrl\+Enter/);
  assert.equal(editorOf("").field.attributes.get("aria-describedby"), "keys");
  assert.doesNotMatch(page, /tabindex="-/);
  // What is not a control of the browser's own is worked by one that is.
  assert.match(page, /<div id="grip" data-part="potentiometer" hidden><\/div>/);
  assert.match(page, /<input id="turn" type="range"/);
});

test("the caret's line is known while the field has the focus", () => {
  const { editor, field } = editorOf("[devices]\nled = 1\nknob = 2\n");
  field.selectionStart = 14;
  assert.equal(editor.lineOfCaret(), undefined);
  document.activeElement = field;
  assert.equal(editor.lineOfCaret(), "led = 1");
  field.selectionStart = 18;
  assert.equal(editor.lineOfCaret(), "knob = 2");
});

test("a slider says its value as it is written, not its own number", () => {
  const [key, knob, slider, label] = [new Stand(), new Stand(), new Stand(), new Stand()];
  const dials = ["temperature", "humidity"].map((of) => ({ of, slider: new Stand(), label: new Stand(), told: new Stand() }));
  const hands = madeHands({ keys: [key], knob, slider, label, dials, clap: new Stand(), picture: { press() {}, turn() {} }, does() {} });
  hands.place([{ part: "potentiometer" }, { part: "dht22" }], [true, true]);
  const values = () => [slider, ...dials.map((dial) => dial.slider)].map((each) => each.getAttribute("aria-valuetext"));
  assert.deepEqual(values(), ["50 %", "21.0 \u00b0C", "45.0 %"]);
  slider.valueAsNumber = 255;
  slider.tell("input", 0);
  dials[0].slider.valueAsNumber = -35;
  dials[0].slider.tell("input", 0);
  assert.deepEqual(values(), ["100 %", "-3.5 \u00b0C", "45.0 %"]);
});

const FRAME_MS = 16;

// A teller of a board with these parts, and everything that it had said with its time.
function told(parts, made = tellers) {
  let now = 0;
  let list = "";
  const said = [];
  const teller = made.madeTeller({ now: () => now, speak: (text) => said.push({ now, text }), list: (text) => { list = text; } });
  teller.place(parts.map((part) => ({ part, name: `a ${part}` })));
  return {
    teller, said,
    texts: () => said.splice(0).map(({ text }) => text),
    list: () => list,
    // Goes on for so long, with work at each frame, which is given the time.
    pass(ms, work = () => {}) {
      for (const end = now + ms; now < end;) {
        now += FRAME_MS;
        if (Math.floor(now / 1000) > Math.floor((now - FRAME_MS) / 1000)) teller.second();
        work(now);
      }
    },
  };
}

// A light that goes on and off in so many milliseconds each, with the frame in between
// that shows a share of it.
function blinks(teller, half) {
  let last = 0;
  return (now) => {
    const next = Math.floor(now / half) % 2;
    if (next !== last) teller.show(0, now % half < FRAME_MS ? 0.4 : next);
    if (now % half >= FRAME_MS) last = next;
  };
}

// The frame in which the light goes on is the last before a second is over.
function assertNoShareOfAFrame(made) {
  const { teller, pass, list } = told(["light"], made);
  pass(FRAME_MS * 63, (now) => teller.show(0, now < 992 ? 0 : 0.4));
  assert.equal(list(), "A light is off.");
}

function assertFollowed(made) {
  const { teller, pass, texts, list, said } = told(["light", "screen"], made);
  let row = 0;
  const light = blinks(teller, 250);
  pass(60_000, (now) => {
    light(now);
    teller.show(1, Uint8Array.of(1, row++ % 2));
    teller.wrote([`${now} ms`]);
  });
  assert.ok(said.length <= 2, `${said.length} sayings in a minute`);
  assert.match(texts().join(" "), /A light changes 4 times a second\. A screen changes its picture many times a second\./);
  assert.equal(list(), "A light changes 4 times a second. A screen changes its picture many times a second.");
  // The light rests, and that is news.
  teller.show(0, 1);
  pass(10_000);
  assert.ok(texts().join(" ").includes("A light is on."));
}

test("what changes many times a second is said once, and what is short is not lost", async () => {
  assertFollowed();
  assertNoShareOfAFrame();
  assertPressSeen();
  const seeds = [
    [assertFollowed, "no change goes on", "|| times.length < IN_A_ROW", "|| true"],
    [assertFollowed, "said again and again", "source.said = saying;", ""],
    [assertNoShareOfAFrame, "a share of one frame", "const SHARE_MS = 100;", "const SHARE_MS = 0;"],
    [assertPressSeen, "a short press unsaid", "missed === undefined ?", "true ?"],
  ];
  for (const [check, what, right, wrong] of seeds) {
    const made = await seeded("teller.js", what.replaceAll(" ", "_"), right, wrong);
    assert.throws(() => check(made), assert.AssertionError, what);
  }
});

// A light that is on only as long as the button is down.
function assertPressSeen(made) {
  const { teller, pass, texts } = told(["light"], made);
  pass(5000);
  texts();
  for (let press = 0; press < 4; press++) {
    for (const lit of [1, 0]) {
      teller.hand();
      teller.show(0, lit);
      pass(256);
    }
    pass(5000);
    assert.deepEqual(texts(), ["A light is on. A light is off."]);
  }
}

test("a few lines at once are read out, and are no program that writes on and on", () => {
  const { teller, pass, texts } = told([]);
  teller.say(["Running."]);
  for (const line of ["1", "2", "3"]) {
    teller.wrote([line]);
    pass(FRAME_MS);
  }
  pass(10_000);
  assert.deepEqual(texts(), ["Running.", "Below the board: 1 2 3"]);
});

// Another saying comes when the one before has been read out, but for the page's own.
function assertPaced(made) {
  const { teller, pass, said } = told(["light"], made);
  let presses = 0;
  pass(60_000, (now) => {
    if (now % 480 !== 0) return;
    teller.hand();
    teller.show(0, ++presses % 2);
    if (presses % 7 === 0) teller.wrote(["a line that the program writes at the press of a button"]);
  });
  assert.ok(said.length > 5);
  said.slice(1).forEach(({ now }, i) => assert.ok(now - said[i].now > 60 * said[i].text.length, `at ${now} ms, after ${said[i].text}`));
}

test("a saying waits until the one before it has been read out", async () => {
  assertPaced();
  const hasty = await seeded("teller.js", "hasty", "if (page.now() < quietUntil)", "if (false)");
  assert.throws(() => assertPaced(hasty), assert.AssertionError);
});

test("each press of a hand is answered, however many come in a row", () => {
  const { teller, pass, texts } = told(["light"]);
  pass(5000);
  assert.deepEqual(texts(), ["A light is off."]);
  for (const [lit, word] of [[1, "on"], [0, "off"], [1, "on"], [0, "off"], [1, "on"]]) {
    teller.hand();
    teller.show(0, lit);
    pass(4000);
    assert.deepEqual(texts(), [`A light is ${word}.`]);
  }
});

test("the page's own words come at once, and what the program wrote before is not read out", () => {
  const { teller, pass, texts } = told([]);
  teller.wrote(["old"]);
  teller.say(["Stopped."]);
  assert.deepEqual(texts(), ["Stopped."]);
  pass(20_000);
  assert.deepEqual(texts(), []);
  // The same line again is news.
  for (let i = 0; i < 2; i++) {
    teller.wrote(["pressed"]);
    pass(7000);
    assert.deepEqual(texts(), ["Below the board: pressed"]);
  }
  teller.wrote(["1", "2", "3", "4"]);
  pass(7000);
  assert.deepEqual(texts(), ["Below the board: 2 3 4"]);
  teller.say(Array(50).fill("x"));
  assert.deepEqual(texts(), ["x x x x x x More of it stands below the board."]);
});

test("a dimmed light is said by its share, which wavers from frame to frame", () => {
  const { teller, pass, texts, list } = told(["light"]);
  pass(20_000, (now) => teller.show(0, 0.25 + (now % 32 === 0 ? 0.003 : -0.003)));
  assert.deepEqual(texts(), ["A light is at 25 % of its brightness."]);
  teller.show(0, 0.5);
  pass(2000);
  assert.equal(list(), "A light is at 50 % of its brightness.");
  // Nearly off is not off.
  teller.show(0, 0);
  teller.show(0, 0.02);
  pass(8000);
  assert.equal(list(), "A light is at 2 % of its brightness.");
});

test("what a part shows is said in words", () => {
  const { teller, pass, list } = told(["buzzer", "strip", "screen", "button"]);
  assert.equal(list(), "A buzzer is silent. A strip is dark. A screen is dark.");
  const [red, green, blue, dark] = [[255, 0, 0], [0, 40, 0], [0, 0, 9], [0, 0, 0]];
  const strip = (...colors) => {
    teller.show(1, Uint8Array.from(colors.flat()));
    pass(6000);
    return list().split(". ")[1];
  };
  teller.show(0, 440.2);
  teller.show(2, Uint8Array.of(0, 1));
  assert.equal(strip(red, red, dark), "A strip shows 2 red, 1 dark");
  assert.equal(list(), "A buzzer plays 440 Hz. A strip shows 2 red, 1 dark. A screen shows a picture.");
  assert.equal(strip(red, red), "A strip is red");
  assert.equal(strip(red, green, blue, dark, red), "A strip shows many colors");
  assert.deepEqual([[255, 100, 0], [255, 255, 0], [0, 200, 255], [128, 0, 255], [255, 0, 128], [255, 0, 10], [90, 100, 80]].map(colorNamed),
    ["orange", "yellow", "cyan", "purple", "pink", "red", "white"]);
  assert.deepEqual([20, 250, 700, 1400, 4000].map(often), ["many times a second", "4 times a second", "every second", "every second", "every 4 seconds"]);
  teller.place([]);
  assert.equal(list(), "The parts show nothing now.");
});

for (const [part, leds] of [["panel", 64 * 32], ["matrix", 25]]) test(`a ${part} is a picture and not a row of LEDs, and a fire on it is said once`, () => {
  const { teller, pass, list, said } = told([part]);
  const picture = (...colors) => Uint8Array.from({ length: 3 * leds }, (_, i) => colors[Math.floor(i / 3) % colors.length][i % 3]);
  assert.equal(list(), `A ${part} is dark.`);
  teller.show(0, picture([255, 0, 0]));
  pass(1000);
  assert.equal(list(), `A ${part} is red.`);
  teller.show(0, picture([255, 0, 0], [0, 0, 255]));
  pass(1000);
  assert.equal(list(), `A ${part} shows a picture.`);
  pass(10_000);
  said.splice(0);
  pass(60_000, (now) => teller.show(0, picture([255, 0, 0], [now % 200, 0, 0])));
  assert.equal(list(), `A ${part} changes its picture many times a second.`);
  assert.ok(said.length <= 2, `${said.length} sayings in a minute`);
});
