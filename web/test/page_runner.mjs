// SPDX-License-Identifier: BSD-2-Clause
//
// What page_runner.c does and prints, of the board's WebAssembly module:
//
//	node page_runner.mjs MODULE IMAGE FUEL RUNS [PROJECT [LIBRARIES [T:DEVICE:WHAT:VALUE]...]]

import { readFileSync } from "node:fs";

// More pins than a drawn board has.
const PINS = 64;
const A_RUN_US = 1000;
const LEVELS = ["released", "low", "high", "wave"];
const NO_LINE = -1;
// The names of what has colors, by its part.
const COLORED = { 4: "strip", 5: "panel", 11: "matrix" };
const BUZZER = 10;

let clock = 0;
const lines = [];
const print = (line) => lines.push(line);

const [modulePath, imagePath, fuel, runs, projectPath = "-", libraries = "0", ...hands] = process.argv.slice(2);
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

const pitches = new Array(PINS).fill(0);
function printPitches() {
  for (let device = 0; device < board.devices(); device++) {
    const pin = board.device_pin(device);
    const hertz = Math.floor(board.pitch(pin));
    if (board.device_part(device) !== BUZZER || hertz === pitches[pin]) continue;
    print(`${clock} pitch ${pin} ${hertz}`);
    pitches[pin] = hertz;
  }
}

const hex = (address, count) => Buffer.from(bytesAt(address, count)).toString("hex");
// The colors of each strip and panel as they were told last, dark at first.
const colorsOf = new Map();
function printStrips() {
  for (let device = 0; device < board.devices(); device++) {
    const leds = board.device_leds(device);
    if (leds === 0) continue;
    const colors = hex(board.device_colors(device), 3 * leds);
    if (colors !== (colorsOf.get(device) ?? "0".repeat(colors.length))) {
      print(`${clock} ${COLORED[board.device_part(device)]} ${device} ${colors}`);
    }
    colorsOf.set(device, colors);
  }
}

// The glass of each screen as it was told last, dark at first.
const screens = new Map();
function printScreens() {
  for (let device = 0; device < board.devices(); device++) {
    const address = board.device_dots(device);
    if (address === 0) continue;
    const dots = bytesAt(address, 128 * 64);
    const seen = Buffer.alloc(dots.length / 8);
    dots.forEach((dot, i) => { seen[i >> 3] |= dot << (7 - i % 8); });
    if (!seen.equals(screens.get(device) ?? Buffer.alloc(seen.length)))
      print(`${clock} screen ${device} ${seen.toString("hex")}`);
    screens.set(device, seen);
  }
}

const states = new Map();
function printStates() {
  for (let device = 0; device < board.devices(); device++) {
    const state = board.device_state(device);
    if (state !== (states.get(device) ?? 0)) print(`${clock} state ${device} ${state}`);
    states.set(device, state);
  }
}

function printSounds() {
  for (let device = 0; device < board.devices(); device++) {
    const count = board.device_levels(device);
    if (count === 0) continue;
    const levels = new Int16Array(board.memory.buffer, board.levels_address() >>> 0, count);
    const squares = levels.reduce((sum, level) => sum + level * level, 0);
    const sum = levels.reduce((sum, level) => (Math.imul(sum, 31) + (level & 0xffff)) >>> 0, 0);
    print(`${clock} sound ${device} ${count} ${Math.floor(Math.sqrt(squares / count))} ${sum.toString(16).padStart(8, "0")}`);
  }
}

function printBench() {
  for (let device = 0; device < board.devices(); device++) {
    const contact = Buffer.from(board.memory.buffer, board.device_contact(device));
    const name = contact.subarray(0, contact.indexOf(0)).toString("latin1");
    const field = hex(board.device_field(device), board.device_field_bytes(device));
    print(`device ${device} ${board.device_part(device)} ${board.device_pin(device) >>> 0} ${name} ${field}`);
  }
}

// The hands whose time has come; the time of the next, or infinity.
const script = hands.map((hand) => hand.split(":").map(Number));
function moveHands() {
  while (script.length > 0) {
    const [at, device, what, value] = script[0];
    if (at > clock) return at;
    print(`${clock} hand ${device} ${what} ${value}${board.set(device, what, value) ? "" : " refused"}`);
    script.shift();
  }
  return Infinity;
}

function printLines() {
  for (;;) {
    const count = board.next_line();
    if (board.lines_lost() !== 0) print(`${clock} lost ${board.lines_lost() >>> 0}`);
    if (count === NO_LINE) return;
    print(`${clock} said ${hex(board.line_address(), count) || "-"}${board.line_cut() ? " cut" : ""}`);
  }
}

function printWords() {
  const count = board.words();
  const words = Buffer.from(bytesAt(board.words_address(), count)).toString("utf8");
  for (const line of words.split("\n").slice(0, -1)) print(`> ${line}`);
}

function run() {
  let wake = 0;
  let next = 0;
  for (let i = 0; i < Number(runs) && Math.min(wake, next) !== Infinity; i++) {
    next = moveHands();
    board.run(Number(fuel));
    printLevels();
    printPitches();
    printStrips();
    printScreens();
    printStates();
    printSounds();
    printLines();
    printWords();
    wake = board.wake_time();
    if (wake === 0) clock += A_RUN_US;
    else if (Math.min(wake, next) !== Infinity) clock = Math.max(clock, Math.min(wake, next));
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
  if (projectPath !== "-" && !handOver(projectPath, board.project_room_for)) {
    print("no room for the project");
  }
  const answer = board.start(1, Number(libraries));
  print(`start ${answer}`);
  printWords();
  if (answer === 0) {
    printBench();
    run();
  }
}
process.stdout.write(lines.map((line) => `${line}\n`).join(""));
