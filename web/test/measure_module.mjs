// SPDX-License-Identifier: BSD-2-Clause
//
// The size of the board's WebAssembly module, as it is and compressed as a site sends
// it, and how long a page waits for a program: the module compiled and made, and then
// the image judged, loaded and started.  The times are the median, and the least and
// the most, of processes that each do it once, as a page does.
//
//	node measure_module.mjs MODULE IMAGE

import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { constants, brotliCompressSync, gzipSync } from "node:zlib";
import { fileURLToPath } from "node:url";

const TIMES = 21;

const [modulePath, imagePath, once] = process.argv.slice(2);
const bytes = readFileSync(modulePath);
const image = readFileSync(imagePath);

if (once) {
  const began = performance.now();
  const { instance } = await WebAssembly.instantiate(bytes, { page: { clock: () => 0 } });
  const made = performance.now();
  const board = instance.exports;
  const room = board.room_for(image.length);
  new Uint8Array(board.memory.buffer, room, image.length).set(image);
  if (board.start(1, 0) !== 0) throw new Error("the program does not start");
  console.log(JSON.stringify([made - began, performance.now() - made]));
} else {
  const best = { params: { [constants.BROTLI_PARAM_QUALITY]: 11 } };
  console.log(`node ${process.versions.node}, V8 ${process.versions.v8}`);
  console.log(`bytes ${bytes.length}, gzip ${gzipSync(bytes, { level: 9 }).length}, ` +
    `Brotli ${brotliCompressSync(bytes, best).length}`);
  const self = fileURLToPath(import.meta.url);
  const runs = Array.from({ length: TIMES }, () =>
    JSON.parse(execFileSync(process.execPath, [self, modulePath, imagePath, "once"])));
  ["module", "start"].forEach((what, i) => {
    const sorted = runs.map((run) => run[i]).sort((a, b) => a - b);
    const [least, median, most] = [0, TIMES >> 1, TIMES - 1].map((at) => sorted[at].toFixed(2));
    console.log(`${what} ${median} ms (${least} to ${most})`);
  });
}
