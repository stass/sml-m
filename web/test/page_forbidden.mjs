// SPDX-License-Identifier: BSD-2-Clause
//
// Whether the board's WebAssembly module refuses every forbidden sample that
// page_forbidden.c wrote to DIRECTORY.  MODULE is the page's own, which judges for an app:
// it refuses each, and says of one for an app the rule that the sample breaks, and where.
// TEST_ROLE judges in the role of the tests, and says so of each sample that is written for
// that.  Prints a line for each that is not so, and then how many samples there were.
//
//	node page_forbidden.mjs DIRECTORY MODULE TEST_ROLE

import { readFileSync } from "node:fs";
import { join } from "node:path";

const REFUSED = 2;

const [directory, ...modules] = process.argv.slice(2);
const [app, test] = modules.map((path) => {
  const module = new WebAssembly.Module(readFileSync(path));
  return new WebAssembly.Instance(module, { page: { clock: () => 0 } }).exports;
});

const bytesAt = (board, address, count) => new Uint8Array(board.memory.buffer, address >>> 0, count);

function refused(name, board, image, wanted) {
  bytesAt(board, board.room_for(image.length), image.length).set(image);
  const answer = board.start(1, 0);
  const count = board.words();
  const words = Buffer.from(bytesAt(board, board.words_address(), count)).toString("utf8").trimEnd();
  if (answer !== REFUSED || (wanted !== null && words !== wanted)) {
    console.log(`${name}: start ${answer} "${words}", not start ${REFUSED} "${wanted ?? "refused: ..."}"`);
  }
}

const samples = readFileSync(join(directory, "list"), "utf8").split("\n").filter(Boolean);
for (const sample of samples) {
  const [number, role, name, wanted] = sample.split("\t");
  const image = readFileSync(join(directory, `${number}.img`));
  refused(name, app, image, role === "app" ? wanted : null);
  if (role === "test") refused(`${name} in its role`, test, image, wanted);
}
console.log(`${samples.length} samples`);
