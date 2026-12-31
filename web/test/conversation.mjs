// SPDX-License-Identifier: BSD-2-Clause
//
// The page's and the worker's code as the site has it, talking with one another on a
// clock of this test's own, with the board's module between them:
//
//	node --test conversation.mjs
//
// SITE is the site's directory, SMLMC the compiler and WORK a directory of this
// test's own, in the environment.

import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";

const { SITE, SMLMC, WORK } = process.env;
const FRAME_US = 16_667;
// What a turn of either side takes.
const A_TURN_US = 1000;
const SECOND_US = 1_000_000;

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

const { madePlayer } = await import(pathToFileURL(join(SITE, "player.js")));
const { constants } = await import(pathToFileURL(join(SITE, "page_tables.js")));
const { show } = await import(pathToFileURL(join(SITE, "text.js")));
const { madeBoard } = await import(pathToFileURL(join(SITE, "board.js")));
const module = readFileSync(join(SITE, "page.wasm"));
const blink = readFileSync(join(SITE, "blink.img"));

// The image of a program with a light on GP15.
function built(name, program) {
  const [toml, sml, image] = ["toml", "sml", "img"].map((kind) => join(WORK, `${name}.${kind}`));
  writeFileSync(toml, '[devices]\nled = "GP15"\n');
  writeFileSync(sml, program);
  execFileSync(SMLMC, ["build", toml, sml, image]);
  return readFileSync(image);
}

// The site's board.js with one place of it changed: a fault that a test must see.
async function seededBoard(name, right, wrong) {
  const code = readFileSync(join(SITE, "board.js"), "utf8");
  assert.ok(code.includes(right), `the seed ${name} has no place`);
  const imports = code.replace(right, wrong).replaceAll('from "./', `from "${pathToFileURL(SITE)}/`);
  const path = join(WORK, `${name}.mjs`);
  writeFileSync(path, imports);
  return (await import(pathToFileURL(path))).madeBoard;
}

// A page and its board's worker, whose messages take no time, and everything that they
// say to one another with its time.
async function meeting(made = madeBoard) {
  let now = 7 * SECOND_US;
  const began = now;
  const due = [];
  const said = [];
  const light = [];
  const lines = [];
  const at = (time, work) => due.push({ time, work });
  let hidden = false;
  let waiting = [];
  let turns = 0;
  let turnsDue = 0;

  const board = await made(module, {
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
      at(now, () => player.take(message));
    },
  });
  const player = madePlayer({
    send: (message) => {
      said.push({ time: now - began, from: "page", ...message });
      at(now, () => board(message));
    },
    atFrame: (work) => (hidden ? waiting.push(work) : at((Math.floor(now / FRAME_US) + 1) * FRAME_US, work)),
    started: () => {},
    refused: () => {},
    shown: ({ changes, lines: more }) => {
      for (const { reading } of changes) light.push({ time: now - began, reading });
      lines.push(...more);
    },
  });

  return {
    player, said, light, lines,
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
  assert.deepEqual(bench, [{ field: "", part: "light", contacts: ["GP15"], width: 1, height: 1 }]);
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
    player.run(image, 1);
    pass(SECOND_US);
    assert.deepEqual(said.filter(({ from }) => from === "board").map(({ message, why }) => [message, why]), [["refused", why]]);
    assertOrderly(said);
  }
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
    const image = built("loops", RESTLESS.switches);
    player.run(image, 1);
    player.run(image, 1);
    pass(0.1 * SECOND_US);
    return turnsDue();
  }
  assert.equal(await loops(), 1);
  assert.ok(await loops(await seededBoard("every_turn", "if (mine === turn)", "if (true)")) > 1);
});

test("a program refused in a hidden page leaves the next one unpaused", async () => {
  const { player, light, pass, hide } = await meeting();
  player.run(new Uint8Array(100), 1);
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
