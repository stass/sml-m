// SPDX-License-Identifier: BSD-2-Clause
//
// What a drawn board's loudspeaker plays, through an audio device of the test's own:
//
//	node --test sound.mjs
//
// SITE is the site's directory and WORK a directory of this test's own, in the
// environment.

import assert from "node:assert/strict";
import { mkdirSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { pathToFileURL } from "node:url";
import { seeded } from "./seeded.mjs";

const { SITE, WORK } = process.env;
const theSound = await import(pathToFileURL(join(SITE, "sound.js")));
mkdirSync(WORK, { recursive: true });

const A_SECOND = 16_000;

// The browser's audio as far as the page uses it: what was started, when, and how loud.
function audioOf() {
  const made = [];
  globalThis.AudioContext = class {
    constructor({ sampleRate }) {
      Object.assign(this, { sampleRate, currentTime: 0, state: "suspended", started: [] });
      made.push(this);
    }
    resume() { this.state = "running"; }
    close() { this.state = "closed"; }
    createBuffer(channels, length) {
      const buffer = { length, levels: undefined, copyToChannel(levels) { buffer.levels = levels; } };
      return buffer;
    }
  };
  globalThis.GainNode = class { connect() {} };
  globalThis.AudioBufferSourceNode = class {
    constructor(audio, { buffer }) { Object.assign(this, { audio, buffer }); }
    connect() {}
    start(at) { this.audio.started.push({ at, levels: this.buffer.levels }); }
  };
  return made;
}

const RUN = new Uint8Array(new Int16Array(A_SECOND / 50).fill(16384).buffer);
const told = [];

function soundOf({ madeSound } = theSound) {
  const made = audioOf();
  told.length = 0;
  return { sound: madeSound((plays) => told.push(plays)), made };
}

test("nothing is heard before a press of Run, which alone asks for the computer's sound", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { sound, made } = soundOf();
  sound.play(RUN);
  assert.deepEqual([made.length, told], [0, [true]]);
  sound.open();
  sound.play(RUN);
  assert.deepEqual([made.length, made[0].sampleRate, made[0].started.length], [1, A_SECOND, 1]);
  assert.ok(made[0].started[0].levels.every((level) => level === 0.5));
});

// Each run begins where the one before it ends, however late it came.
function assertNoGap({ sound, made }) {
  sound.open();
  const [audio] = made;
  for (const now of [0, 0.03, 0.03, 0.05, 0.085]) {
    audio.currentTime = now;
    sound.play(RUN);
  }
  audio.started.forEach(({ at }, i) => assert.ok(Math.abs(at - audio.started[0].at - i / 50) < 1e-9, `run ${i} at ${at}`));
  // After a silence the next one is not in the past.
  audio.currentTime = 3;
  sound.play(RUN);
  assert.ok(audio.started.at(-1).at > 3);
}

test("the runs of a sound are played with no gap", async (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  assertNoGap(soundOf());
  const wrong = await seeded("sound.js", "sound_with_gaps", "if (next < audio.currentTime)", "if (true)");
  assert.throws(() => assertNoGap(soundOf(wrong)), /run 1 at/);
});

test("who sees the board is told once that it plays, and once that it is silent", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { sound } = soundOf();
  sound.open();
  for (let i = 0; i < 20; i++) {
    sound.play(RUN);
    t.mock.timers.tick(20);
  }
  assert.deepEqual(told, [true]);
  t.mock.timers.tick(1000);
  assert.deepEqual(told, [true, false]);
});

test("the end of the program is the end of its sound, and the next one has a new one", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { sound, made } = soundOf();
  sound.open();
  sound.play(RUN);
  sound.close();
  assert.deepEqual([made[0].state, told], ["closed", [true, false]]);
  sound.open();
  assert.deepEqual(made.map(({ state }) => state), ["closed", "running"]);
});

test("a browser without sound runs the program all the same", (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const { sound } = soundOf();
  globalThis.AudioContext = undefined;
  sound.open();
  sound.play(RUN);
  assert.deepEqual(told, [true]);
  sound.close();
});
