// SPDX-License-Identifier: BSD-2-Clause
//
// The page's side and the worker's of a run, as the site has them, with the module of a board
// between them, on a clock of the test's own:
//
//	const { runs, pass, readings, bench } = await meeting();
//
// SITE is the site's directory, in the environment.

import { readFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const { SITE } = process.env;
export const FRAME_US = 16_667;
// What a turn of either side takes.
const A_TURN_US = 1000;
const SECOND_US = 1_000_000;

const { madeRuns } = await import(pathToFileURL(join(SITE, "runs.js")));
const { madeBoard } = await import(pathToFileURL(join(SITE, "board.js")));
export const modules = Object.fromEntries(["pico", "interstate75w", "microbit"].map((name) => [name, readFileSync(join(SITE, `${name}.wasm`))]));

// A page and its board's worker, whose messages take no time, and everything that they
// say to one another with its time.
export async function meeting(made = madeBoard, name = "pico") {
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
      at(now, () => runs.take(own));
    },
  });
  const runs = madeRuns({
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
        readings.push({ ms: (now - began) / 1000, device, part, contact: contacts[0], reading });
        if (part === "light") light.push({ time: now - began, reading });
      }
      lines.push(...more);
    },
  });

  return {
    runs, said, light, readings, lines, words,
    bench: () => bench,
    // The turns that the board's loop took, and those that it still waits for.
    turns: () => turns,
    turnsDue: () => turnsDue,
    hide(nowHidden) {
      hidden = nowHidden;
      runs.hide(hidden);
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
