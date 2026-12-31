// SPDX-License-Identifier: BSD-2-Clause
//
// The page's and the worker's code as the site has it, talking with one another on a
// clock of this test's own, with the board's module between them:
//
//	node --test conversation.mjs
//
// SITE is the site's directory, SMLMC the compiler, RUNNER the native build of the same
// board (runtime/ports/page/page_runner.c) and WORK a directory of this test's own, in
// the environment.

import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { madeCompiler } from "./compiler.mjs";

const { SITE, SMLMC, RUNNER, WORK } = process.env;
const FRAME_US = 16_667;
// What a turn of either side takes.
const A_TURN_US = 1000;
const SECOND_US = 1_000_000;

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

const { madePlayer } = await import(pathToFileURL(join(SITE, "player.js")));
const { constants, library, takes } = await import(pathToFileURL(join(SITE, "page_tables.js")));
const { saidIn } = await import(pathToFileURL(join(SITE, "console.js")));
const { madeHands, turned, valueAt } = await import(pathToFileURL(join(SITE, "hands.js")));
const { madePrograms } = await import(pathToFileURL(join(SITE, "programs.js")));
const { standing } = await import(pathToFileURL(join(SITE, "picture.js")));
const { show } = await import(pathToFileURL(join(SITE, "text.js")));
const { madeBoard, ofBoard } = await import(pathToFileURL(join(SITE, "board.js")));
const module = readFileSync(join(SITE, "page.wasm"));

// An example as the site has it, with the libraries that its tab names.
const page = readFileSync(join(SITE, "index.html"), "utf8");
function example(name) {
  const [, libraries] = new RegExp(`data-example="${name}" data-libraries="([^"]*)"`).exec(page);
  const [image, places] = ["img", "places"].map((kind) => readFileSync(join(SITE, `${name}.${kind}`)));
  return { image, places, libraries: libraries.split(" ").filter((each) => Object.hasOwn(library, each)) };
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
function natively(name, { image, places, libraries }, ms, hands) {
  const [file, project] = ["img", "project"].map((kind) => join(WORK, `native_${name}.${kind}`));
  writeFileSync(file, image);
  writeFileSync(project, places);
  const bits = libraries.reduce((sum, each) => sum | (1 << library[each].code), 0);
  const script = hands.map(([at, device, what, value]) => `${at * 1000}:${device}:${takes[what].code}:${value}`);
  const seen = execFileSync(RUNNER, [file, "500000", "3000", project, String(bits), ...script], { encoding: "utf8" });
  const acts = (shown) => [...seen.matchAll(shown)].map(([, time, value]) => ({ ms: Number(time) / 1000, value })).filter((act) => act.ms < ms);
  return {
    levels: acts(/^(\d+) pin 15 (low|high)$/gm).map(({ ms, value }) => ({ ms, value: value === "high" ? 1 : 0 })),
    shares: acts(/^(\d+) light 15 (\d+)$/gm).map(({ ms, value }) => ({ ms, value: Number(value) / 1000 })),
    pitches: acts(/^(\d+) pitch 16 (\d+)$/gm).map(({ ms, value }) => ({ ms, value: Number(value) })),
    words: [...seen.matchAll(/^> (.*)$/gm)].map(([, words]) => words),
  };
}

// The site's board.js with some places of it changed, each a pair of what stands there and
// what comes instead: a fault that a test must see.
async function seededBoard(name, ...changes) {
  let code = readFileSync(join(SITE, "board.js"), "utf8");
  for (const [right, wrong] of typeof changes[0] === "string" ? [changes] : changes) {
    assert.ok(code.includes(right), `the seed ${name} has no place for ${wrong}`);
    code = code.replace(right, wrong);
  }
  const imports = code.replaceAll('from "./', `from "${pathToFileURL(SITE)}/`);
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
  const readings = [];
  const lines = [];
  const words = [];
  let bench = [];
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
};
const MS = { blink: 1100, switch: 1200, dimmer: 1200, melody: 4500, restart: 4500 };

// The example with those hands: everything that was said and seen of it.
async function shownOf(name, made) {
  const it = await meeting(made);
  it.player.run(example(name), 1);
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

function assertAsNative(name, it) {
  const native = natively(name, example(name), MS[name], HANDS[name]);
  const of = (part) => it.readings.filter((each) => each.part === part).map(({ ms, reading }) => ({ ms, value: reading }));
  assertOrderly(it.said);
  if (name === "dimmer") assertSameShares(of("light"), native.shares);
  else assertSameActs([{ ms: 0, value: 0 }, ...of("light")], [{ ms: 0, value: 0 }, ...native.levels], MS[name], 0);
  if (name === "melody") assertSameActs(of("buzzer"), native.pitches, MS[name], 1);
  const words = it.lines.filter(({ by }) => by === "board").map(({ text }) => Buffer.from(text).toString());
  // The page asks once for a frame, and by then the process may have started again.
  const uncounted = (all) => all.map((line) => line.replace(/\d+ so far/, "N so far"));
  assert.deepEqual(uncounted(words), uncounted(native.words.slice(0, words.length)));
  assert.equal(words.length > 0, name === "restart");
  // The line that the words name is told as a number too.
  for (const { text, marks } of it.lines.filter(({ by }) => by === "board")) {
    const [, file, line] = /^(\w+\.sml):(\d+): /.exec(Buffer.from(text).toString());
    assert.deepEqual([file, marks], ["restart.sml", [{ source: "program", line: Number(line), from: 0, to: 0 }]]);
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
    ["melody", "a buzzer read as a light", "buzzer: module.pitch", "buzzer: module.brightness"],
    ["dimmer", "no share", "light: module.brightness", "light: () => 1"],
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

// What stands for an element of the page, 100 wide and high.
class Stand extends EventTarget {
  hidden = false;
  max = "255";
  valueAsNumber = 0;
  setPointerCapture() {}
  getBoundingClientRect() { return { left: 0, top: 0, width: 100, height: 100 }; }
  tell(type, pointerId, clientX = 0, clientY = 0) {
    this.dispatchEvent(Object.assign(new Event(type), { pointerId, clientX, clientY, button: 0 }));
  }
}

function handsOn(...parts) {
  const [key, knob, slider, label] = [new Stand(), new Stand(), new Stand(), new Stand()];
  const done = [];
  const picture = { press() {}, turn() {} };
  const hands = madeHands({ key, knob, slider, label, picture, does: (...what) => done.push(what) });
  hands.place(parts.map((part) => ({ part })), parts.map(() => true));
  return { key, knob, slider, label, done };
}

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
