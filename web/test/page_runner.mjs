// SPDX-License-Identifier: BSD-2-Clause
//
// What page_runner.c does and prints, of the board's WebAssembly module:
//
//	node page_runner.mjs MODULE IMAGE FUEL RUNS [PROJECT]

import { readFileSync } from "node:fs";

// More pins than a drawn board has.
const PINS = 64;
const A_RUN_US = 1000;
const LEVELS = ["released", "low", "high"];
const NO_LINE = -1;

let clock = 0;
const lines = [];
const print = (line) => lines.push(line);

const [modulePath, imagePath, fuel, runs, projectPath] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(readFileSync(modulePath), {
  page: { clock: () => clock },
});
const board = instance.exports;
const bytesAt = (address, count) => new Uint8Array(board.memory.buffer, address >>> 0, count);

const levels = new Array(PINS).fill(0);
function printLevels() {
  for (let pin = 0; pin < PINS; pin++) {
    const level = board.level(pin);
    if (level !== levels[pin]) print(`${clock} pin ${pin} ${LEVELS[level]}`);
    levels[pin] = level;
  }
}

const lights = new Array(PINS).fill(0);
function printLights() {
  for (let pin = 0; pin < PINS; pin++) {
    const share = Math.floor(board.brightness(pin) * 1000);
    if (share !== lights[pin]) print(`${clock} light ${pin} ${share}`);
    lights[pin] = share;
  }
}

function printLines() {
  for (;;) {
    const count = board.next_line();
    if (board.lines_lost() !== 0) print(`${clock} lost ${board.lines_lost() >>> 0}`);
    if (count === NO_LINE) return;
    const hex = Buffer.from(bytesAt(board.line_address(), count)).toString("hex");
    print(`${clock} said ${hex || "-"}${board.line_cut() ? " cut" : ""}`);
  }
}

function printWords() {
  const count = board.words();
  const words = Buffer.from(bytesAt(board.words_address(), count)).toString("utf8");
  for (const line of words.split("\n").slice(0, -1)) print(`> ${line}`);
}

function run() {
  let wake = 0;
  for (let i = 0; i < Number(runs) && wake !== Infinity; i++) {
    board.run(Number(fuel));
    printLevels();
    printLines();
    printWords();
    wake = board.wake_time();
    if (wake === 0) clock += A_RUN_US;
    else if (wake !== Infinity && wake > clock) clock = wake;
    printLights();
  }
  print(`${clock} ${wake === 0 ? "runs" : wake === Infinity ? "quiet" : "waits"}`);
  board.stop();
  print(`${clock} stopped`);
  printLevels();
  clock += A_RUN_US;
  printLights();
}

// Puts the file into the room that roomFor gives; false for none.
function handOver(path, roomFor) {
  const bytes = readFileSync(path);
  const room = roomFor(bytes.length);
  if (room !== 0) bytesAt(room, bytes.length).set(bytes);
  return room !== 0;
}

if (!handOver(imagePath, board.room_for)) {
  print("too_large");
} else {
  if (projectPath && !handOver(projectPath, board.project_room_for)) {
    print("no room for the project");
  }
  const answer = board.start(1);
  print(`start ${answer}`);
  printWords();
  if (answer === 0) run();
}
process.stdout.write(lines.map((line) => `${line}\n`).join(""));
