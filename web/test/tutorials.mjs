// SPDX-License-Identifier: BSD-2-Clause
//
// Each step of a tutorial is played on the drawn board as plays.mjs has it, and the picture
// that its page shows is the board of that run:
//
//	node --test tutorials.mjs
//
// Run where the repository begins.  In the environment are SITE, which web/build/site.ts wrote,
// SMLMC, the compiler, and WORK, a directory of this test's own.  Where a picture is another
// one, WORK gets the right one, for whoever has looked at it and keeps it.

import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { cpSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { examples } from "../build/examples.ts";
import { pages } from "../build/guide.ts";
import { pictureOf, stepsOf } from "../build/steps.ts";
import { madeCompiler } from "./compiler.mjs";
import { drawnAlone, drawnPanel } from "./drawn.mjs";
import { elementOf, Stand } from "./elements.mjs";
import { meeting } from "./meeting.mjs";
import { does, hears, pictured, plays, says, sees } from "./plays.mjs";

const { SITE, SMLMC, WORK } = process.env;
const { constants, library, takes } = await import(pathToFileURL(join(SITE, "page_tables.js")));
const { madePico } = await import(pathToFileURL(join(SITE, "pico.js")));
const { madeInterstate75w } = await import(pathToFileURL(join(SITE, "interstate75w.js")));
const { madeMicrobit } = await import(pathToFileURL(join(SITE, "microbit.js")));

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

const tutorials = pages.filter(({ board }) => board !== undefined).map((page) => ({ page, steps: stepsOf(page) }));
const allSteps = tutorials.flatMap(({ page, steps }) => steps.map((step, i) => ({ ...step, page, number: i + 1 })));
const [HELD, SWITCHED] = allSteps.filter(({ page }) => page.file === "docs/tutorials/a-button-and-a-light.md");
const TURNED = allSteps.find(({ name }) => name === "tutorials/snake-on-a-microbit/3/snake");

// What the page's code makes of a board's drawing, and how that is a file as it stands.
const allInSvg = (made) => (root, over) => ({ picture: made(root, over), fileNow: () => drawnAlone(root.querySelector("svg")) });
const BOARDS = {
  pico: allInSvg(madePico),
  microbit: allInSvg(madeMicrobit),
  // Its panel is painted on a canvas, so here another keeps the colors for the file.
  interstate75w(root, over) {
    let colors;
    const keeps = () => (shown) => { colors = shown; };
    return { picture: madeInterstate75w(root, keeps, over), fileNow: () => drawnAlone(root.querySelector("svg"), drawnPanel(colors)) };
  },
};

// The board of a page of the site, as the page's code lays and changes it.
function pictureIn(at, board) {
  const html = readFileSync(join(SITE, at, "index.html"), "utf8");
  const [drawn] = new RegExp(`<div class="drawn" data-board="${board}"[^]*?</svg></div>`).exec(html);
  return BOARDS[board](elementOf(drawn), { buttons: [new Stand(), new Stand()], potentiometer: new Stand() });
}

// Holds what a device shows to what a play has of it: a number, the colors of some LEDs of a
// panel, or the rows of a board's own LEDs.
function holds(reading, expected, place) {
  if (typeof expected === "number") {
    // A frame sees some periods of a wave and a part of one.
    return assert.ok(Math.abs((reading ?? 0) - expected) < 0.01, `${place} shows ${reading ?? 0}, not ${expected}`);
  }
  if (Array.isArray(expected)) {
    const { matrixRows, matrixColumns } = constants;
    const lit = (row, column) => (reading?.[3 * (matrixColumns * row + column)] > 0 ? "1" : "0");
    const rows = Array.from({ length: matrixRows }, (_, row) => Array.from({ length: matrixColumns }, (_, column) => lit(row, column)).join(""));
    return assert.deepEqual(rows, expected, place);
  }
  for (const [led, color] of Object.entries(expected)) {
    const [column, row] = led.split(" ").map(Number);
    const first = 3 * (constants.panelColumns * row + column);
    assert.deepEqual([...reading.subarray(first, first + 3)], color, `${place}, the LED ${led}`);
  }
}

// How long a play listens to a speaker, and from which mean level on that is a sound.
const HEARD_MS = 100;
const LOUD = 300;

// Plays the program of a step: holds it to what is to be seen, and to no mistake that the
// board tells of, and gives its picture.
async function played(step, program) {
  const it = await meeting(undefined, step.board);
  const { picture, fileNow } = pictureIn(step.page.at, step.board);
  it.runs.run(program, 1);
  const shown = new Map();
  let played = [];
  let from = 0;
  let placed = false;
  let drawn;
  function passTo(ms) {
    assert.ok(ms >= from, `the play of ${step.name} goes back in time, from ${from} ms to ${ms}`);
    it.pass((ms - from) * 1000);
    from = ms;
    if (!placed) picture.place(it.bench());
    placed = true;
    for (const { device, reading } of it.readings.splice(0)) {
      picture.show(device, reading);
      shown.set(it.bench()[device].field, reading);
      if (it.bench()[device].part === "loudspeaker") played.push(...new Int16Array(reading.slice().buffer));
    }
  }
  const buttons = () => it.bench().flatMap(({ part }, device) => (part === "button" ? [device] : []));
  const deviceOf = (name) => {
    const device = it.bench().findIndex(({ field }) => field === name);
    assert.ok(device >= 0, `${step.name} has no device ${name}`);
    return device;
  };
  const saidBy = (who) => it.lines.filter(({ by }) => by === who).map(({ text }) => Buffer.from(text).toString());
  for (const [ms, act, ...what] of plays[step.name]) {
    if (act === hears) {
      passTo(Math.max(from, ms - HEARD_MS));
      played = [];
    }
    passTo(ms);
    if (act === does) {
      const [name, how, value] = what;
      const device = deviceOf(name);
      it.runs.set(device, how, value);
      if (how === "pressed") picture.press(buttons().indexOf(device), value === 1);
      if (how === "turn") picture.turn(value / takes.turn.high);
    } else if (act === sees) {
      for (const [name, expected] of Object.entries(what[0])) {
        deviceOf(name);
        holds(shown.get(name), expected, `${step.name} at ${ms} ms: ${name}`);
      }
    } else if (act === hears) {
      deviceOf(what[0]);
      const loudness = Math.sqrt(played.reduce((sum, level) => sum + level ** 2, 0) / Math.max(1, played.length));
      assert.equal(loudness > LOUD, what[1], `${step.name} at ${ms} ms: ${what[0]} plays ${played.length} levels as loud as ${loudness}`);
    } else if (act === says) {
      assert.equal(saidBy("program").at(-1), what[0], `${step.name} at ${ms} ms`);
    } else if (act === pictured) {
      drawn = fileNow();
    }
  }
  const told = saidBy("board");
  assert.deepEqual([...told, ...it.words], [], `${step.name}: the board tells of a mistake`);
  assert.ok(drawn !== undefined, `the play of ${step.name} names no moment for its picture`);
  return drawn;
}

// A step's program as the site has it, and one of other texts as the page's compiler builds it.
const shippedOf = ({ name, project }) => {
  const [image, places] = ["img", "places"].map((kind) => readFileSync(join(SITE, `${name}.${kind}`)));
  return { image, places, libraries: Object.keys(library).filter((each) => project.includes(`"${each}"`)) };
};
async function builtOf({ name, program, project }) {
  const { builder, answer, end } = await madeCompiler(SITE);
  builder.build({ name: basename(name), program, project });
  const built = await answer();
  await end();
  assert.equal(built.what, "built", built.said);
  return built;
}

const nameOf = ({ page, number }) => pictureOf(page.file, number);
const keptOf = (step) => join(dirname(step.page.file), "pictures", nameOf(step));
const isKept = (step, drawn) => existsSync(keptOf(step)) && readFileSync(keptOf(step), "utf8") === drawn;

test("each step has a play, and each play a step", () => {
  assert.deepEqual(Object.keys(plays).sort(), allSteps.map(({ name }) => name).sort());
});

for (const step of allSteps) {
  test(`${step.name} does what its play says, and its page shows the picture of it`, async () => {
    const drawn = await played(step, shippedOf(step));
    if (!isKept(step, drawn)) {
      const right = join(WORK, nameOf(step));
      writeFileSync(right, drawn);
      assert.fail(`${keptOf(step)} is not the picture of the step's run, which is ${right}`);
    }
    const html = readFileSync(join(SITE, step.page.at, "index.html"), "utf8");
    const [, place] = html.split(`data-of="${step.name}" data-libraries`)[1].split('<div class="place">');
    assert.match(place, new RegExp(`^<img src="[./]*pictures/${nameOf(step)}"`), "the step does not show its picture");
  });
}

test("a picture has what its board shows, whichever board it is", async () => {
  for (const board of Object.keys(BOARDS)) {
    const { name } = examples.find((example) => example.board === board);
    const it = await meeting(undefined, board);
    it.runs.run(shippedOf({ name, project: readFileSync(`web/examples/${name}.toml`, "utf8") }), 1);
    it.pass(600_000);
    const { picture, fileNow } = pictureIn("", board);
    picture.place(it.bench());
    const dark = fileNow();
    for (const { device, reading } of it.readings) picture.show(device, reading);
    assert.notEqual(fileNow(), dark, `${name} leaves no light in the picture`);
  }
});

test("a rule for the class of a whole drawing is in its picture too", () => {
  const file = pictureIn("", "microbit").fileNow();
  assert.match(file, /^\.face \.body \{/m);
  assert.match(file, /<g class="face">[^]*class="body"[^]*<\/g>\n<\/svg>/);
});

test("each LED of a panel is in its picture, at its place and in its color", () => {
  const colors = new Uint8Array(3 * 64 * 32);
  colors.set([255, 0, 0], 0);
  colors.set([255, 0, 0], 3 * 63);
  colors.set([0, 0, 255], 3 * (31 * 64 + 2));
  const { markup } = drawnPanel(colors);
  assert.match(markup, /<g transform="translate\(8 -168\) scale\(0\.3125\)" stroke-width="13\.2" stroke-linecap="round">/);
  const [, unlit] = /stroke-dasharray="0 16" d="([^"]*)"/.exec(markup);
  assert.equal(unlit, Array.from({ length: 32 }, (_, row) => `M8 ${16 * row + 8}H1017`).join(""));
  const lit = [...markup.matchAll(/<path stroke="(rgb[^"]*)" d="([^"]*)"/g)].map(([, color, lenses]) => [color, lenses]);
  assert.deepEqual(lit, [["rgb(255 31 23)", "M8 8h0M1016 8h0"], ["rgb(36 31 255)", "M40 504h0"]]);
});

test("a step that does something else, or whose picture is of another run, is found", async () => {
  const changed = (step, kind, right, wrong) => {
    assert.ok(step[kind].includes(right));
    return { ...step, [kind]: step[kind].replace(right, wrong) };
  };
  const forgets = changed(SWITCHED, "program", "then not lit", "then lit");
  await assert.rejects(async () => played(forgets, await builtOf(forgets)), /2\/light at 600 ms: lamp/);
  const turnsWrong = changed(TURNED, "program", "SOME Left) = (dy, ~dx)", "SOME Left) = (~dy, dx)");
  await assert.rejects(async () => played(turnsWrong, await builtOf(turnsWrong)), /3\/snake at 700 ms: col1/);
  // It does all that is to be seen, and then ends by a mistake.
  const ends = changed(SWITCHED, "program", "if Button.pressed state then", "if Button.pressed state andalso lit then General.unreachable () else if Button.pressed state then");
  await assert.rejects(async () => played(ends, await builtOf(ends)), /the board tells of a mistake/);
  // The same light on another pin: what is seen of it is right, and its wire is drawn elsewhere.
  const moved = changed(HELD, "project", "GP15", "GP16");
  assert.ok(isKept(HELD, await played(HELD, await builtOf(HELD))));
  assert.ok(!isKept(HELD, await played(moved, await builtOf(moved))), "a stale picture is taken for the step's");
});

test("a step whose program does not build is said with its place in the page", () => {
  const { page, line } = SWITCHED;
  const place = join(WORK, "unbuilt");
  for (const directory of ["docs/tutorials", "docs/language"]) cpSync(directory, join(place, directory), { recursive: true });
  const file = join(place, page.file);
  writeFileSync(file, readFileSync(file, "utf8").replace("then not lit", "then not light"));
  const words = [resolve("web/build/step_images.ts"), resolve(SMLMC), join(place, "images")];
  const { status, stderr } = spawnSync(process.execPath, words, { cwd: place, encoding: "utf8" });
  assert.equal(status, 1);
  assert.ok(stderr.startsWith(`the step at ${page.file}:${line} is not built: `), stderr);
  assert.match(stderr, /light\.sml:4:\d+/);
});
