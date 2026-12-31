// SPDX-License-Identifier: BSD-2-Clause
//
// The page's and the worker's code as the site has it, talking with one another on a
// clock of this test's own, with the module of a board between them:
//
//	node --test conversation.mjs
//
// SITE is the site's directory, SMLMC the compiler, RUNNERS the directory of the native build
// of each board (runtime/ports/page/page_runner.c) and WORK a directory of this test's own, in
// the environment.

import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { madeCompiler } from "./compiler.mjs";
import { elementOf, Stand } from "./elements.mjs";
import { seeded } from "./seeded.mjs";

const { SITE, SMLMC, RUNNERS, WORK } = process.env;
const FRAME_US = 16_667;
// What a turn of either side takes.
const A_TURN_US = 1000;
const SECOND_US = 1_000_000;

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

const { madePlayer } = await import(pathToFileURL(join(SITE, "player.js")));
const { constants, library, takes } = await import(pathToFileURL(join(SITE, "page_tables.js")));
const { saidIn } = await import(pathToFileURL(join(SITE, "console.js")));
const theHands = await import(pathToFileURL(join(SITE, "hands.js")));
const { turned, valueAt } = theHands;
const { madePrograms } = await import(pathToFileURL(join(SITE, "programs.js")));
const pictures = await import(pathToFileURL(join(SITE, "pico.js")));
const { outlined, standing } = pictures;
const { colorOf } = await import(pathToFileURL(join(SITE, "picture.js")));
const { show } = await import(pathToFileURL(join(SITE, "text.js")));
const { madeBoard, ofBoard } = await import(pathToFileURL(join(SITE, "board.js")));
const modules = Object.fromEntries(["pico", "interstate75w", "microbit"].map((name) => [name, readFileSync(join(SITE, `${name}.wasm`))]));

// An example as the site has it, with the libraries that its tab names.
const page = readFileSync(join(SITE, "index.html"), "utf8");
function example(name) {
  const [, libraries, board] = new RegExp(`data-example="${name}" data-libraries="([^"]*)" data-board="([^"]*)"`).exec(page);
  const [image, places] = ["img", "places"].map((kind) => readFileSync(join(SITE, `${name}.${kind}`)));
  return { board, image, places, libraries: libraries.split(" ").filter((each) => Object.hasOwn(library, each)) };
}
const blink = example("blink");

const alone = (image) => ({ image, places: new Uint8Array(), libraries: [] });

// A program of this test's own, with a light on GP15 where nothing else is said.
function built(name, program, { toml = '[devices]\nled = "GP15"\n', libraries = [] } = {}) {
  const [file, sml, image, places] = ["toml", "sml", "img", "places"].map((kind) => join(WORK, `${name}.${kind}`));
  writeFileSync(file, toml);
  writeFileSync(sml, program);
  execFileSync(SMLMC, ["build", "--debug", "--places", places, file, sml, image]);
  return { image: readFileSync(image), places: Buffer.from(`${name}.toml\n${readFileSync(places, "utf8")}`), libraries };
}

// What the native board shows of the program in so many milliseconds, with these hands:
// each a time, a device, what it sets and the value.
function natively(name, { board = "pico", image, places, libraries }, ms, hands) {
  const [file, project] = ["img", "project"].map((kind) => join(WORK, `native_${name}.${kind}`));
  writeFileSync(file, image);
  writeFileSync(project, places);
  const bits = libraries.reduce((sum, each) => sum | (1 << library[each].code), 0);
  const script = hands.map(([at, device, what, value]) => `${at * 1000}:${device}:${takes[what].code}:${value}`);
  const seen = execFileSync(join(RUNNERS, `page_runner_${board}`), [file, "500000", "3000", project, String(bits), ...script], { encoding: "utf8", maxBuffer: 1 << 26 });
  const acts = (shown) => [...seen.matchAll(shown)].map(([, time, value]) => ({ ms: Number(time) / 1000, value })).filter((act) => act.ms < ms);
  return {
    levels: acts(/^(\d+) pin 15 (low|high)$/gm).map(({ ms, value }) => ({ ms, value: value === "high" ? 1 : 0 })),
    shares: acts(/^(\d+) light 15 (\d+)$/gm).map(({ ms, value }) => ({ ms, value: Number(value) / 1000 })),
    pitches: acts(/^(\d+) pitch 16 (\d+)$/gm).map(({ ms, value }) => ({ ms, value: Number(value) })),
    // The colors of the strip's LEDs and of the panel's, and the dots of the screen, eight
    // in two digits.
    strips: acts(/^(\d+) strip \d+ (\w+)$/gm),
    walls: acts(/^(\d+) panel \d+ (\w+)$/gm),
    faces: acts(/^(\d+) matrix \d+ (\w+)$/gm),
    glasses: acts(/^(\d+) screen \d+ (\w+)$/gm),
    words: [...seen.matchAll(/^> (.*)$/gm)].map(([, words]) => words),
  };
}

const seededBoard = async (...seed) => (await seeded("board.js", ...seed)).madeBoard;

// A page and its board's worker, whose messages take no time, and everything that they
// say to one another with its time.
async function meeting(made = madeBoard, name = "pico") {
  let now = 7 * SECOND_US;
  const began = now;
  const due = [];
  const said = [];
  const light = [];
  const readings = [];
  const lines = [];
  const words = [];
  let bench = [];
  const at = (time, work) => due.push({ time, work });
  let hidden = false;
  let waiting = [];
  let turns = 0;
  let turnsDue = 0;

  const board = await made(modules[name], {
    now: () => now,
    after: (milliseconds, work) => {
      turnsDue++;
      at(now + milliseconds * 1000, () => {
        turnsDue--;
        turns++;
        work();
      });
    },
    answer: (message) => {
      said.push({ time: now - began, from: "board", ...message });
      // As a worker's message comes: what it holds is the page's own.
      const own = structuredClone(message);
      at(now, () => player.take(own));
    },
  });
  const player = madePlayer({
    send: (message) => {
      said.push({ time: now - began, from: "page", ...message });
      at(now, () => board(message));
    },
    atFrame: (work) => (hidden ? waiting.push(work) : at((Math.floor(now / FRAME_US) + 1) * FRAME_US, work)),
    started: (message) => { bench = message.bench; },
    refused: (message) => words.push(message.words),
    shown: ({ changes, lines: more }) => {
      for (const { device, reading } of changes) {
        const { part, contacts } = bench[device];
        readings.push({ ms: (now - began) / 1000, part, contact: contacts[0], reading });
        if (part === "light") light.push({ time: now - began, reading });
      }
      lines.push(...more);
    },
  });

  return {
    player, said, light, readings, lines, words,
    bench: () => bench,
    // The turns that the board's loop took, and those that it still waits for.
    turns: () => turns,
    turnsDue: () => turnsDue,
    hide(nowHidden) {
      hidden = nowHidden;
      player.hide(hidden);
      if (!hidden) for (const work of waiting.splice(0)) at(now, work);
    },
    // Goes on for so many microseconds.
    pass(microseconds) {
      const end = now + microseconds;
      for (;;) {
        due.sort((one, other) => one.time - other.time);
        if (due.length === 0 || due[0].time > end) break;
        const { time, work } = due.shift();
        now = Math.max(now, time) + A_TURN_US;
        work();
      }
      now = Math.max(now, end);
    },
  };
}

// The times at which the light was on or off for the first time, in milliseconds.
function switched(light) {
  const changes = light.filter(({ reading }) => reading === 0 || reading === 1);
  return changes.filter(({ reading }, i) => reading !== changes[i - 1]?.reading)
    .map(({ time, reading }) => ({ on: reading === 1, ms: time / 1000 }));
}

// Each change is seen in the frame of its program's time or in one of the next two,
// since a frame in which the light changes shows a share of it.
function assertSwitchedAt(light, times) {
  const seen = switched(light);
  assert.deepEqual(seen.map(({ on }) => on), times.map((_, i) => i % 2 === 0));
  seen.forEach(({ ms }, i) => assert.ok(ms >= times[i] && ms < times[i] + 45, `change ${i} at ${ms} ms, not at ${times[i]}`));
}

// The worker answers each run and each question once, in their order, and says nothing
// else; and the page has one question on its way at most, of a run that has started.
function assertOrderly(said) {
  const open = [];
  const runs = [];
  let started = 0;
  for (const { from, message, run } of said) {
    if (message === "run") {
      assert.ok(!runs.includes(run), `the number ${run} is used twice`);
      runs.push(run);
      open.push({ run, by: ["started", "refused"] });
    }
    if (message === "ask") {
      assert.equal(started, run, "a question before the start");
      assert.ok(!open.some(({ by }) => by[0] === "shown"), "a second question on its way");
      open.push({ run, by: ["shown"] });
    }
    if (from !== "board") continue;
    const asked = open.shift();
    assert.ok(asked !== undefined && asked.run === run && asked.by.includes(message), `${message} of ${run} answers nothing`);
    if (message === "started") started = run;
  }
}

const shownIn = (said) => said.filter(({ message }) => message === "shown");

test("the light of blink goes on and off at the program's times", async () => {
  const { player, said, light, pass } = await meeting();
  player.run(blink, 1);
  pass(1.1 * SECOND_US);
  assertSwitchedAt(light, [0, 250, 500, 750, 1000]);
  assertOrderly(said);
  const [{ bench, leftOut }] = said.filter(({ message }) => message === "started");
  assert.deepEqual(bench, [{ field: "led", part: "light", contacts: ["GP15"], width: 1, height: 1 }]);
  assert.equal(leftOut, 0);
  assert.ok(shownIn(said).every(({ activity }) => activity === "waits"));
});

async function pausedInAWait(made) {
  const { player, said, light, pass, hide } = await meeting(made);
  player.run(blink, 1);
  pass(0.3 * SECOND_US);
  hide(true);
  pass(5 * SECOND_US);
  const before = light.length;
  hide(false);
  pass(0.5 * SECOND_US);
  assertOrderly(said);
  return { before, seen: light.map(({ time, reading }) => ({ time: time > 2 * SECOND_US ? time - 5 * SECOND_US : time, reading })), light };
}

test("a hidden page pauses the board, and a wait goes on where it was", async () => {
  const { before, seen, light } = await pausedInAWait();
  assert.ok(light.slice(0, before).every(({ time }) => time < 0.31 * SECOND_US), "the light changed while hidden");
  assertSwitchedAt(seen, [0, 250, 500, 750]);
  const runsOn = await seededBoard("clock_runs_on", "(pausedAt ?? around.now()) - pausedFor", "around.now()");
  const { seen: wrong } = await pausedInAWait(runsOn);
  assert.throws(() => assertSwitchedAt(wrong, [0, 250, 500, 750]));
});

test("a run that starts in a hidden page waits for it", async () => {
  const { player, light, pass, hide } = await meeting();
  hide(true);
  player.run(blink, 1);
  pass(3 * SECOND_US);
  assert.deepEqual(light, []);
  hide(false);
  pass(0.6 * SECOND_US);
  assertSwitchedAt(light.map(({ time, reading }) => ({ time: time - 3 * SECOND_US, reading })), [0, 250, 500]);
});

test("each run has its own number, however fast they follow", async () => {
  const { player, said, pass } = await meeting();
  player.run(blink, 1);
  pass(0.1 * SECOND_US);
  player.stop();
  player.run(blink, 1);
  player.run(blink, 1);
  pass(0.1 * SECOND_US);
  player.stop();
  player.run(blink, 1);
  pass(0.1 * SECOND_US);
  assertOrderly(said);
  assert.deepEqual(said.filter(({ message }) => message === "run").map(({ run }) => run), [1, 2, 3, 4]);
});

// The page's side alone, with what it sent, its frames and what it was shown.
function pageAlone() {
  const sent = [];
  const frames = [];
  const shown = [];
  const player = madePlayer({
    send: ({ message, run }) => sent.push(`${message} ${run}`),
    atFrame: (work) => frames.push(work),
    started: ({ run }) => shown.push(`started ${run}`),
    refused: () => {},
    shown: ({ run }) => shown.push(`shown ${run}`),
  });
  return { player, sent, shown, frame: () => frames.splice(0).forEach((work) => work()) };
}

test("the page takes no answer of an older run, nor of one that it stopped", () => {
  const { player, shown, frame } = pageAlone();
  player.run(blink, 1);
  player.take({ message: "started", run: 1 });
  frame();
  player.run(blink, 1);
  player.take({ message: "shown", run: 1 });
  player.take({ message: "started", run: 2 });
  frame();
  player.stop();
  player.take({ message: "shown", run: 2 });
  assert.deepEqual(shown, ["started 1", "started 2"]);
});

test("a stop and a run within one frame leave one question", () => {
  const { player, sent, frame } = pageAlone();
  player.run(blink, 1);
  player.take({ message: "started", run: 1 });
  player.stop();
  player.run(blink, 1);
  player.take({ message: "started", run: 2 });
  frame();
  assert.deepEqual(sent, ["run 1", "stop 1", "run 2", "ask 2"]);
});

test("an image that the board refuses is an answer", async () => {
  for (const [image, why] of [[new Uint8Array(100), "refused"], [new Uint8Array(1 << 20), "no_memory"]]) {
    const { player, said, pass } = await meeting();
    player.run(alone(image), 1);
    pass(SECOND_US);
    assert.deepEqual(said.filter(({ from }) => from === "board").map(({ message, why }) => [message, why]), [["refused", why]]);
    assertOrderly(said);
    const [words] = said.filter(({ message }) => message === "refused").map((message) => Buffer.from(message.words).toString());
    if (why === "refused") assert.equal(words, natively("refused", alone(image), 0, []).words.map((line) => `${line}\n`).join(""));
    assert.equal(words === "", why === "no_memory");
  }
});

// The ways of a hand in the examples, by the devices' places on the bench.
const HANDS = {
  blink: [],
  switch: [[300, 0, "pressed", 1], [400, 0, "pressed", 0], [700, 0, "pressed", 1], [800, 0, "pressed", 0]],
  dimmer: [[300, 0, "turn", 0], [600, 0, "turn", 65535], [900, 0, "turn", 16384]],
  melody: [[500, 0, "pressed", 1], [600, 0, "pressed", 0]],
  restart: [],
  rainbow: [],
  // The sensor is read each two seconds, first the temperature and then the humidity.
  screen: [[1000, 0, "dht11_temperature", 260], [5000, 0, "dht11_humidity", 620]],
  // In the middle between two frames, so that both boards hear it before the same one.
  gaps: [[120, 0, "pressed", 1], [225, 0, "pressed", 0]],
  flames: [],
  snake_leds: [[710, 0, "pressed", 1], [780, 0, "pressed", 0], [1510, 1, "pressed", 1], [1580, 1, "pressed", 0]],
};
const MS = { blink: 1100, switch: 1200, dimmer: 1200, melody: 4500, restart: 4500, rainbow: 600, screen: 9000, gaps: 2500, flames: 4500, snake_leds: 3500 };

// The example with those hands: everything that was said and seen of it.
async function shownOf(name, made) {
  const program = example(name);
  const it = await meeting(made, program.board);
  it.player.run(program, 1);
  let from = 0;
  for (const [ms, device, what, value] of HANDS[name]) {
    it.pass((ms - from) * 1000);
    from = ms;
    it.player.set(device, what, value);
  }
  it.pass((MS[name] - from) * 1000);
  return it;
}

// One value for each time that it changes, without what lasts less than two frames.
const LEAST_MS = 40;
const settled = (acts, end) =>
  acts.filter(({ ms }, i) => (acts[i + 1]?.ms ?? end) - ms >= LEAST_MS)
    .filter(({ value }, i, all) => value !== all[i - 1]?.value);

// The page sees what the native board does, in the same order, a frame or two later, and
// later still by the turns that each wait of the program has cost since the start.
function assertSameActs(seen, native, end, near) {
  const [here, there] = [settled(seen, end), settled(native, end)];
  const told = JSON.stringify({ here, there });
  assert.ok(there.length > 0 && here.length === there.length, told);
  here.forEach(({ ms, value }, i) => {
    assert.ok(Math.abs(value - there[i].value) <= near, told);
    assert.ok(Math.abs(ms - there[i].ms) < 50 + 0.03 * ms, told);
  });
}

// How bright the light is just before each hand of the dimmer and at the end.  A share
// goes over some periods of the wave and a part of one; of less than one it says nothing.
function assertSameShares(seen, native) {
  const whole = native.filter(({ ms }, i) => ms - (native[i - 1]?.ms ?? 0) > 1);
  for (const end of [...HANDS.dimmer.map(([ms]) => ms), MS.dimmer]) {
    const [here, there] = [seen, whole].map((acts) => acts.findLast(({ ms }) => ms < end).value);
    assert.ok(Math.abs(here - there) < 0.06, `before ${end} ms the light is ${here}, natively ${there}`);
  }
}

// Of what changes with nearly each frame, the page sees some pictures and no others, in
// their order, each a frame or two after the native board has it, and later still by the
// turns, of which each picture of a strip costs some.
function assertSamePictures(seen, native, least) {
  let from = 0;
  for (const { ms, value } of seen) {
    const found = native.findIndex((act, i) => i >= from && act.value === value);
    assert.ok(found >= 0, `at ${ms} ms the page shows what the board has not behind picture ${from}`);
    assert.ok(Math.abs(ms - native[found].ms) < 50 + 0.3 * ms, `picture ${found}, of ${native[found].ms} ms, is seen at ${ms} ms`);
    from = found + 1;
  }
  assert.ok(seen.length >= least * native.length && native.length > 0, `${seen.length} pictures of ${native.length}`);
}

const hexOf = (bytes) => Buffer.from(bytes).toString("hex");
// The dots as the native board's runner tells them.
const packed = (dots) => hexOf(Uint8Array.from({ length: dots.length / 8 }, (_, i) =>
  dots.subarray(8 * i, 8 * i + 8).reduce((byte, dot) => 2 * byte + dot, 0)));

function assertAsNative(name, it) {
  const native = natively(name, example(name), MS[name], HANDS[name]);
  const of = (part) => it.readings.filter((each) => each.part === part).map(({ ms, reading }) => ({ ms, value: reading }));
  assertOrderly(it.said);
  if (name === "flames" || name === "snake_leds") assert.ok(of("light").length === 0);
  else if (name === "dimmer") assertSameShares(of("light"), native.shares);
  else assertSameActs([{ ms: 0, value: 0 }, ...of("light")], [{ ms: 0, value: 0 }, ...native.levels], MS[name], 0);
  if (name === "rainbow") {
    assert.equal(it.bench()[0].width, 30);
    assertSamePictures(of("strip").map(({ ms, value }) => ({ ms, value: hexOf(value) })), native.strips, 0.7);
  }
  if (name === "flames") {
    assertSamePictures(of("panel").map(({ ms, value }) => ({ ms, value: hexOf(value) })), native.walls, 1 - 2 / native.walls.length);
  }
  if (name === "snake_leds") {
    // The ten pins of the LEDs are one part, of which the first tells.
    assert.deepEqual(it.bench().map(({ part, width }) => [part, width]), [["button", 0], ["button", 0], ["matrix", 5], ...Array(9).fill(["matrix", 0])]);
    // Of those that stay, the page misses none but the last, for being later.
    const seen = of("matrix").map(({ ms, value }) => ({ ms, value: hexOf(value) }));
    assertSamePictures(seen, native.faces, 0.9);
    const stay = native.faces.filter(({ ms }, i, all) => i < all.length - 2 && all[i + 1].ms - ms > 60);
    let from = 0;
    for (const { ms, value } of stay) {
      from = seen.findIndex((each, i) => i >= from && each.value === value) + 1;
      assert.ok(from > 0, `the page misses the picture of ${ms} ms`);
    }
  }
  if (name === "screen" || name === "gaps") {
    assertSamePictures(of("screen").map(({ ms, value }) => ({ ms, value: packed(value) })), native.glasses, 0.7);
  }
  if (name === "melody") assertSameActs(of("buzzer"), native.pitches, MS[name], 1);
  const words = it.lines.filter(({ by }) => by === "board").map(({ text }) => Buffer.from(text).toString());
  // The page asks once for a frame, and by then the process may have started again.
  const uncounted = (all) => all.map((line) => line.replace(/\d+ so far/, "N so far"));
  assert.deepEqual(uncounted(words), uncounted(native.words.slice(0, words.length)));
  assert.equal(words.length > 0, name === "restart" || name === "flames");
  // The line that the words name is told as a number too.
  for (const { text, marks } of it.lines.filter(({ by }) => by === "board")) {
    const [, file, line] = /^(\w+\.sml):(\d+): /.exec(Buffer.from(text).toString());
    assert.deepEqual([file, marks], [`${name}.sml`, [{ source: "program", line: Number(line), from: 0, to: 0 }]]);
  }
}

for (const name of Object.keys(HANDS)) {
  test(`${name} shows the page what the native board shows`, async () => {
    const it = await shownOf(name);
    assertAsNative(name, it);
    assert.ok(it.bench().every(({ part }) => part !== "none"));
  });
}

test("a seeded worker shows the page something else", async () => {
  const seeds = [
    ["switch", "a hand that is not heard", "return set(message);", "return;"],
    ["switch", "a hand at the next part", "module.set(device,", "module.set(device + 1,"],
    ["melody", "no libraries", "module.start(chance, bits)", "module.start(chance, 0)"],
    ["melody", "a buzzer read as a light", "module.pitch(", "module.brightness("],
    ["dimmer", "no share", "now: (device) => module.brightness(module.device_pin(device))", "now: () => 1"],
    ["rainbow", "a strip without its last LED", "3 * module.device_leds(device))", "3 * module.device_leds(device) - 3)"],
    ["flames", "a panel one row late", "module.device_colors(device),", "module.device_colors(device) + 3 * 64,"],
    ["snake_leds", "LEDs one column to the right", "module.device_colors(device),", "module.device_colors(device) - 3,"],
    ["snake_leds", "the buttons exchanged", "module.set(device,", "module.set(1 - device,"],
    ["rainbow", "a strip told once", "reading.last = typeof now === \"number\" ? now : now.slice()", "reading.last = now"],
    ["screen", "a glass that begins one dot late", "bytesAt(module.device_dots(device),", "bytesAt(module.device_dots(device) + 1,"],
    ["screen", "a temperature that is not heard", "return set(message);", 'return message.what === "dht11_temperature" ? undefined : set(message);'],
    // The codes of the two are 3 and 4.
    ["screen", "a temperature for a humidity", "takes[what].code", "(7 - takes[what].code)"],
    ["gaps", "a game that no hand plays", "return set(message);", "return;"],
    ["restart", "no words", "unsaid = [{ ...first, lost }, ...more];", "unsaid = [];"],
    ["restart", "a mark at another line", "Math.abs(about)", "Math.abs(about) + 1"],
    ["restart", "no places", "module.project_room_for(places.length)", "0"],
  ];
  for (const [name, what, right, wrong] of seeds) {
    const it = await shownOf(name, await seededBoard(what.replaceAll(" ", "_"), right, wrong));
    assert.throws(() => assertAsNative(name, it), what);
  }
});

const WAITS_FOR_A_PRESS = `datatype message = Changed
fun follow (button, lamp, inbox) =
  case Process.receive inbox of
    Changed => (Pin.set (lamp, not (Pin.read button)); follow (button, lamp, inbox))
fun main ({button : Pin.input, lamp : Pin.output}, inbox) =
  (Process.watch (button, inbox, Changed); follow (button, lamp, inbox))
`;
const BUTTON_AND_LAMP = '[devices]\nbutton = { at = "GP14", pull = "up" }\nlamp = "GP15"\n';

test("a press wakes a program that waits for nothing else, and none that is paused", async () => {
  const program = built("wakes", WAITS_FOR_A_PRESS, { toml: BUTTON_AND_LAMP });
  async function turnsWhilePaused(made) {
    const { player, readings, turns, turnsDue, pass, hide } = await meeting(made);
    player.run(program, 1);
    pass(0.2 * SECOND_US);
    assert.equal(turnsDue(), 0);
    player.set(0, "pressed", 1);
    pass(0.1 * SECOND_US);
    assert.equal(readings.at(-1)?.reading, 1);
    hide(true);
    const before = turns();
    player.set(0, "pressed", 0);
    pass(0.1 * SECOND_US);
    const taken = turns() - before;
    hide(false);
    pass(0.1 * SECOND_US);
    assert.equal(readings.at(-1)?.reading, 0);
    return taken;
  }
  assert.equal(await turnsWhilePaused(), 0);
  assert.ok(await turnsWhilePaused(await seededBoard("wakes_while_paused", "taken && pausedAt === undefined", "taken")) > 0);
});

test("words that a frame has no room for come in the next, and never in another run", async () => {
  const program = built("fails_twice", `fun main {led : Pin.output} = Process.sleep (Time.fromSeconds 60)
fun careless () = (Process.sleep (Time.fromMilliseconds 100); ignore (60 div (List.length [] : int)))
fun reckless () = careless ()
`, { toml: '[devices]\nled = "GP15"\n[[process]]\nentry = "main"\n[[process]]\nentry = "careless"\n[[process]]\nentry = "reckless"\n' });
  const oneLine = ["const room = constants.frameLines", "const room = 1"];
  async function wordsSeen(made, isStopped) {
    const { player, lines, said, pass } = await meeting(made);
    player.run(program, 1);
    while (lines.length === 0) pass(1000);
    if (isStopped) player.run(blink, 1);
    pass(0.2 * SECOND_US);
    assertOrderly(said);
    return lines.map(({ text }) => /process (\w+) stopped/.exec(Buffer.from(text).toString())?.[1]);
  }
  const small = await seededBoard("one_line", oneLine);
  assert.deepEqual((await wordsSeen(small, false)).sort(), ["careless", "reckless"]);
  assert.equal((await wordsSeen(small, true)).length, 1);
  const keeps = await seededBoard("keeps_words", oneLine, ["unsaid = [];\n        turn++;", "turn++;"]);
  assert.equal((await wordsSeen(keeps, true)).length, 2);
});

test("a line longer than its room is cut, and says so", async () => {
  const { player, lines, pass } = await meeting();
  player.run(built("long", `fun main {led : Pin.output} = Log.line "${"a".repeat(constants.lineBytes + 20)}"\n`), 1);
  pass(0.1 * SECOND_US);
  assert.deepEqual(lines.map(({ text, cut }) => [text.length, cut]), [[constants.lineBytes, true]]);
  const [whole, cut] = [constants.wordsBytes, constants.wordsBytes + 1].map((count) => ofBoard(new Uint8Array(count)));
  assert.deepEqual([whole.cut, cut.cut, cut.text.length, cut.text.buffer.byteLength], [false, true, constants.wordsBytes, constants.wordsBytes]);
});

const settledPromises = () => new Promise((done) => setImmediate(done));

test("the program that was asked for last comes, and is fetched once", async () => {
  const waiting = [];
  const seen = [];
  const programs = madePrograms((name) => new Promise((come, fail) => waiting.push({ name, come, fail })));
  const ask = (name) => programs.ask(name, (program) => seen.push(program), () => seen.push(`no ${name}`));
  ask("a");
  ask("b");
  waiting[1].come("B");
  waiting[0].come("A");
  await settledPromises();
  assert.deepEqual(seen, ["B"]);
  ask("a");
  assert.deepEqual(seen, ["B", "A"]);
  ask("c");
  ask("a");
  waiting[2].fail(new Error());
  await settledPromises();
  ask("c");
  waiting[3].fail(new Error());
  await settledPromises();
  assert.deepEqual(seen, ["B", "A", "A", "no c"]);
  ask("d");
  programs.callOff();
  waiting[4].come("D");
  await settledPromises();
  assert.deepEqual(seen, ["B", "A", "A", "no c"]);
});

function handsOf({ madeHands }, ...parts) {
  const [key, other, knob, slider, label] = Array.from({ length: 5 }, () => new Stand());
  const done = [];
  const picture = { press() {}, turn() {} };
  const dials = ["temperature", "humidity"].map((of) => ({ of, slider: new Stand(), label: new Stand(), told: new Stand() }));
  const hands = madeHands({ keys: [key, other], knob, slider, label, dials, picture, does: (...what) => done.push(what) });
  const again = () => hands.place(parts.map((part) => ({ part, contacts: [] })), parts.map(() => true));
  again();
  return { hands, key, other, knob, slider, label, dials, done, again };
}
const handsOn = (...parts) => handsOf(theHands, ...parts);

test("a key holds the button as a pointer does, and neither lets go of the other's", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { key, done, again } = handsOn("button");
  const type = (kind, name, more = {}) => {
    const event = Object.assign(new Event(kind, { cancelable: true }), { key: name, ...more });
    key.dispatchEvent(event);
    t.mock.timers.tick(100);
    return event.defaultPrevented;
  };
  assert.equal(type("keydown", " "), true);
  // Held for long, a key comes again and again.
  assert.equal(type("keydown", " ", { repeat: true }), true);
  key.tell("pointerdown", 1);
  key.tell("lostpointercapture", 1);
  t.mock.timers.tick(100);
  assert.deepEqual(done, [[0, "pressed", 1]]);
  type("keyup", " ");
  type("keydown", "Enter");
  // One key goes up while another is down.
  type("keydown", " ");
  type("keyup", " ");
  // The page is left while the key is down.
  type("blur");
  assert.equal(type("keydown", "Tab"), false);
  assert.equal(type("keydown", "Enter", { metaKey: true }), false);
  assert.deepEqual(done.map(([, , value]) => value), [1, 0, 1, 0]);
  // A screen reader presses it by a click that has no pointer.
  key.dispatchEvent(Object.assign(new Event("click"), { detail: 0 }));
  t.mock.timers.tick(100);
  key.dispatchEvent(Object.assign(new Event("click"), { detail: 1 }));
  assert.deepEqual(done.splice(4).map(([, , value]) => value), [1, 0]);
  // Another program starts while a key is down, and the button takes the next one.
  type("keydown", " ");
  again();
  type("keydown", " ");
  assert.deepEqual(done.map(([, , value]) => value), [1, 0, 1, 0, 1, 1]);
});

// Two buttons, of which the board prints A at the second of the bench and B at its fourth.
function assertTwoButtons(t, made = theHands) {
  const { hands, key, other, done } = handsOf(made);
  const bench = [["light", "P0"], ["button", "A"], ["button", "P1"], ["button", "B"]].map(([part, name]) => ({ part, contacts: [name] }));
  hands.place(bench, [true, true, false, true]);
  assert.deepEqual([key, other].map((each) => each.attributes.get("aria-label")), ["Button A on the board", "Button B on the board"]);
  const type = (element, kind, name) => element.dispatchEvent(Object.assign(new Event(kind, { cancelable: true }), { key: name }));
  // Two thumbs at once, each on its own.
  key.tell("pointerdown", 1);
  other.tell("pointerdown", 2);
  key.tell("lostpointercapture", 1);
  t.mock.timers.tick(100);
  other.tell("lostpointercapture", 2);
  t.mock.timers.tick(100);
  assert.deepEqual(done.splice(0), [[1, "pressed", 1], [3, "pressed", 1], [1, "pressed", 0], [3, "pressed", 0]]);
  // With the focus on the one, each letter presses its own, with Shift or without, and the
  // space bar the one with the focus.
  for (const [down, up] of [["b", "B"], ["A", "a"], [" ", " "]]) {
    type(key, "keydown", down);
    t.mock.timers.tick(100);
    type(key, "keyup", up);
    t.mock.timers.tick(100);
  }
  assert.deepEqual(done.splice(0), [3, 1, 1].flatMap((device) => [[device, "pressed", 1], [device, "pressed", 0]]));
  // A pointer takes the focus to the other button, and the letter that is down stays down.
  type(key, "keydown", "a");
  other.tell("pointerdown", 1);
  key.dispatchEvent(Object.assign(new Event("blur"), { relatedTarget: other }));
  t.mock.timers.tick(100);
  assert.deepEqual(done.splice(0), [[1, "pressed", 1], [3, "pressed", 1]]);
  other.tell("lostpointercapture", 1);
  t.mock.timers.tick(100);
  type(other, "keyup", "a");
  t.mock.timers.tick(100);
  assert.deepEqual(done.splice(0), [[3, "pressed", 0], [1, "pressed", 0]]);
  // No key stays down behind the focus.
  type(key, "keydown", "b");
  type(key, "blur");
  t.mock.timers.tick(100);
  assert.deepEqual(done, [[3, "pressed", 1], [3, "pressed", 0]]);
  // Two with no letter have their contacts' names.
  hands.place(["P5", "P11"].map((name) => ({ part: "button", contacts: [name] })), [true, true]);
  assert.deepEqual([key, other].map((each) => each.attributes.get("aria-label")), ["The button on P5", "The button on P11"]);
}

test("two buttons are pressed by two thumbs, and each by the key with its letter", async (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  assertTwoButtons(t);
  const seeds = [
    ["buttons in each other's place", "button.place(devices[number])", "button.place(devices[1 - number])"],
    ["a letter that presses the other", "buttons[letters.indexOf(key)]", "buttons[1 - letters.indexOf(key)]"],
    ["a letter let go by the other's pointer", "lettersStay && letters", "false && letters"],
    ["a key that stays down", "button.letKeysGo(lettersStay);", "undefined;"],
  ];
  for (const [what, right, wrong] of seeds) {
    const made = await seeded("hands.js", what.replaceAll(/\W/g, "_"), right, wrong);
    assert.throws(() => assertTwoButtons(t, made), assert.AssertionError, what);
  }
});

test("a thermometer has a slider for each number, over what its part takes", () => {
  const { dials: [temperature, humidity], label, done } = handsOn("screen", "dht11");
  assert.deepEqual([temperature.label.hidden, humidity.label.hidden, label.hidden], [false, false, true]);
  assert.deepEqual([temperature, humidity].map(({ told }) => told.textContent), ["21.0 \u00b0C", "45 %"]);
  assert.deepEqual([humidity.slider.min, humidity.slider.max, humidity.slider.step], ["50", "1000", "10"]);
  temperature.slider.valueAsNumber = -35;
  temperature.slider.tell("input", 0);
  humidity.slider.valueAsNumber = 900;
  humidity.slider.tell("input", 0);
  assert.deepEqual(done, [[1, "dht11_temperature", -35], [1, "dht11_humidity", 900]]);
  assert.deepEqual([temperature, humidity].map(({ told }) => told.textContent), ["-3.5 \u00b0C", "90 %"]);
  const other = handsOn("dht22");
  other.dials[1].slider.valueAsNumber = 505;
  other.dials[1].slider.tell("input", 0);
  assert.deepEqual([other.done, other.dials[1].told.textContent], [[[0, "dht22_humidity", 505]], "50.5 %"]);
  assert.ok(handsOn("button").dials.every((dial) => dial.label.hidden));
});

// The dots that the outline of a glass covers.
function covered(outline) {
  const dots = new Uint8Array(128 * 64);
  for (const [, left, top, width, back] of outline.matchAll(/M(\d+) (\d+)h(\d+)v1h-(\d+)z/g)) {
    assert.ok(width === back && Number(left) + Number(width) <= 128);
    dots.fill(1, 128 * Number(top) + Number(left), 128 * Number(top) + Number(left) + Number(width));
  }
  return dots;
}

test("the outline of a glass covers its lit dots and no others", async () => {
  const it = await shownOf("screen");
  const glass = it.readings.findLast(({ part }) => part === "screen").reading;
  // The corners, two rows of which the one goes on in the next, and dots by themselves.
  const corners = Uint8Array.from({ length: 128 * 64 }, (_, i) => Number([0, 127, 128, 129, 131, 8064, 8191].includes(i) || (i > 1100 && i < 1200)));
  const all = new Uint8Array(128 * 64).fill(1);
  const isRight = (draw) => [glass, corners, all].forEach((dots) => assert.deepEqual(covered(draw(dots)), dots));
  assert.ok(glass.includes(1));
  isRight(outlined);
  assert.equal(outlined(new Uint8Array(128 * 64)), "");
  const wrong = await seeded("pico.js", "a_column_to_the_right", "`M${from % width}", "`M${from % width + 1}");
  assert.throws(() => isRight(wrong.outlined));
});

// The page's picture, on the drawing that the site has.
function pictureOf({ madePico } = pictures) {
  const [svg] = /<svg viewBox="0 0 336 208"[^]*?<\/svg>/.exec(page);
  const root = elementOf(`<div>${svg}</div>`);
  const over = { buttons: [new Stand(), new Stand()], potentiometer: new Stand() };
  const picture = madePico(root, over);
  const lay = (...devices) => picture.place(devices.map(([part, contact, width = 1]) => ({ field: part, part, contacts: [contact], width, height: 1 })));
  const part = (name) => root.querySelector(`svg [data-part="${name}"]`);
  return { root, over, picture, lay, part };
}
const seen = ({ root }) => [...root.querySelectorAll(".leds circle")].map((lens) => lens.getAttribute("fill"));

function assertStripShows(made) {
  const it = pictureOf(made);
  const [red, green, blue] = [[255, 0, 0], [0, 255, 0], [0, 0, 255]];
  assert.deepEqual(it.lay(["strip", "GP15", 33]), [true]);
  assert.deepEqual(seen(it), Array(33).fill("#000"));
  it.picture.show(0, Uint8Array.from([red, green, blue, ...Array(29).fill(red), blue].flat()));
  assert.deepEqual([...seen(it).slice(0, 3), seen(it)[32]], [red, green, blue, blue].map((color) => `rgb(${color.join(" ")})`));
  // The first at the right, and the last at the left of a second row.
  const [first, second, last] = [0, 1, 32].map((i) => it.root.querySelectorAll(".led")[i].getAttribute("transform"));
  assert.deepEqual([first, second, last], ["translate(318 227)", "translate(308 227)", "translate(8 237)"]);
  it.picture.darken();
  assert.deepEqual(seen(it), Array(33).fill("#000"));
  it.lay(["strip", "GP15", 2]);
  assert.equal(seen(it).length, 2);
}

function assertScreenShows(made) {
  const { root, over, picture, lay, part } = pictureOf(made);
  const outline = () => root.querySelector(".dots").getAttribute("d");
  const bench = [["button", "GP14"], ["screen", "I2C"], ["buzzer", "GP16"]];
  assert.deepEqual(lay(...bench), [true, true, true]);
  assert.deepEqual([...over.buttons, over.potentiometer].map(({ hidden }) => hidden), [false, true, true]);
  assert.deepEqual(["button", "screen", "buzzer", "light", "strip"].map((name) => part(name).classList.contains("away")), [false, false, false, true, true]);
  // The two wires begin at GP4 and at GP5, and the picture is higher by the screen.
  assert.deepEqual([...part("screen").querySelectorAll(".wire.signal")].map((wire) => wire.getAttribute("d").split("L")[0]), ["M260 54", "M250 54"]);
  assert.equal(root.querySelector("svg").getAttribute("viewBox"), "0 -178 336 386");
  const { top: low } = over.buttons[0].style;
  picture.show(1, Uint8Array.from({ length: 128 * 64 }, (_, i) => Number(i === 130)));
  assert.equal(outline(), "M2 1h1v1h-1z");
  picture.show(2, 440);
  assert.equal(outline(), "M2 1h1v1h-1z");
  picture.darken();
  assert.equal(outline(), "");
  lay(["button", "GP14"]);
  assert.equal(root.querySelector("svg").getAttribute("viewBox"), "0 0 336 208");
  assert.ok(parseFloat(low) > parseFloat(over.buttons[0].style.top), "the button's place does not follow the picture");
}

test("the picture has the parts of the bench, and each shows what it is told", async () => {
  assertStripShows();
  assertScreenShows();
  const seeds = [
    [assertStripShows, "red for green", "colors[3 * i], colors[3 * i + 1]", "colors[3 * i + 1], colors[3 * i]"],
    [assertStripShows, "a strip laid one LED short", "layStrip(count);", "layStrip(count - 1);"],
    [assertScreenShows, "a glass that stays", 'dots.setAttribute("d", "")', "undefined"],
    [assertScreenShows, "a button out of reach", 'i > 0 || !has("button")', "true"],
    [assertScreenShows, "one wire of two", "ways.forEach(", "ways.slice(1).forEach("],
  ];
  for (const [check, what, right, wrong] of seeds) {
    const made = await seeded("pico.js", what.replaceAll(" ", "_"), right, wrong);
    assert.throws(() => check(made), what);
  }
});

// The page's picture of the Interstate 75 W, and what its panel was given.
async function wallOf(seed) {
  const [drawn] = /<div class="drawn" data-board="interstate75w"[^]*?<\/svg><\/div>/.exec(page);
  const root = elementOf(drawn);
  const over = { buttons: [new Stand(), new Stand()], potentiometer: new Stand() };
  const given = [];
  const made = { walls: 0 };
  const { madeInterstate75w } = seed ?? await import(pathToFileURL(join(SITE, "interstate75w.js")));
  const picture = madeInterstate75w(root, () => { made.walls++; return (colors) => given.push(colors); }, over);
  const lay = (...devices) => picture.place(devices.map(([part, contact]) => ({ field: part, part, contacts: [contact], width: 1, height: 1 })));
  const at = (contact) => root.querySelector(`svg [data-contact="${contact}"]`);
  return { root, over, given, made, picture, lay, at };
}

async function assertBoardShows(seed) {
  const { root, over, given, made, picture, lay, at } = await wallOf(seed);
  assert.equal(made.walls, 0);
  // What is the board's own has its place, and what would hang on it has none.
  assert.deepEqual(lay(["button", "B"], ["button", "A"], ["strip", "LED"], ["panel", "HUB75"], ["light", "SDA"], ["button", "BOOT"]),
    [true, true, true, true, false, false]);
  assert.deepEqual([...over.buttons, over.potentiometer].map(({ hidden }) => hidden), [false, false, true]);
  const colors = new Uint8Array(3 * 64 * 32).fill(7);
  picture.show(3, colors);
  picture.show(2, Uint8Array.of(0, 0, 255));
  assert.equal(given.at(-1), colors);
  assert.equal(root.querySelector("svg .lens").getAttribute("fill"), "rgb(0 0 255)");
  picture.press(0, true);
  assert.deepEqual(["A", "B", "BOOT"].map((name) => at(name).classList.contains("down")), [false, true, false]);
  assert.deepEqual([picture.deviceAt(at("B")), picture.deviceAt(at("A")), picture.deviceAt(root.querySelector(".wall"))], [0, 1, 3]);
  assert.equal(picture.described("HUB75"), "HUB75, the socket for a panel");
  picture.darken();
  assert.deepEqual([given.at(-1), root.querySelector("svg .lens").getAttribute("fill")], [undefined, "#000"]);
  lay(["panel", "HUB75"]);
  assert.deepEqual(over.buttons.map(({ hidden }) => hidden), [true, true]);
  assert.equal(made.walls, 1);
}

test("the Interstate 75 W has what is its own, and each shows what it is told", async () => {
  await assertBoardShows();
  const seeds = [
    ["a panel that is not told", "light(reading)", "light(undefined)"],
    ["a panel that stays lit", "light(undefined);", ""],
  ];
  for (const [what, right, wrong] of seeds) {
    const made = await seeded("interstate75w.js", what.replaceAll(" ", "_"), [right, wrong]);
    await assert.rejects(assertBoardShows(made), assert.AssertionError, what);
  }
});

// The micro:bit's LEDs by their light, in rows from the top, and its two buttons.
async function assertFaceShows(seed) {
  const [svg] = /<svg class="face"[^]*?<\/svg>/.exec(page);
  const root = elementOf(`<div>${svg}</div>`);
  const over = { buttons: [new Stand(), new Stand()], potentiometer: new Stand() };
  const { madeMicrobit } = seed ?? await import(pathToFileURL(join(SITE, "microbit.js")));
  const picture = madeMicrobit(root, over);
  const at = (contact) => root.querySelector(`svg [data-contact="${contact}"]`);
  const lay = (...devices) => picture.place(devices.map(([part, contact]) => ({ field: contact, part, contacts: [contact], width: 0, height: 0 })));
  const lit = () => [...root.querySelectorAll("svg .glow")].flatMap((glow, led) => (Number(glow.getAttribute("opacity")) > 0 ? [[led, Number(glow.getAttribute("opacity"))]] : []));
  // P4 is the pin of COL1: an LED's column there, and nothing for a light on the contact.
  assert.deepEqual(lay(["button", "B"], ["matrix", "ROW2"], ["matrix", "COL1"], ["light", "P4"], ["button", "P5"], ["light", "P0"]), [true, true, true, false, true, false]);
  assert.deepEqual(lit(), []);
  const colors = new Uint8Array(75);
  colors[3 * 7] = 255;
  colors[3 * 24] = 136;
  picture.show(1, colors);
  assert.deepEqual(lit(), [[7, 1], [24, 0.757]]);
  // The LED 7 is the third of the second row.
  const [dark] = [...at("ROW2").querySelectorAll(".lamp")].slice(2).map((lamp) => ["x", "y"].map((name) => Number(lamp.getAttribute(name))));
  assert.deepEqual(dark, [157.5, 54.5]);
  // B is the program's first button, at the right, and A, by its name of a contact, the second.
  const [first, second] = over.buttons.map(({ style }) => parseFloat(style.left));
  assert.ok(first > 70 && second < 5, `${first} ${second}`);
  picture.press(0, true);
  assert.deepEqual(["A", "B"].map((name) => at(name).classList.contains("down")), [false, true]);
  assert.deepEqual(["ROW2", "P4", "A"].map((name) => picture.deviceAt(at(name))), [1, 2, 4]);
  assert.equal(picture.described("COL1"), "P4, and COL1, a column of the LEDs");
  picture.darken();
  assert.deepEqual(lit(), []);
}

test("the micro:bit has its LEDs and both of its buttons, and each shows what it is told", async () => {
  await assertFaceShows();
  const seeds = [
    ["microbit.js", "an LED late", "reading[3 * led]", "reading[3 * led + 3]"],
    ["microbit.js", "LEDs that stay lit", "light(() => 0)", "undefined"],
    ["microbit.js", "a third as bright as the whole", "encoded(lightOf(led))", "Math.ceil(lightOf(led))"],
    ["own_parts.js", "one button of two", ".slice(0, over.buttons.length)", ".slice(0, 1)"],
    ["own_parts.js", "the first button pressed for the second", "buttons[button]", "buttons[1 - button]"],
  ];
  for (const [file, what, right, wrong] of seeds) {
    const name = what.replaceAll(" ", "_");
    let made = await seeded(file, name, right, wrong);
    if (file === "own_parts.js") {
      made = await seeded("microbit.js", `${name}_drawn`, 'from "./own_parts.js"', `from "${pathToFileURL(join(WORK, `${name}.mjs`))}"`);
    }
    await assert.rejects(assertFaceShows(made), assert.AssertionError, what);
  }
});

// Each LED of the panel is lit by its own color, which is as bright on the page as its
// light is, and one with no light is a lens all the same.
function assertLights({ lightsOf }) {
  const colors = new Uint8Array(3 * 64 * 32);
  colors.set([255, 0, 0], 0);
  colors.set([0, 0, 255], 3 * 64);
  colors.set([170, 110, 0], 3 * 2047);
  const lights = lightsOf(colors);
  const [red, unlit, blue, last] = [0, 1, 64, 2047].map((led) => [...lights.subarray(4 * led, 4 * led + 4)]);
  assert.equal(lights.length, 4 * 64 * 32);
  assert.ok(unlit.every((part, i) => i === 3 || part < 40));
  assert.deepEqual([red, blue], [[255, unlit[1], unlit[2], 255], [unlit[0], unlit[1], 255, 255]]);
  assert.deepEqual(last, [213, 175, unlit[2], 255]);
}

test("a panel's LEDs have the colors that the program gave them", async () => {
  const wall = await import(pathToFileURL(join(SITE, "led_wall.js")));
  assertLights(wall);
  assert.doesNotThrow(() => wall.madeWall({ getContext: () => null })(new Uint8Array(3 * 64 * 32)));
  const seeds = [
    ["red for blue on the panel", "colors[3 * led + part]", "colors[3 * led + 2 - part]"],
    ["a row shifted on the panel", "colors[3 * led + part]", "(colors[3 * (led + 64) + part] ?? 0)"],
  ];
  for (const [what, right, wrong] of seeds) {
    const made = await seeded("led_wall.js", what.replaceAll(" ", "_"), right, wrong);
    assert.throws(() => assertLights(made), assert.AssertionError, what);
  }
});

test("a board of another kind may be long in coming, as the first", () => {
  let silences = 0;
  const player = madePlayer({ send() {}, atFrame() {}, started() {}, refused() {}, shown() {}, silent: () => { silences++; } });
  const wait = () => { for (let i = 0; i < 20; i++) player.second(); };
  player.run(blink, 1);
  player.take({ message: "started", run: 1 });
  player.another();
  assert.equal(player.hasAnswered(), false);
  player.run(blink, 1);
  wait();
  assert.equal(silences, 0);
  player.take({ message: "started", run: 2 });
  player.run(blink, 1);
  wait();
  assert.equal(silences, 1);
});

// One board's worker, and then another's: each worker by the name of its board, with what
// it was sent and whether it has ended.
function assertBoardsChange({ madeSeat }) {
  const workers = [];
  const player = madePlayer({
    send: (message) => seat.worker().sent.push(message.message), atFrame() {}, started() {}, refused() {}, shown() {},
    silent() { assert.fail("a board that has not come yet was given up"); },
  });
  const seat = madeSeat("pico", {
    made(name) {
      workers.push({ name, sent: [], hasEnded: false });
      return workers.at(-1);
    },
    ended(worker) { worker.hasEnded = true; },
    player: () => player,
  });
  const boards = () => workers.map(({ name, sent, hasEnded }) => [name, sent.length, hasEnded]);
  // A board that never answers, with none before it, is none that runs here.
  player.run(blink, 1);
  assert.deepEqual([seat.fell(), boards()], ["none_runs", [["pico", 1, true]]]);
  player.run(blink, 1);
  player.take({ message: "started", run: 2 });
  seat.change("interstate75w");
  assert.deepEqual([seat.board(), boards()], ["interstate75w", [["pico", 1, true], ["pico", 1, true]]]);
  player.stop();
  player.run(blink, 1);
  assert.deepEqual(boards().slice(2), [["interstate75w", 1, false]]);
  // Its files may be long in coming, and where they do not, it can be asked for again.
  for (let i = 0; i < 20; i++) player.second();
  assert.equal(seat.fell(), "not_come");
  player.run(blink, 1);
  assert.deepEqual(boards().slice(2), [["interstate75w", 1, true], ["interstate75w", 1, false]]);
  player.take({ message: "started", run: 4 });
  assert.equal(seat.fell(), "failed");
}

test("a program runs on the board that it is for, and the other board is gone", async () => {
  assertBoardsChange(await import(pathToFileURL(join(SITE, "seat.js"))));
  const seeds = [
    ["a board that keeps its worker", "around.ended(worker);\n        worker = undefined;", "around.ended(worker);"],
    ["a worker that is not ended", "around.ended(worker);", ";"],
    ["a board that has answered before it came", "around.player().another();", ""],
    ["a page that forgets the first board", "hasAnyAnswered ||= around.player().hasAnswered();", ""],
  ];
  for (const [what, right, wrong] of seeds) {
    const made = await seeded("seat.js", what.replaceAll(" ", "_"), right, wrong);
    assert.throws(() => assertBoardsChange(made), assert.AssertionError, what);
  }
});

test("an LED has the hue that was sent, and a brightness that shows", () => {
  assert.equal(colorOf([0, 0, 0]), "#000");
  assert.equal(colorOf([255, 255, 255]), "rgb(255 255 255)");
  assert.equal(colorOf([255, 0, 0]), "rgb(255 0 0)");
  const [red, green, blue] = colorOf([40, 20, 0]).match(/\d+/g).map(Number);
  assert.ok(red > 160 && red < 255 && green > red / 2 && green < red && blue === 0);
});

test("a button is down while its pointer is, and for a tap long enough to be seen", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { key, done } = handsOn("light", "button");
  key.tell("pointerdown", 1);
  key.tell("pointerdown", 2);
  key.tell("lostpointercapture", 2);
  t.mock.timers.tick(20);
  assert.deepEqual(done, [[1, "pressed", 1]]);
  key.tell("lostpointercapture", 1);
  t.mock.timers.tick(20);
  assert.deepEqual(done, [[1, "pressed", 1]]);
  t.mock.timers.tick(60);
  assert.deepEqual(done, [[1, "pressed", 1], [1, "pressed", 0]]);
});

test("a knob follows the pointer that took it, and no other", () => {
  const { knob, slider, label, done } = handsOn("potentiometer");
  assert.equal(label.hidden, false);
  assert.equal(handsOn("button").label.hidden, true);
  knob.tell("pointermove", 1, 90, 50);
  knob.tell("pointerdown", 1, 50, 10);
  knob.tell("pointerdown", 2, 50, 90);
  knob.tell("pointermove", 2, 10, 50);
  assert.deepEqual(done, []);
  knob.tell("pointermove", 1, 90, 50);
  assert.equal(done.length, 1);
  const { low, high, start } = takes.turn;
  assert.ok(Math.abs(done[0][2] - (start + (high - low) / 3)) < 2);
  slider.valueAsNumber = 255;
  slider.tell("input", 0);
  assert.deepEqual(done.at(-1), [0, "turn", high]);
});

test("the picture has one part for each of its places, and each contact of the board", () => {
  const stand = (...devices) => standing(devices.map(([part, contact]) => ({ part, contacts: [contact] })));
  assert.deepEqual(stand(["light", "LED"], ["light", "GP15"], ["light", "GP16"], ["button", "GP14"]), ["LED", "light", undefined, "button"]);
  assert.deepEqual(stand(["potentiometer", "A0"], ["buzzer", "GP16"], ["none", "GP18"]), ["potentiometer", undefined, undefined]);
  assert.deepEqual(stand(["button", "LED"], ["light", "GP23"]), [undefined, undefined]);
  assert.deepEqual(stand(["screen", "I2C"], ["screen", "GP6/GP7"], ["strip", "GP2"], ["dht22", "GP17"], ["potentiometer", "A0"]),
    ["screen", undefined, "strip", "dht22", undefined]);
});

test("a value that the part does not take, or that 32 bits do not hold, changes nothing", async () => {
  const strange = [2 ** 32, 2 ** 32 + 65535, -(2 ** 32), 65536, -1, 0.5, NaN, Infinity];
  async function lightAfter(value, device, made) {
    const { player, readings, pass } = await meeting(made);
    player.run(example("dimmer"), 1);
    pass(0.2 * SECOND_US);
    player.set(device, "turn", value);
    pass(0.2 * SECOND_US);
    return readings.at(-1).reading;
  }
  for (const value of strange) assert.ok(Math.abs((await lightAfter(value, 0)) - 0.5) < 0.01, String(value));
  for (const device of [1, 7, -1, 2 ** 32, 0.5]) assert.ok(Math.abs((await lightAfter(0, device)) - 0.5) < 0.01, String(device));
  const wraps = await seededBoard("wraps", "!fitsSigned(value)", "false");
  assert.ok((await lightAfter(2 ** 32, 0, wraps)) < 0.01);
});

test("the page sends a hand's value for the program that runs alone", () => {
  const { player, sent, frame } = pageAlone();
  player.set(0, "pressed", 1);
  player.run(blink, 1);
  player.set(0, "pressed", 1);
  player.take({ message: "started", run: 1 });
  player.set(0, "pressed", 1);
  player.stop();
  player.set(0, "pressed", 0);
  frame();
  assert.deepEqual(sent, ["run 1", "set 1", "stop 1"]);
});

test("a buzzer beside another PWM output has no part, nor has the other", async () => {
  const program = built("doubt", `fun main {speaker : Pwm.output, glow : Pwm.output, lamp : Pin.output} =
  (ignore (Pwm.set (glow, 1000000, 500000)); Pin.set (lamp, true); Tone.set (speaker, 440);
   Process.sleep (Time.fromSeconds 5))
`, { toml: 'libraries = ["tone"]\n[devices]\nspeaker = { at = "GP16", end = "low" }\nglow = "GP18"\nlamp = "GP15"\n', libraries: ["tone"] });
  const { player, bench, readings, pass } = await meeting();
  player.run(program, 1);
  pass(0.2 * SECOND_US);
  assert.deepEqual(bench().map(({ field, part, contacts, width }) => [field, part, contacts[0], width]).sort(),
    [["glow", "none", "GP18", 0], ["lamp", "light", "GP15", 1], ["speaker", "none", "GP16", 0]]);
  assert.deepEqual(readings.map(({ part, reading }) => [part, reading]), [["light", 1]]);
});

test("a program that the visitor changed is built in the page and runs on the board", async () => {
  const { builder, answer, end } = await madeCompiler(SITE);
  const project = readFileSync("web/examples/blink.toml", "utf8");
  const program = readFileSync("examples/blink/blink.sml", "utf8").replaceAll("onds 250", "onds 120");
  builder.build({ name: "blink", project, program });
  const { what, image, places, libraries } = await answer();
  await end();
  assert.equal(what, "built");
  const { player, light, said, pass } = await meeting();
  player.run({ image, places, libraries }, 1);
  pass(0.45 * SECOND_US);
  assertSwitchedAt(light, [0, 120, 240, 360]);
  assertOrderly(said);
});

test("a refusal of the load is said in the board's words", async () => {
  const program = built("elsewhere", readFileSync("examples/blink/blink.sml", "utf8"), { toml: '[devices]\nled = "GP23"\n' });
  const { player, words, said, pass } = await meeting();
  player.run(program, 1);
  pass(0.1 * SECOND_US);
  const told = Buffer.from(words[0]).toString();
  assert.deepEqual(said.find(({ message }) => message === "refused").marks, [{ source: "project", line: 2, from: 0, to: 0 }]);
  assert.match(told, /^elsewhere\.toml:2: led = "GP23": this board has no output pin GP23\./);
  assert.equal(told, natively("elsewhere", program, 0, []).words.map((line) => `${line}\n`).join(""));
});

test("the lines that the board had no room for are counted before its words", () => {
  const line = (by, text, lost = 0) => ({ by, text: Buffer.from(text), cut: false, lost, marks: [] });
  assert.deepEqual(saidIn({ lines: [line("program", "a"), line("board", "b", 2)], lost: 1 }).map(({ text, isOfBoard }) => [text, isOfBoard]),
    [["a", false], ["(2 lines were not kept)", false], ["b", true], ["(1 line was not kept)", false]]);
});

test("a knob goes with the hand by the shorter way, and stops at its ends", () => {
  assert.equal(turned(0.5, 0, 27), 0.6);
  assert.ok(Math.abs(turned(0.5, 170, -163) - 0.6) < 1e-9);
  assert.ok(Math.abs(turned(0.5, -170, 163) - 0.4) < 1e-9);
  assert.equal(turned(0.9, 0, 90), 1);
  assert.equal(turned(0.1, 0, -90), 0);
  assert.deepEqual([0, 1].map((share) => valueAt("turn", share)), [takes.turn.low, takes.turn.high]);
});

// Such programs change what the page sees, or speak, many times in each run.
const RESTLESS = {
  switches: `fun turn (led, high) = (Pin.set (led, high); turn (led, not high))
fun main {led : Pin.output} = turn (led, true)
`,
  speaks: `fun again led = (Log.line ""; again led)
fun main {led : Pin.output} = (Log.line "first"; again led)
`,
};

for (const [name, program] of Object.entries(RESTLESS)) {
  test(`a program that ${name} without rest gets one bounded message in a frame`, async () => {
    const { player, said, lines, pass } = await meeting();
    player.run(built(name, program), 1);
    pass(0.5 * SECOND_US);
    assertOrderly(said);
    const shown = shownIn(said);
    assert.ok(shown.length > 20 && shown.length <= (0.5 * SECOND_US) / FRAME_US + 1, `${shown.length} messages in 30 frames`);
    assert.ok(shown.every(({ activity }) => activity === "busy"));
    assert.ok(shown.every((frame) => frame.lines.length <= constants.frameLines && frame.changes.length <= 1));
    if (name === "speaks") {
      assert.equal(Buffer.from(lines[0].text).toString(), "first");
      assert.ok(shown.some((frame) => frame.lost + frame.lines.reduce((sum, { lost }) => sum + lost, 0) > 0));
    }
  });
}

// How many turns the loop of a program without rest takes once this was done to it.
async function turnsBehind(done, made) {
  const it = await meeting(made);
  it.player.run(built("rest", RESTLESS.switches), 1);
  it.pass(0.05 * SECOND_US);
  assert.ok(it.turns() > 5);
  const before = it.turns();
  done(it);
  it.pass(0.1 * SECOND_US);
  return it.turns() - before;
}

// A turn may come before the page's message does, and the one behind it is called off.
test("a stop and a hidden page end the loop", async () => {
  const stops = ({ player }) => player.stop();
  const hides = ({ hide }) => hide(true);
  assert.ok(await turnsBehind(stops) <= 2);
  assert.ok(await turnsBehind(hides) <= 2);
  const deaf = await seededBoard("deaf_to_stop", "return stop();", "return;");
  assert.ok(await turnsBehind(stops, deaf) > 5);
  const awake = await seededBoard("awake_while_hidden", "around.now();\n        turn++;", "around.now();");
  assert.ok(await turnsBehind(hides, awake) > 5);
});

test("a run behind another leaves one loop", async () => {
  async function loops(made) {
    const { player, pass, turnsDue } = await meeting(made);
    const program = built("loops", RESTLESS.switches);
    player.run(program, 1);
    player.run(program, 1);
    pass(0.1 * SECOND_US);
    return turnsDue();
  }
  assert.equal(await loops(), 1);
  assert.ok(await loops(await seededBoard("every_turn", "if (mine === turn)", "if (true)")) > 1);
});

test("a program refused in a hidden page leaves the next one unpaused", async () => {
  const { player, light, pass, hide } = await meeting();
  player.run(alone(new Uint8Array(100)), 1);
  hide(true);
  pass(0.1 * SECOND_US);
  hide(false);
  player.run(blink, 1);
  pass(0.6 * SECOND_US);
  assertSwitchedAt(light.map(({ time, reading }) => ({ time: time - 0.1 * SECOND_US, reading })), [0, 250, 500]);
});

test("a text shows what a screen would not", () => {
  const place = { textContent: "" };
  show(place, "a\u202Eb\u0007\u200B\u00ADc \u00E9", "d\ne");
  assert.equal(place.textContent, "a<U+202E>b<U+0007><U+200B><U+00AD>c \u00E9\nd<U+000A>e");
});
