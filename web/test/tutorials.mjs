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
import { pages } from "../build/guide.ts";
import { stepsOf } from "../build/steps.ts";
import { madeCompiler } from "./compiler.mjs";
import { drawnAlone } from "./drawn.mjs";
import { elementOf, Stand } from "./elements.mjs";
import { meeting } from "./meeting.mjs";
import { does, pictured, plays, sees } from "./plays.mjs";

const { SITE, SMLMC, WORK } = process.env;
const { library, takes } = await import(pathToFileURL(join(SITE, "page_tables.js")));
const { madePico } = await import(pathToFileURL(join(SITE, "pico.js")));

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

const tutorials = pages.filter(({ board }) => board !== undefined).map((page) => ({ page, steps: stepsOf(page) }));
const allSteps = tutorials.flatMap(({ page, steps }) => steps.map((step, i) => ({ ...step, page, number: i + 1 })));
const [HELD, SWITCHED] = allSteps.filter(({ page }) => page.file === "docs/tutorials/a-button-and-a-light.md");

// The board of the step's page, as the page's code lays and changes it.
function pictureIn({ page, board }) {
  if (board !== "pico") throw new Error(`no picture can be made of ${board} yet`);
  const html = readFileSync(join(SITE, page.at, "index.html"), "utf8");
  const [drawn] = /<div class="drawn" data-board="pico"[^]*?<\/svg><\/div>/.exec(html);
  const root = elementOf(drawn);
  const over = { buttons: [new Stand(), new Stand()], potentiometer: new Stand() };
  return { svg: root.querySelector("svg"), picture: madePico(root, over) };
}

// Plays the program of a step: holds it to what is to be seen, and to no mistake that the
// board tells of, and gives its picture.
async function played(step, program) {
  const it = await meeting(undefined, step.board);
  const { svg, picture } = pictureIn(step);
  it.runs.run(program, 1);
  const shown = new Map();
  let from = 0;
  let placed = false;
  let drawn;
  function passTo(ms) {
    it.pass((ms - from) * 1000);
    from = ms;
    if (!placed) picture.place(it.bench());
    placed = true;
    for (const { device, reading } of it.readings.splice(0)) {
      picture.show(device, reading);
      shown.set(it.bench()[device].field, reading);
    }
  }
  const buttons = () => it.bench().flatMap(({ part }, device) => (part === "button" ? [device] : []));
  const deviceOf = (name) => {
    const device = it.bench().findIndex(({ field }) => field === name);
    assert.ok(device >= 0, `${step.name} has no device ${name}`);
    return device;
  };
  for (const [ms, act, ...what] of plays[step.name]) {
    passTo(ms);
    if (act === does) {
      const [name, how, value] = what;
      const device = deviceOf(name);
      it.runs.set(device, how, value);
      if (how === "pressed") picture.press(buttons().indexOf(device), value === 1);
      if (how === "turn") picture.turn(value / takes.turn.high);
    } else if (act === sees) {
      for (const [name, reading] of Object.entries(what[0])) {
        deviceOf(name);
        const shows = shown.get(name) ?? 0;
        // A frame sees some periods of a wave and a part of one.
        const isSo = Math.abs(shows - reading) < 0.01;
        assert.ok(isSo, `${step.name} at ${ms} ms: ${name} shows ${shows}, not ${reading}`);
      }
    } else if (act === pictured) {
      drawn = drawnAlone(svg);
    }
  }
  const told = it.lines.filter(({ by }) => by === "board").map(({ text }) => Buffer.from(text).toString());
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

// The name of a step's picture, which its page shows in the step.
const pictureOf = ({ page, number }) => `${basename(page.file, ".md")}-${number}.svg`;

const keptOf = (step) => join(dirname(step.page.file), "pictures", pictureOf(step));
const isKept = (step, drawn) => existsSync(keptOf(step)) && readFileSync(keptOf(step), "utf8") === drawn;

test("each step has a play, and each play a step", () => {
  assert.deepEqual(Object.keys(plays).sort(), allSteps.map(({ name }) => name).sort());
});

for (const step of allSteps) {
  test(`${step.name} does what its play says, and its page shows the picture of it`, async () => {
    const drawn = await played(step, shippedOf(step));
    if (!isKept(step, drawn)) {
      const right = join(WORK, pictureOf(step));
      writeFileSync(right, drawn);
      assert.fail(`${keptOf(step)} is not the picture of the step's run, which is ${right}`);
    }
    const html = readFileSync(join(SITE, step.page.at, "index.html"), "utf8");
    const [, section] = html.split(`<h2 id="${step.heading.anchor}">`);
    assert.ok(section.split("<h2 ")[0].includes(`pictures/${pictureOf(step)}"`), "the step does not show its picture");
  });
}

test("a step that does something else, or whose picture is of another run, is found", async () => {
  const changed = (step, kind, right, wrong) => {
    assert.ok(step[kind].includes(right));
    return { ...step, [kind]: step[kind].replace(right, wrong) };
  };
  const forgets = changed(SWITCHED, "program", "then not lit", "then lit");
  await assert.rejects(async () => played(forgets, await builtOf(forgets)), /2\/light at 600 ms: lamp/);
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
