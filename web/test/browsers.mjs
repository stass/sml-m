// SPDX-License-Identifier: BSD-2-Clause
//
// The page as a visitor has it, in three browser engines at once, each wide and narrow:
//
//	node --test --test-force-exit browsers.mjs
//
// SITE is the site's directory and PLAYWRIGHT that of playwright-core, in the
// environment.  An engine that is not here is a test that was skipped, with the reason.
// Each drive has a browser with nothing kept in it, and ends with a look at what the page
// asked for, by HTTP: all of that goes to internet.mjs.  The run is ended by force, so that
// a browser that answers no more holds it no longer than its time.

import assert from "node:assert/strict";
import { test } from "node:test";
import { setTimeout as sleep } from "node:timers/promises";
import { examples } from "../build/examples.ts";
import { pages, sections } from "../build/guide.ts";
import { stepsOf } from "../build/steps.ts";
import { BOARDS, filesOfBoard, firstScreen } from "./budget.mjs";
import { madeInternet, PAGE } from "./internet.mjs";
import { ENGINES, engineOf } from "./visitor.mjs";

const { SITE, PLAYWRIGHT } = process.env;
const WIDE = { width: 1440, height: 1000 };
const NARROW = { width: 390, height: 844 };

const FIELD = ".sheet:not([hidden]) .program textarea";
const PROJECT = ".sheet:not([hidden]) .project textarea";
const tab = (name) => `[data-example="${name}"]`;
// The caret stands behind the last letter, and there these two go: a light that is on and
// stays on, in place of one that blinks, and a mistake.
const STEADY = "\nfun main {led : Pin.output} = (Pin.set (led, true); Process.sleep (Time.fromSeconds 60))";
const MISTAKE = "\nval wrong = not 1";

const CAME = "This program came in a link. Read it, then press Run.";

const says = (visitor, words) =>
  visitor.until(words, (words) => document.getElementById("out").textContent.includes(words), words);

// How bright the light on the breadboard is drawn, from 0 to 1.
const BRIGHTNESS = () => Number(document.querySelector('[data-part="light"] .glow').getAttribute("opacity"));

// How bright it was in turn, once for each change: for so long, or until there are so many.
async function lightFor(visitor, milliseconds, most = Infinity) {
  const seen = [];
  for (const end = performance.now() + milliseconds; performance.now() < end && seen.length < most; await sleep(30)) {
    const now = await visitor.ask(BRIGHTNESS);
    if (now !== seen.at(-1)) seen.push(now);
  }
  return seen;
}
async function lightComes(visitor, least, most) {
  for (const end = performance.now() + 20_000; performance.now() < end; await sleep(30)) {
    const now = await visitor.ask(BRIGHTNESS);
    if (now >= least && now <= most) return;
  }
  assert.fail(`never comes: a light from ${least} to ${most}`);
}

// The browser asks for a file of this name.
async function isAsked(internet, name) {
  for (const end = performance.now() + 20_000; performance.now() < end; await sleep(30)) {
    if (internet.files.some((file) => name.test(file))) return;
  }
  assert.fail(`never asked for: ${name}`);
}

// The program that was asked for runs.  What the one before it said stands there until
// then, so after another that ran a part tells the two apart.
const runs = (visitor, part = "") => visitor.until(`a program that runs with ${part || "its parts"}`, (part) => {
  const go = document.getElementById("go");
  const said = document.getElementById("out").textContent;
  return go.textContent === "Stop" && go.ariaDisabled === "false" && said.startsWith("Running") && said.includes(part);
}, part);

async function blinks(visitor) {
  await runs(visitor);
  assert.equal((await lightFor(visitor, 10_000, 5)).length, 5, "the light does not blink");
}
async function isSteady(visitor) {
  await runs(visitor);
  await lightComes(visitor, 1, 1);
  assert.deepEqual(await lightFor(visitor, 800), [1]);
}
async function isStopped(visitor) {
  assert.equal(await visitor.text("go"), "Run");
  assert.deepEqual(await lightFor(visitor, 400), [0]);
}

// The mistake is said and marked at the line where it was typed, the last one that has it.
async function isMarked(visitor, mistake) {
  await says(visitor, "blink.sml:");
  const { line, marked, said } = await visitor.ask((field, mistake) => ({
    line: document.querySelector(field).value.split("\n").findLastIndex((line) => line.includes(mistake)) + 1,
    marked: [...document.querySelectorAll(".sheet:not([hidden]) .program pre > *")]
      .flatMap((line, i) => (line.classList.contains("bad") ? [i + 1] : [])),
    said: document.getElementById("out").textContent,
  }), FIELD, mistake);
  assert.deepEqual(marked, [line]);
  assert.match(said, new RegExp(`blink\\.sml:${line}[:.]`));
}

// What has the focus, by its name in the page.
const FOCUS = () => {
  const { dataset, id, localName, parentElement } = document.activeElement;
  return dataset.example ?? (id !== "" ? id : localName === "textarea" ? parentElement.parentElement.className : localName);
};

// How many lines and letters of the text are behind the caret.
const BEHIND_CARET = (field) => {
  const { value, selectionStart } = document.querySelector(field);
  const rest = value.slice(selectionStart);
  return [rest.split("\n").length - 1, rest.length];
};
// Puts the caret behind the text's last letter, by keys, since each engine has a place of
// its own for it in a text that gets the focus.
async function goToEnd(visitor) {
  const [lines] = await visitor.ask(BEHIND_CARET, FIELD);
  for (let i = 0; i < lines; i++) await visitor.press("ArrowDown");
  const [, letters] = await visitor.ask(BEHIND_CARET, FIELD);
  for (let i = 0; i < letters; i++) await visitor.press("ArrowRight");
  assert.deepEqual(await visitor.ask(BEHIND_CARET, FIELD), [0, 0]);
}
async function clickInText(visitor) {
  await visitor.click(FIELD);
  assert.equal(await visitor.ask(FOCUS), "program", "a click in the text does not go into it");
  await goToEnd(visitor);
}

async function firstVisit(visitor, internet) {
  await visitor.open(PAGE);
  await blinks(visitor);
  await isAsked(internet, /^compiler_worker\.js$/);
  const before = internet.files.slice(0, internet.files.indexOf("compiler_worker.js"));
  // A browser without a window asks for no icon.
  assert.deepEqual(new Set([...before, "mark.svg"]), new Set(firstScreen(SITE)));
  // The tables are the page's and its worker's, and nothing else comes twice.
  const again = before.filter((name, i) => before.indexOf(name) < i);
  assert.ok(again.length === 0 || again.join() === "page_tables.js", `asked for again: ${again}`);
}

async function everyExample(visitor, internet) {
  await visitor.open(PAGE);
  const names = await visitor.ask(() =>
    [...document.querySelectorAll("#tabs button:not([hidden])")].map(({ dataset }) => dataset.example));
  assert.ok(names.length > 7);
  const chosen = new Set();
  for (const name of names) {
    await visitor.click(tab(name));
    await runs(visitor);
    chosen.add(examples.find((example) => example.name === name).board);
    const early = BOARDS.filter((board) => !chosen.has(board)).flatMap((board) => filesOfBoard(SITE, board))
      .filter((file) => internet.files.includes(file));
    assert.deepEqual(early, [], "asked for with no program for its board");
    // The parts as they are drawn from here on, and not what a hand's own part shows of it.
    // A panel is a canvas, whose elements stay as they are: there the dots have to change.
    await visitor.ask(() => {
      const drawn = document.querySelector("#board .drawn:not([hidden])");
      const canvas = drawn.querySelector("canvas");
      const dots = () => canvas?.toDataURL();
      const before = dots();
      globalThis.hasChanged = () => changes > 0 || dots() !== before;
      globalThis.changes = 0;
      globalThis.watcher?.disconnect();
      globalThis.watcher = new MutationObserver((records) => { changes += records.length; });
      watcher.observe(drawn.querySelector("svg"), { subtree: true, childList: true, attributeFilter: ["d", "fill", "opacity"] });
    });
    const hands = await visitor.ask(() => ["key", "other-key", "turn", "temperature", "humidity"].filter((id) => document.getElementById(id).checkVisibility()));
    for (const id of hands) await visitor.click(`#${id}`, id.endsWith("key") ? 0.5 : 0.8);
    await visitor.until(`something new in the picture of ${name}`, () => hasChanged());
    await visitor.ask(() => { watcher.disconnect(); });
    assert.ok(await visitor.ask(() => document.documentElement.scrollWidth <= innerWidth), `${name} is wider than the window`);
    assert.equal(await visitor.text("go"), "Stop");
    await visitor.click("#go");
    await says(visitor, "Stopped.");
    await isStopped(visitor);
  }
  // From the last board back to the first.
  await visitor.click(tab(names[0]));
  await blinks(visitor);
  assert.ok(await visitor.ask(() => document.querySelector('[data-part="light"]').checkVisibility()));
}

async function pressAndSlider(visitor) {
  await visitor.open(PAGE);
  await visitor.click(tab("switch"));
  await runs(visitor, "a button");
  await visitor.down("#key");
  await lightComes(visitor, 1, 1);
  await visitor.up();
  // A press that follows at once is to the program the same one.
  await sleep(200);
  await visitor.click("#key");
  await lightComes(visitor, 0, 0);
  await visitor.click(tab("dimmer"));
  await runs(visitor, "a knob");
  await visitor.click("#turn", 0.25);
  await lightComes(visitor, 0.15, 0.35);
  await visitor.click("#turn", 0.75);
  await lightComes(visitor, 0.65, 0.85);
}

// From here on the page keeps each picture of the micro:bit's LEDs: those that are lit, each
// by its column and its row.  A test that looks now and
// then may miss one, and the snake that leaves at one side is back at the other.
const KEEP_LIT = () => {
  const face = document.querySelector(".face");
  const look = () => [...face.querySelectorAll(".glow")]
    .flatMap((glow, led) => (Number(glow.getAttribute("opacity")) > 0 ? [[led % 5, Math.floor(led / 5)]] : []));
  globalThis.keptLit?.watcher.disconnect();
  const pictures = [look()];
  const watcher = new MutationObserver(() => pictures.push(look()));
  watcher.observe(face, { subtree: true, attributeFilter: ["opacity"] });
  globalThis.keptLit = { pictures, watcher };
};
const KEPT_LIT = () => globalThis.keptLit.pictures;

// The first of these ways in which the snake, which is three LEDs long or more, has lain since
// KEEP_LIT: each is three LEDs side by side, whatever else is lit with them.
async function snakeLies(visitor, ways) {
  const wayOf = (lit) => Object.keys(ways).find((name) =>
    [0, 1, 2, 3, 4].some((line) => ways[name](line).every((led) => lit.some((one) => String(one) === String(led)))));
  for (const end = performance.now() + 20_000; performance.now() < end; await sleep(20)) {
    const way = (await visitor.ask(KEPT_LIT)).map(wayOf).find((one) => one !== undefined);
    if (way !== undefined) return way;
  }
  assert.fail(`the snake never lies ${Object.keys(ways).join(" or ")}`);
}
const ACROSS = { across: (row) => [[1, row], [2, row], [3, row]] };
const UP_OR_DOWN = { up: (column) => [[column, 2], [column, 1], [column, 0]], down: (column) => [[column, 2], [column, 3], [column, 4]] };

// The snake goes to the right in the middle row.  A turns it to its left, up, and B to its
// right again: the one by a pointer and the other by its key.
async function bothButtons(visitor) {
  await visitor.open(PAGE);
  await visitor.click(tab("snake_leds"));
  await runs(visitor, "a square of 25 LEDs");
  await visitor.ask(KEEP_LIT);
  await snakeLies(visitor, ACROSS);
  await visitor.ask(KEEP_LIT);
  await visitor.click("#key");
  assert.equal(await snakeLies(visitor, UP_OR_DOWN), "up", "the snake goes down");
  await visitor.ask(KEEP_LIT);
  await visitor.press("b");
  await snakeLies(visitor, ACROSS);
}

// The page is there to be seen, and its code is still on the way: a visitor with a slow
// connection presses a control, and the page does it once it can.
async function pressBeforePage(visitor, internet) {
  const comes = internet.holdBack("page.js");
  await visitor.begin(PAGE);
  await visitor.until("the last control of the page", () => document.getElementById("source") !== null);
  for (const name of ["switch", "dimmer", "switch"]) await visitor.click(tab(name));
  await sleep(200);
  assert.equal(await visitor.text("out"), "The board is coming.");
  comes();
  await runs(visitor, "a button");
}

// A press on Run before the visitor can have seen a link's program does not run it.
async function runBeforePage(visitor, internet, another) {
  await visitor.open(PAGE);
  await visitor.click(tab("switch"));
  await runs(visitor, "a button");
  const link = await linkMade(visitor);
  const reader = await another();
  const comes = internet.holdBack("page.js");
  await reader.begin(link);
  await reader.until("the last control of the page", () => document.getElementById("source") !== null);
  await reader.click("#go");
  comes();
  await says(reader, CAME);
  await sleep(500);
  assert.equal(await reader.text("out"), CAME);
}

async function codeThatNeverComes(visitor, internet) {
  internet.change("player.js", changed("./teller.js", "./gone.js"));
  await visitor.open(PAGE);
  await says(visitor, "The board does not run here.");
  // That is what went wrong, and it was meant to.
  assert.deepEqual(internet.strange.splice(0), ["GET /sml-m/gone.js"]);
  await visitor.ask(() => { wrongs.length = 0; });
}

async function editAndMistake(visitor) {
  await visitor.open(PAGE);
  await blinks(visitor);
  await clickInText(visitor);
  await visitor.type(STEADY);
  assert.match(await visitor.text("out"), /^Changed\. Press Run\./);
  await isStopped(visitor);
  await visitor.click("#go");
  await isSteady(visitor);
  await clickInText(visitor);
  await visitor.type(MISTAKE);
  await visitor.click("#go");
  await isMarked(visitor, MISTAKE.trim());
  await isStopped(visitor);
  await visitor.click("#back");
  await blinks(visitor);
  // The mistake of a process that runs is marked as well.
  await visitor.click(tab("restart"));
  await says(visitor, "restart.sml:");
  await visitor.until("a mark in the text", () => document.querySelector('[data-of="restart"] .program .bad') !== null);
}

// A browser that has loaded nothing before opens the link: the program waits for Run, and
// until then its board is not even asked for.
async function waitsForRun(reader, internet, link, text) {
  internet.files.length = 0;
  await reader.open(link);
  await isAsked(internet, /^page_compiler\.assets/);
  await sleep(500);
  assert.equal(await reader.text("out"), CAME);
  assert.equal(await reader.ask((field) => document.querySelector(field).value, FIELD), text);
  await isStopped(reader);
  assert.deepEqual(internet.files.filter((name) => ["board_worker.js", "board.js", ...BOARDS.map((board) => `${board}.wasm`)].includes(name)), []);
}

// The reader's own text of an example stays when the link is opened again.
async function keepsOwnText(reader, link) {
  await reader.click(tab("blink"));
  await blinks(reader);
  await clickInText(reader);
  await reader.type("\n(* mine *)");
  await reader.open("about:blank");
  await reader.open(link);
  await says(reader, CAME);
  await reader.click(tab("blink"));
  await says(reader, "This is your own text. Press Run.");
  assert.match(await reader.ask((field) => document.querySelector(field).value, FIELD), /\(\* mine \*\)$/);
}

// Puts a text in the place of another, by keys.
async function change(visitor, field, right, wrong) {
  await visitor.ask((field, right) => {
    const text = document.querySelector(field);
    const at = text.value.indexOf(right);
    text.focus();
    text.setSelectionRange(at, at + right.length);
  }, field, right);
  await visitor.type(wrong);
}

// What the page says to try does what it says, in its own words.
async function threeToTry(visitor) {
  await visitor.open(PAGE);
  await blinks(visitor);
  const [move, mistake, share] = await visitor.ask(() => [...document.querySelectorAll(".tries li")].map((line) => line.textContent));
  const [, from, to] = / blink\.toml, change (\S+) to (\S+) and press Run/.exec(move);
  await change(visitor, PROJECT, from, to);
  await visitor.click("#go");
  await runs(visitor, `a light on ${to}.`);
  await lightComes(visitor, 1, 1);
  const [, right, wrong] = / Change (\S+) to (\S+) and press Run\. The page marks the line/.exec(mistake);
  await change(visitor, FIELD, right, wrong);
  await visitor.click("#go");
  await isMarked(visitor, `(led, ${wrong})`);
  assert.ok(share.includes(await visitor.text("share")), "no button is called so");
}

async function linkMade(visitor) {
  await visitor.click("#share");
  await visitor.until("a link", () => document.getElementById("told").textContent.includes("link"));
  return visitor.ask(() => document.getElementById("link").value);
}

async function linkMadeAndOpened(visitor, internet, another) {
  await visitor.open(PAGE);
  await blinks(visitor);
  await clickInText(visitor);
  await visitor.type(STEADY);
  const link = await linkMade(visitor);
  const text = await visitor.ask((field) => document.querySelector(field).value, FIELD);
  assert.ok(link.startsWith(`${PAGE}#`), link);
  assert.equal(await visitor.ask(() => globalThis.copied), link, "the link is not copied");
  assert.ok(text.endsWith(STEADY));
  const reader = await another();
  await waitsForRun(reader, internet, link, text);
  await reader.click("#go");
  await isSteady(reader);
  await keepsOwnText(reader, link);
}

// The board of a link is that of its program, whichever the page draws at first.
async function linkOfAnotherBoard(visitor, internet, another) {
  await visitor.open(PAGE);
  await visitor.click(tab("flames"));
  await runs(visitor, "a panel");
  const link = await linkMade(visitor);
  const text = await visitor.ask((field) => document.querySelector(field).value, FIELD);
  const reader = await another();
  await waitsForRun(reader, internet, link, text);
  await reader.click("#go");
  await reader.until("a word of the board", () => /Running|no device/.test(document.getElementById("out").textContent));
  assert.match(await reader.text("out"), /^Running, with a panel of 64 by 32 LEDs on HUB75\./);
  assert.ok(!internet.files.includes("pico.wasm"), "the first board is asked for too");
}

// A tutorial, each of whose steps has its program, its Run and the place of its board.
const TUTORIAL = pages.find(({ at }) => at === "tutorials/a-button-and-a-light/");
const [HELD, SWITCHED] = stepsOf(TUTORIAL);
const inStep = ({ name }, chosen) => `[data-of="${name}"] ${chosen}`;
const fieldOf = (step, kind = "program") => inStep(step, `.${kind} textarea`);
const textIn = (visitor, step) => visitor.ask((field) => document.querySelector(field).value, fieldOf(step));
const saidIn = (visitor, step) => visitor.ask((out) => document.querySelector(out).textContent, inStep(step, ".out"));

const saysIn = (visitor, step, words) =>
  visitor.until(words, (out, words) => document.querySelector(out).textContent.includes(words), inStep(step, ".out"), words);
const runsIn = (visitor, step, part) => visitor.until(`a step that runs with ${part}`, (go, out, part) => {
  const said = document.querySelector(out).textContent;
  return document.querySelector(go).textContent === "Stop" && said.startsWith("Running") && said.includes(part);
}, inStep(step, ".go"), inStep(step, ".out"), part);

// Opens a tutorial, until its programs can be changed and run.
async function openSteps(visitor, { at }) {
  await visitor.open(PAGE + at);
  await visitor.until("steps that run", () => document.body.classList.contains("runs"));
}

// The step's place has the board or else its picture, and never both.
async function hasBoard(visitor, step, isThere) {
  const [board, picture] = await visitor.ask((place) => {
    const shown = (chosen) => document.querySelector(`${place} ${chosen}`)?.checkVisibility() ?? false;
    return [shown("#board"), shown("img")];
  }, inStep(step, ".place"));
  assert.deepEqual([board, picture], [isThere, !isThere], `the board is not where its step is: ${step.name}`);
}
const heightOf = (visitor, step) => visitor.ask((place) => document.querySelector(place).getBoundingClientRect().height, inStep(step, ".place"));
// Runs the step, whose board comes alive in the room of its picture.
async function runInPlace(visitor, step, part) {
  const before = await heightOf(visitor, step);
  await visitor.click(inStep(step, ".go"));
  await runsIn(visitor, step, part);
  assert.ok(Math.abs(await heightOf(visitor, step) - before) <= 1, "the text moves when the board comes alive");
  await hasBoard(visitor, step, true);
  await visitor.until("the whole board in the window", () => {
    const { top, bottom } = document.getElementById("board").getBoundingClientRect();
    return top >= 0 && bottom <= innerHeight;
  });
}

async function stepsInTurn(visitor, internet) {
  await openSteps(visitor, TUTORIAL);
  await sleep(500);
  assert.deepEqual(internet.files.filter((name) => /\.(?:img|wasm)$|_worker\.js$/.test(name)), [], "the board is asked for before Run");
  await hasBoard(visitor, HELD, false);
  await runInPlace(visitor, HELD, "a button");
  await visitor.down("#key");
  await lightComes(visitor, 1, 1);
  await visitor.up();
  await lightComes(visitor, 0, 0);

  // Another step takes the board, and the first one has its picture again.
  await runInPlace(visitor, SWITCHED, "a button");
  await hasBoard(visitor, HELD, false);
  assert.deepEqual([await saidIn(visitor, HELD), await visitor.ask((go) => document.querySelector(go).textContent, inStep(HELD, ".go"))], ["Stopped.", "Run"]);
  await visitor.click("#key");
  await lightComes(visitor, 1, 1);
  assert.deepEqual(internet.files.filter((name) => /compile/.test(name) || /\.(?:img|wasm)$/.test(name)).sort(),
    [`${TUTORIAL.board}.wasm`, `${HELD.name}.img`, `${SWITCHED.name}.img`].sort(), "asked for before a change");

  // A change of the first ends nothing of the second, and one of the second does.
  await change(visitor, fieldOf(HELD), "10)", "20)");
  await saysIn(visitor, HELD, "Changed. Press Run.");
  await isAsked(internet, /^compiler_worker\.js$/);
  await runsIn(visitor, SWITCHED, "a button");
  await change(visitor, fieldOf(SWITCHED), "false)", "true)");
  await saysIn(visitor, SWITCHED, "Changed. Press Run.");
  // The key runs the step in which one types, and the voice says which that is.
  await visitor.press("Control+Enter");
  await runsIn(visitor, SWITCHED, "a button");
  await lightComes(visitor, 1, 1);
  assert.match(await visitor.text("voice"), /^2\. Each press switches the light/);
  const own = await Promise.all([HELD, SWITCHED].map((step) => textIn(visitor, step)));
  await mistakesInStep(visitor, SWITCHED);

  // Both are there when the page is opened again, apart from each other and from other pages.
  await visitor.open(PAGE);
  await blinks(visitor);
  assert.ok(await visitor.ask(() => document.querySelector('[data-example="shared"]').hidden), "a text of another page is taken for a link's");
  await openSteps(visitor, TUTORIAL);
  await saysIn(visitor, SWITCHED, "This is your own text. Press Run.");
  assert.deepEqual(await Promise.all([HELD, SWITCHED].map((step) => textIn(visitor, step))), own);
  await visitor.click(inStep(HELD, ".back"));
  assert.equal(await textIn(visitor, HELD), HELD.program.trimEnd());
  await visitor.click(inStep(SWITCHED, ".go"));
  await runsIn(visitor, SWITCHED, "a button");
  await lightComes(visitor, 1, 1);
}

// The marked line of a step, what is said of it and Run are in the window at once, one below
// another, once the page has gone there.
const showsMistake = (visitor, step) => visitor.until("the marked line above its words and Run", (...chosen) => {
  const [line, out, bar] = chosen.map((each) => document.querySelector(each)?.getBoundingClientRect());
  return line !== undefined && line.top >= 0 && line.bottom <= out.top && out.bottom <= bar.top && bar.bottom <= innerHeight;
}, ...[".bad", ".out", ".act"].map((part) => inStep(step, part)));

// A mistake is said of the file by the name that the text has.  One in the project file, which
// the step has folded, opens that.  Each is taken back.
async function mistakesInStep(visitor, step) {
  await change(visitor, fieldOf(step), "true)", "1)");
  await visitor.press("Control+Enter");
  await saysIn(visitor, step, "light.sml:");
  assert.match(await saidIn(visitor, step), /(?:^|[^/\w])light\.sml:\d+[:.]/);
  await showsMistake(visitor, step);
  await change(visitor, fieldOf(step), "1)", "true)");

  const folded = inStep(step, "summary");
  await visitor.click(folded);
  await change(visitor, fieldOf(step, "project"), "GP15", "GP99");
  await visitor.click(folded);
  await visitor.click(inStep(step, ".go"));
  await saysIn(visitor, step, "light.toml:");
  const isMarked = await visitor.ask((line) => document.querySelector(line)?.checkVisibility() ?? false, inStep(step, ".project .bad"));
  assert.ok(isMarked, "the mark of the mistake is folded away");
  await change(visitor, fieldOf(step, "project"), "GP99", "GP15");
}

// A board with a screen is high, and its thermometer has two sliders, which have their room
// from the start; all of it is in a low window too.
const THERMOMETER = pages.find(({ at }) => at === "tutorials/room-thermometer/");
async function highBoard(visitor) {
  if (await visitor.ask(() => innerWidth > 900)) await visitor.resize(1000, 680);
  await openSteps(visitor, THERMOMETER);
  const step = stepsOf(THERMOMETER).find(({ project }) => project.includes("dht11"));
  await runInPlace(visitor, step, "a thermometer");
  const dots = () => document.querySelector(".dots").getAttribute("d");
  await visitor.until("words on the screen", dots);
  const before = await visitor.ask(dots);
  await visitor.click("#temperature", 0.9);
  await visitor.until("another picture", (before) => document.querySelector(".dots").getAttribute("d") !== before, before);
}

// A program of some 150 lines is higher than any window: Run is in sight at its first line, and
// so is why it ran nothing; the wide board comes into view, and so does a mistake at the other
// end of the text, from either end; and the line that one types in is never under Run.
const GAME = pages.find(({ at }) => at === "tutorials/asteroids-style-game/");
async function longProgram(visitor) {
  if (await visitor.ask(() => innerWidth > 900)) await visitor.resize(1000, 680);
  await openSteps(visitor, GAME);
  const step = stepsOf(GAME).at(-1);
  const goTo = (part, block) => visitor.ask((part, block) => document.querySelector(part).scrollIntoView({ block, behavior: "instant" }), inStep(step, part), block);
  const isInSight = (part) => visitor.ask((part) => {
    const { top, bottom } = document.querySelector(part).getBoundingClientRect();
    return top >= 0 && bottom <= innerHeight;
  }, inStep(step, part));
  await goTo(".sheet", "start");
  assert.ok(await isInSight(".go"), "Run is out of sight of its program");
  await visitor.ask(() => {
    const whole = fetch;
    globalThis.fetch = async () => {
      globalThis.fetch = whole;
      throw new Error("the line is down");
    };
  });
  await visitor.click(inStep(step, ".go"));
  await saysIn(visitor, step, "The program did not come.");
  assert.ok(await isInSight(".out"), "why nothing runs is out of sight");
  await runInPlace(visitor, step, "a panel");
  await change(visitor, fieldOf(step), "heading mod 32)", "heading mod true)");
  await goTo("summary", "center");
  await visitor.click(inStep(step, ".go"));
  await saysIn(visitor, step, "game.sml:");
  await showsMistake(visitor, step);
  await change(visitor, fieldOf(step), "heading mod true)", "heading mod 32)");

  for (let i = 0; i < 40; i++) await visitor.press("ArrowDown");
  await visitor.until("the line that one types in, clear of Run", (field, bar) => {
    const text = document.querySelector(field);
    const { paddingTop, lineHeight } = getComputedStyle(text);
    const lines = text.value.slice(0, text.selectionStart).split("\n").length;
    const end = text.getBoundingClientRect().top + parseFloat(paddingTop) + lines * parseFloat(lineHeight);
    return end <= document.querySelector(bar).getBoundingClientRect().top;
  }, fieldOf(step), inStep(step, ".act"));

  await change(visitor, fieldOf(step), "Time.fromSeconds 2", "Time.fromSeconds true");
  await goTo(".sheet", "start");
  await visitor.click(inStep(step, ".go"));
  await saysIn(visitor, step, "game.sml:");
  await showsMistake(visitor, step);
}

// A browser that cannot run the compiler is found out at the first change, which is then said
// to be built nowhere here; and the steps' own programs run all the same.
async function changeWithoutCompiler(visitor, internet) {
  internet.change("compiler_worker.js", () => 'onmessage = () => postMessage({ message: "unable", build: 1 });');
  await openSteps(visitor, TUTORIAL);
  await runInPlace(visitor, HELD, "a button");
  await change(visitor, fieldOf(HELD), "10)", "20)");
  await saysIn(visitor, HELD, "This browser cannot run the compiler");
  // No step can be changed any more, and each says why.
  assert.ok(await visitor.ask((field) => document.querySelector(field).readOnly, fieldOf(SWITCHED)));
  await saysIn(visitor, SWITCHED, "This browser cannot run the compiler");
  await runInPlace(visitor, SWITCHED, "a button");
  // The reader's own text, which Run is pressed for, says it again.
  await visitor.click(inStep(HELD, ".go"));
  await saysIn(visitor, SWITCHED, "This browser cannot run the compiler");
  await saysIn(visitor, HELD, "This browser cannot run the compiler");
  await visitor.click(inStep(HELD, ".back"));
  await runInPlace(visitor, HELD, "a button");
}

// A board that no browser makes is said in every step, whichever was run.
async function boardThatNeverRuns(visitor, internet) {
  internet.change("board_worker.js", () => 'throw new Error("no board");');
  await openSteps(visitor, TUTORIAL);
  await visitor.click(inStep(HELD, ".go"));
  for (const step of [HELD, SWITCHED]) await saysIn(visitor, step, "The board does not run here.");
  await visitor.ask(() => { wrongs.length = 0; });
}

// Code of a tutorial that does not come is said above its text.
async function tutorialsCodeNeverComes(visitor, internet) {
  internet.change("player.js", changed("./teller.js", "./gone.js"));
  await visitor.open(PAGE + TUTORIAL.at);
  await visitor.until("words above the text", () => document.getElementById("absent").checkVisibility() && document.getElementById("absent").textContent.startsWith("The board does not run here."));
  assert.deepEqual(internet.strange.splice(0), ["GET /sml-m/gone.js"]);
  await visitor.ask(() => { wrongs.length = 0; });
}

// Until its script is there, or where none runs, the page is its text with every program, and
// has nothing to press.
async function textAlone(visitor, internet) {
  const comes = internet.holdBack("tutorial.js");
  await visitor.begin(PAGE + TUTORIAL.at);
  await visitor.until("the foot of the page", () => document.querySelector("footer") !== null);
  const { controls, text } = await visitor.ask(() => ({
    controls: [...document.querySelectorAll("article :is(button, input, textarea, summary, .out)")].filter((element) => element.checkVisibility()).map(({ outerHTML }) => outerHTML.slice(0, 80)),
    text: document.querySelector("article").textContent,
  }));
  assert.deepEqual(controls, []);
  for (const { program } of stepsOf(TUTORIAL)) assert.ok(text.includes(program.trimEnd()), "a program is not in the text");
  comes();
}

// Once round the page is fewer stops than these.
const MOST_TABS = 60;
async function tabTo(visitor, name, key = "Tab") {
  for (let i = 0; i < MOST_TABS; i++) {
    if (await visitor.ask(FOCUS) === name) return;
    await visitor.press(key);
  }
  assert.fail(`${key} never comes to ${name}; it is at ${await visitor.ask(FOCUS)}`);
}

async function keysAlone(visitor) {
  await visitor.open(PAGE);
  await blinks(visitor);
  await tabTo(visitor, "program");
  await goToEnd(visitor);
  await visitor.type(STEADY);
  await visitor.press("Control+Enter");
  await isSteady(visitor);
  // Firefox stops at a text that scrolls too, between the two.
  await tabTo(visitor, "scroll");
  await tabTo(visitor, "program", "Shift+Tab");
  await goToEnd(visitor);
  await visitor.type(MISTAKE);
  await visitor.press("Control+Enter");
  await isMarked(visitor, MISTAKE.trim());
  await tabTo(visitor, "back");
  await visitor.press("Enter");
  await blinks(visitor);
  await tabTo(visitor, "go");
  await visitor.press("Space");
  await says(visitor, "Stopped.");
  await isStopped(visitor);
  await visitor.press("Enter");
  await blinks(visitor);
  await tabTo(visitor, "share");
  await visitor.press("Enter");
  await visitor.until("a link", () => document.getElementById("told").textContent.includes("link"));
  await tabTo(visitor, "switch", "Shift+Tab");
  await visitor.press("Enter");
  await runs(visitor, "a button");
  await tabTo(visitor, "key");
  await visitor.hold("Space");
  await lightComes(visitor, 1, 1);
  await visitor.release("Space");
  await tabTo(visitor, "dimmer", "Shift+Tab");
  await visitor.press("Enter");
  await runs(visitor, "a knob");
  await tabTo(visitor, "turn");
  await visitor.press("End");
  await lightComes(visitor, 1, 1);
  await visitor.press("Home");
  await lightComes(visitor, 0, 0);
}

// What of the page reaches past the window, but for what lies in a box that goes sideways.
const WIDER = () => {
  // The cable of the board goes out at the window's edge, which makes the page no wider.
  const isInBox = ({ parentElement: box }) =>
    box !== document.body && (box.id === "board" || getComputedStyle(box).overflowX !== "visible" || isInBox(box));
  return [...document.querySelectorAll("body > :not(.shapes), body > :not(.shapes) *")]
    .filter((element) => element.getBoundingClientRect().right > innerWidth + 1 && !isInBox(element))
    .map((element) => element.outerHTML.slice(0, 80));
};

// Every page of the guide is read, from the bar of the landing page on.
async function everyGuidePage(visitor, internet) {
  await visitor.open(PAGE);
  const bar = await visitor.ask(() => [...document.querySelectorAll("nav a")].map((link) => link.href));
  assert.deepEqual(bar, sections.map(({ at }) => PAGE + at));
  for (const { at } of pages) {
    await visitor.open(PAGE + at);
    assert.ok(internet.files.includes(`${at}index.html`));
    assert.deepEqual(await visitor.ask(WIDER), [], `${at} is wider than the window`);
    const shown = await visitor.ask(() => [...document.images].every((image) => image.complete && image.naturalWidth > 0));
    assert.ok(shown, `${at} lacks a picture`);
  }
}

// Which contacts' cards are in sight, and whether the whole head of each is in the window.
const CARDS = () => [...document.querySelectorAll(".card section")].filter((card) => card.getClientRects().length > 0)
  .map((card) => [card.id, card.getBoundingClientRect().top >= 0 && card.querySelector("h3").getBoundingClientRect().bottom <= innerHeight]);

// A contact that is pressed on a board's page shows its own card, with no script.
async function pinsPressed(visitor) {
  const pressed = { pico: ["gp5", "3v3-en", "gp26"], microbit: ["p0", "leds", "motion"], "t-deck": ["screen", "trackball", "card"] };
  for (const [board, contacts] of Object.entries(pressed)) {
    await visitor.open(`${PAGE}boards/${board}/`);
    assert.deepEqual(await visitor.ask(CARDS), []);
    for (const contact of contacts) {
      await visitor.click(`a[href="#${contact}"]`, 0.3);
      await visitor.until(`the card of ${contact}`, (wanted) => location.hash === `#${wanted}`, contact);
      assert.deepEqual(await visitor.ask(CARDS), [[contact, true]], "the card that is shown");
    }
  }
  await visitor.open("about:blank");
  await visitor.open(`${PAGE}boards/pico/#gp16`);
  assert.deepEqual(await visitor.ask(CARDS), [["gp16", true]], "the card that the address names");
}

// One drive by a new visitor, which has to leave nothing that went wrong in the page and
// nothing asked for that is no file of the site.
async function visit(engine, viewport, drive, faults) {
  const internet = await madeInternet(SITE, faults);
  const visitors = [];
  const another = async () => {
    visitors.push(await engine.visitor(viewport, internet));
    return visitors.at(-1);
  };
  try {
    await drive(await another(), internet, another);
    assert.deepEqual(internet.strange, []);
    for (const visitor of visitors) assert.deepEqual(await visitor.wrongs(), []);
  } finally {
    await Promise.allSettled(visitors.map((visitor) => visitor.close()));
    internet.close();
  }
}

const DRIVES = {
  "a first visit asks for the first screen, and then for the compiler": firstVisit,
  "each example runs and is stopped": everyExample,
  "a press and a slider arrive": pressAndSlider,
  "a press before the page's code has come is kept": pressBeforePage,
  "both buttons of a board turn the snake": bothButtons,
  "an edit and Run change the light, and a mistake is marked at its line": editAndMistake,
  "a press on Run before the page's code has come runs no link's program": runBeforePage,
  "code of the page that never comes is said": codeThatNeverComes,
  "the three things to try do what the page says": threeToTry,
  "a link is made, and opened runs nothing before Run": linkMadeAndOpened,
  "a link for another board runs on that one": linkOfAnotherBoard,
  "two steps of a tutorial run in turn, each on the board in its place, and each keeps the reader's text": stepsInTurn,
  "a high board with two sliders has its room in a step": highBoard,
  "a long program has its Run, its wide board and its mistakes in sight": longProgram,
  "a tutorial in a browser without the compiler says so at the first change": changeWithoutCompiler,
  "a board that does not run is said in every step": boardThatNeverRuns,
  "a tutorial without its script is its text": textAlone,
  "code of a tutorial that never comes is said": tutorialsCodeNeverComes,
  "the keys alone do all of it": keysAlone,
  "every page of the guide is read": everyGuidePage,
  "a pin that is pressed shows its card": pinsPressed,
};

// A text of the site with a fault in it.
const changed = (right, wrong) => (text) => {
  assert.ok(text.includes(right), `the seed has no place for ${wrong}`);
  return text.replace(right, wrong);
};
const withScript = changed("<script ", '<script src="http://elsewhere.test/count.js"></script><script ');
// The list of what was asked for has it, and not the page's own complaint.
const ELSEWHERE = /(?:GET http:\/\/|a way to )elsewhere\.test/;
const POLICY = / *<meta http-equiv="Content-Security-Policy"[^>]*>/;

// Each fault, the drive that has to see it, and in which words; the window, where it is not
// the wide one; and the one engine in which it is a fault, where the others take it.
const SEEDS = {
  "a script of another site": {
    drive: firstVisit, faults: { "index.html": withScript }, said: /the policy refuses http:\/\/elsewhere\.test/,
  },
  "a script of another site under no policy": {
    drive: firstVisit, faults: { "index.html": (text) => withScript(text).replace(POLICY, "") }, said: ELSEWHERE,
  },
  "a worker, which has no policy, that asks another site": {
    drive: firstVisit, faults: { "board_worker.js": (text) => `${text}\nfetch("http://elsewhere.test/count").catch(() => 0);` }, said: ELSEWHERE,
  },
  "a file at the root of a host that has the site below a path": {
    drive: pressBeforePage, faults: { "index.html": changed('href="page.css"', 'href="/page.css"') }, said: /GET \/page\.css/,
  },
  "a press that the page does not keep": {
    drive: pressBeforePage, faults: { "held.js": changed("heldPresses.push(control);", "") }, said: /never comes: a program that runs with a button/,
  },
  "a press on Run that is kept": {
    drive: runBeforePage, faults: { "held.js": changed("button:not(#go)", "button") }, said: /Expected values to be strictly equal|never comes: This program came in a link/,
  },
  "an editor that keeps the Tab key": {
    drive: keysAlone,
    faults: { "editor.js": changed('if (event.key !== "Enter"', 'if (event.key === "Tab") return event.preventDefault();\n        if (event.key !== "Enter"') },
    said: /Tab never comes to scroll/,
  },
  "a copy long after the click": {
    only: "webkit", drive: linkMadeAndOpened, faults: { "sharing.js": changed("MAKING_MS = 50", "MAKING_MS = 6000") }, said: /the link is not copied/,
  },
  "a link's program that runs at once": {
    drive: linkMadeAndOpened, faults: { "player.js": changed("if (desk.isShipped(name))", "if (desk.isShipped(name) || desk.isOfLink())") },
    // It is built or it runs, as fast as the machine is.
    said: /'(Running, with a light on GP15\.|The compiler is loading, and then it builds this\.)'/,
  },
  "a link's program on the first board": {
    drive: linkOfAnotherBoard, faults: { "player.js": changed("boardOf.set(SHARED, name);", "") }, said: /no device/,
  },
  "two buttons in each other's place": {
    drive: bothButtons, faults: { "hands.js": changed("button.place(devices[number])", "button.place(devices[1 - number])") }, said: /the snake goes down/,
  },
  "a letter that presses nothing": {
    drive: bothButtons, faults: { "hands.js": changed("buttons[letters.indexOf(key)]", "undefined") }, said: /never lies across/,
  },
  "a board that nobody chose": {
    drive: everyExample, faults: { "page.js": (text) => `${text}\nfetch("interstate75w.wasm");` }, said: /asked for with no program for its board/,
  },
  "a compiler that comes before a change": {
    drive: stepsInTurn, faults: { "player.js": changed("when === page.begins", "true") }, said: /asked for before a change/,
  },
  "a tutorial's board that comes before Run": {
    drive: stepsInTurn, faults: { "tutorial.js": (text) => `${text}\nfetch(new URL("pico.wasm", import.meta.url));` }, said: /asked for before Run/,
  },
  "a board that stays in the step before": {
    drive: stepsInTurn, faults: { "tutorial.js": changed("stage.parentElement !== place", '!stage.closest(".place")') }, said: /is not where its step is/,
  },
  "a board beside its picture": {
    drive: stepsInTurn, faults: { "guide.css": changed(".place:has(#stage) > img, ", "") }, said: /the text moves/,
  },
  "a board that takes more room than its picture had": {
    drive: highBoard, faults: { "guide.css": changed(".two-sliders .place { --room: 66px; }", "") }, said: /the text moves/,
  },
  "a Run that is at the end of its program alone": {
    drive: longProgram, faults: { "guide.css": changed("position: sticky; bottom: 0; z-index: 2;", "") }, said: /Run is out of sight/,
  },
  "a mistake that is marked out of sight": {
    drive: longProgram, faults: { "player.js": changed('step?.querySelector(".bad") ?? ', "") }, said: /never comes: the marked line/,
  },
  // Firefox at times scrolls farther than it has to, and then the line is in sight all the same.
  "a marked line that the words on Run cover": {
    only: "chromium", drive: longProgram, faults: { "guide.css": changed("--covered: calc(30vh + 80px);", "") }, said: /never comes: the marked line/,
  },
  "a reason of the page's own that stands below the board": {
    drive: longProgram, faults: { "player.js": changed('step?.classList.add("refused");', "") }, said: /never comes: the marked line|out of sight/,
  },
  "a change of one step that ends another": {
    drive: stepsInTurn, faults: { "player.js": changed("const isShown = name === desk.name();", "const isShown = true;") }, said: /never comes: a step that runs/,
  },
  "a step that the voice does not name": {
    drive: stepsInTurn, faults: { "player.js": changed("[...named, ...lines]", "lines") }, said: /2\\\. Each press/,
  },
  "a mistake in a folded project file that stays folded": {
    drive: stepsInTurn, faults: { "editor.js": changed("folded.open = true", "") }, said: /is folded away/,
  },
  "a broken board that one step alone tells of": {
    drive: boardThatNeverRuns, faults: { "player.js": changed("[...names, desk.name()]", "[desk.name()]") }, said: /never comes: The board does not run/,
  },
  "a change that waits for a compiler which never comes": {
    drive: changeWithoutCompiler, faults: { "player.js": changed('state === "stopped" && (', "false && (") }, said: /never comes: This browser cannot run/,
  },
  "a control of a tutorial that is there without its script": {
    drive: textAlone, faults: { "guide.css": changed(".tutorial:not(.runs) .try > :is(.act, .out), ", "") }, said: /class="go"/,
  },
  "a table of the guide with no box of its own": {
    viewport: NARROW, drive: everyGuidePage, faults: { "guide.css": changed(".table { overflow: auto; }", "") }, said: /is wider than the window/,
  },
  "cards that are all shown": {
    drive: pinsPressed, faults: { "guide.css": changed(".card { display: none; }", "") }, said: /deep-equal|deeply equal/,
  },
  "a board that comes before Run": {
    drive: linkMadeAndOpened, faults: { "player.js": changed("desk.hold(link, texts);", "desk.hold(link, texts); seat.worker();") }, said: /board_worker\.js/,
  },
};

test("the page in browsers", { concurrency: true, timeout: 300_000 }, async (t) => {
  await Promise.all(ENGINES.map((name) => t.test(name, { concurrency: true }, async (t) => {
    const engine = await engineOf(name, PLAYWRIGHT);
    if (engine.missing !== undefined) return t.skip(`not run: ${engine.missing}`);
    t.diagnostic(`${name} ${engine.version}`);
    try {
      await Promise.all([
        ...[WIDE, NARROW].map((viewport) => t.test(`${viewport.width} wide`, async (t) => {
          for (const [what, drive] of Object.entries(DRIVES)) await t.test(what, () => visit(engine, viewport, drive));
        })),
        t.test("the seeded faults are seen", async (t) => {
          for (const [what, { only = name, viewport = WIDE, drive, faults, said }] of Object.entries(SEEDS)) {
            if (only !== name) continue;
            await t.test(what, () => assert.rejects(visit(engine, viewport, drive, faults), said));
          }
        }),
      ]);
    } finally {
      await engine.close();
    }
  })));
});
