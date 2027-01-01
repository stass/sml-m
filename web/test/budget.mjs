// SPDX-License-Identifier: BSD-2-Clause
//
// What a visitor's browser has to load, compressed as a host of static files does it.

import { globSync, readFileSync, statSync } from "node:fs";
import { join } from "node:path";
import { gzipSync } from "node:zlib";
import { boards } from "../build/boards.ts";
import { examples } from "../build/examples.ts";
import { pages } from "../build/guide.ts";

const FIRST_SCREEN_BYTES = 300_000;
const FIRST_BOARD_BYTES = 1_000_000;
const OTHER_BOARD_BYTES = 110_000;
const GUIDE_PAGE_BYTES = 100_000;

const [first] = examples;
// What the page asks for only once its first example runs, or when a visitor asks.
const COMPILER = /^(?:compil|page_compiler)/;
const isAsked = (name) => /\.(?:img|places)$/.test(name) ? name.startsWith(`${first.name}.`) : !/\.txt$/.test(name);

const allOf = (site) => globSync("**", { cwd: site }).filter((name) => statSync(join(site, name)).isFile()).sort();
// A page of the guide is a visit of its own, and the landing page asks for nothing of it, nor
// of the steps of a tutorial.
const isGuides = (name) => /\/index\.html$|\/\d+\/[\w-]+\.(?:img|places)$|^(?:guide\.css|tutorial\.js|pictures\/.*|sitemap\.xml|CNAME)$/.test(name);
const filesOf = (site) => allOf(site).filter((name) => !isGuides(name));

// What a page of the guide asks for: itself, its styles with their letters, its pictures.
function filesOfPage(site, page) {
  const pictures = [...readFileSync(join(site, page), "utf8").matchAll(/<img src="(?:\.\.\/)*([^"]*)"/g)].map(([, name]) => name);
  return [page, "page.css", "guide.css", "mark.svg", ...allOf(site).filter((name) => name.endsWith(".woff2")), ...new Set(pictures)];
}

// What is asked for once a program for the board is chosen, and not before: its module and
// what the compiler made of its examples.
export const BOARDS = boards.map(({ name }) => name);
export function filesOfBoard(site, board) {
  const names = [board, ...examples.filter((example) => example.board === board).map(({ name }) => name)];
  return filesOf(site).filter((file) => names.some((name) => [`${name}.wasm`, `${name}.img`, `${name}.places`].includes(file)));
}
// What a tutorial asks for beside what every page does, until a text is changed: its board
// with the player, and its first step.  The code counts whole, though a little of it is the
// landing page's.
function filesOfFirstStep(site, page, { board }) {
  const code = filesOf(site).filter((name) => name.endsWith(".js") && !COMPILER.test(name));
  return [...code, "tutorial.js", "board.css", `${board}.wasm`, ...allOf(site).filter((name) => name.startsWith(page.replace("index.html", "1/")))];
}
const tutorialAt = (page) => pages.find(({ at, board }) => board !== undefined && page === `${at}index.html`);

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
    ...allOf(site).filter((name) => name.endsWith("/index.html")).flatMap((name) => {
      const tutorial = tutorialAt(name);
      const read = [name, filesOfPage(site, name), GUIDE_PAGE_BYTES];
      return tutorial === undefined ? [read] : [read, [`${name} with its board`, [...filesOfPage(site, name), ...filesOfFirstStep(site, name, tutorial)], FIRST_SCREEN_BYTES]];
    }),
  ].map(([what, names, most]) => ({ what, bytes: compressed(names), most }));
}

export const overBudget = (site, faults) => weighed(site, faults).filter(({ bytes, most }) => bytes > most)
  .map(({ what, bytes, most }) => `${what} takes ${bytes} bytes by gzip, and may take ${most}`);
