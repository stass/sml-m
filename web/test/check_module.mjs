// SPDX-License-Identifier: BSD-2-Clause
//
// What the page relies on of the board's WebAssembly module itself, whatever program it
// has: what it offers and takes, and that its memory is all there and never grows.
// Prints a line for each failure.
//
//	node check_module.mjs MODULE KIB
//
// KIB is the size of the memory in units of 1024 bytes.

import { readFileSync } from "node:fs";

const OFFERS = [
  "brightness", "device_colors", "device_contact", "device_dots", "device_field", "device_field_bytes",
  "device_leds", "device_levels", "device_part", "device_pin", "device_state",
  "devices", "level", "levels_address", "line_address", "line_cut", "lines_lost", "memory", "next_line", "pitch",
  "project_room_for", "room_for", "run", "set", "start", "stop", "wake_time", "words", "words_about", "words_address",
];
const TAKES = ["page.clock"];
// The stack, the constants and the board, in bytes.
const MEMORY_BYTES = Number(process.argv[3]) * 1024;

function same(what, got, wanted) {
  if (JSON.stringify(got) !== JSON.stringify(wanted)) {
    console.log(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(wanted)}`);
  }
}

const module = new WebAssembly.Module(readFileSync(process.argv[2]));
same("it offers", WebAssembly.Module.exports(module).map(({ name }) => name).sort(), OFFERS);
same("it takes", WebAssembly.Module.imports(module).map((one) => `${one.module}.${one.name}`), TAKES);

const { exports: board } = new WebAssembly.Instance(module, { page: { clock: () => 0 } });
same("its memory", board.memory.buffer.byteLength, MEMORY_BYTES);
try {
  board.memory.grow(1);
  console.log("its memory grew");
} catch (error) {
  if (!(error instanceof RangeError)) throw error;
}
