// SPDX-License-Identifier: BSD-2-Clause
//
// What a visitor's browser has to load, compressed as a host of static files does it.

import { globSync, readFileSync, statSync } from "node:fs";
import { join } from "node:path";
import { gzipSync } from "node:zlib";
import { boards } from "../build/boards.ts";
import { examples } from "../build/examples.ts";

const FIRST_SCREEN_BYTES = 300_000;
const FIRST_BOARD_BYTES = 1_000_000;
const OTHER_BOARD_BYTES = 110_000;

const [first] = examples;
// What the page asks for only once its first example runs, or when a visitor asks.
const COMPILER = /^(?:compil|page_compiler)/;
const isAsked = (name) => /\.(?:img|places)$/.test(name) ? name.startsWith(`${first.name}.`) : !/\.txt$/.test(name);

const filesOf = (site) => globSync("**", { cwd: site }).filter((name) => statSync(join(site, name)).isFile()).sort();

// What is asked for once a program for the board is chosen, and not before: its module and
// what the compiler made of its examples.
export const BOARDS = boards.map(({ name }) => name);
export function filesOfBoard(site, board) {
  const names = [board, ...examples.filter((example) => example.board === board).map(({ name }) => name)];
  return filesOf(site).filter((file) => names.some((name) => [`${name}.wasm`, `${name}.img`, `${name}.places`].includes(file)));
}
const OTHERS = BOARDS.filter((name) => name !== first.board);

function firstBoards(site) {
  const others = OTHERS.flatMap((name) => filesOfBoard(site, name));
  return filesOf(site).filter((name) => !others.includes(name));
}
export const firstScreen = (site) => firstBoards(site).filter((name) => isAsked(name) && !COMPILER.test(name));

// The parts of the site that a visitor loads or not, each with its bytes by gzip and the
// most that it may take.  Faults are files that stand for those of the site.
export function weighed(site, faults = {}) {
  const compressed = (names) =>
    names.map((name) => gzipSync(faults[name] ?? readFileSync(join(site, name))).length).reduce((sum, bytes) => sum + bytes, 0);
  return [
    ["the first screen", firstScreen(site), FIRST_SCREEN_BYTES],
    ["all for the first board", firstBoards(site), FIRST_BOARD_BYTES],
    ...OTHERS.map((name) => [`what ${name} adds`, filesOfBoard(site, name), OTHER_BOARD_BYTES]),
  ].map(([what, names, most]) => ({ what, bytes: compressed(names), most }));
}

export const overBudget = (site, faults) => weighed(site, faults).filter(({ bytes, most }) => bytes > most)
  .map(({ what, bytes, most }) => `${what} takes ${bytes} bytes by gzip, and may take ${most}`);
