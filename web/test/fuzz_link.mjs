// SPDX-License-Identifier: BSD-2-Clause
//
// Fuzzes the reader of a link with links changed at random, by letters and beneath them:
//
//	LINK=link.ts node fuzz_link.mjs SECONDS DIR [SEED]
//
// LINK is the module, as it is in web/ or on the site, with page_tables beside it.  Each input that breaks a promise of
// the reader is kept in DIR.  The seed is random when it is absent, and is said.

import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { mkdirSync, writeFileSync } from "node:fs";
import { extname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { deflateRawSync, inflateRawSync } from "node:zlib";

// A generator of numbers from 0 to below n (mulberry32).
export function madeRandom(seed) {
  let state = seed >>> 0;
  return (n) => {
    state = state + 0x6d2b79f5 >>> 0;
    let t = Math.imul(state ^ state >>> 15, state | 1);
    t ^= t + Math.imul(t ^ t >>> 7, t | 61);
    return ((t ^ t >>> 14) >>> 0) % n;
  };
}

const encoded = (bytes) => Buffer.from(bytes).toString("base64url");
export const plain = (project, program) => `tp.${encoded(project)}.${encoded(program)}`;
export const deflated = (project, program) => `dp.${encoded(deflateRawSync(project))}.${encoded(deflateRawSync(program))}`;

const TEXTS = [
  ["", ""], ['[devices]\nled = "GP15"\n', "fun main {led : Pin.output} = Pin.set (led, true)\n"],
  ["\ufeff\u202e\u{1f600}\0", "<script>\r\n".repeat(200)], ["a".repeat(8192), "b".repeat(65_536)], ["a".repeat(8193), "\u00e9".repeat(40_000)],
];
const SEEDS = [...TEXTS.flatMap((texts) => [plain(...texts), deflated(...texts)]), "", "begin", "."];
const LETTERS = [..."AZaz09-_.=+/%#tdpi", "\0", "\u00e9", "\ud800"];

// A place in the text near its beginning as often as anywhere.
function changedText(text, random, letters) {
  const at = random(random(2) === 0 ? Math.min(text.length, 40) + 1 : text.length + 1);
  const length = random(random(4) === 0 ? 2000 : 4);
  switch (random(4)) {
    case 0: return text.slice(0, at);
    case 1: return text.slice(0, at) + text.slice(at + length);
    case 2: return text.slice(0, at) + text.slice(at, at + length) + text.slice(at);
    default: return text.slice(0, at) + letters[random(letters.length)] + text.slice(at + random(2));
  }
}

// The bytes of a piece changed, and the piece written of them again.
function changedBytes(link, random) {
  const pieces = link.split(".");
  const at = random(pieces.length);
  const bytes = Buffer.from(pieces[at], "base64url").toString("latin1");
  const other = Array.from({ length: 8 }, () => String.fromCharCode(random(256)));
  pieces[at] = encoded(Buffer.from(changedText(bytes, random, other), "latin1"));
  return pieces.join(".");
}

export function changed(random) {
  let link = SEEDS[random(SEEDS.length)];
  for (let n = random(4); n >= 0; n--) link = random(2) === 0 ? changedText(link, random, LETTERS) : changedBytes(link, random);
  return link;
}

// Fails unless the reading of the fragment keeps the reader's promises: it is one that the
// tables know, or two texts within their bounds that are, byte for byte, what the link
// holds, and that a link of the page's own brings back.
export async function check({ read, written }, { board, constants, refusal }, fragment) {
  const reading = await read(fragment);
  if (typeof reading === "string") {
    assert.ok(reading === "no_program" || Object.hasOwn(refusal, reading), reading);
    assert.equal(reading === "no_program", !fragment.includes("."));
    return reading;
  }
  const [marker, ...pieces] = fragment.split(".");
  assert.ok(fragment.length <= constants.linkChars);
  assert.equal(marker.slice(1), board[reading.board].marker);
  const bytes = pieces.map((piece) => Buffer.from(piece, "base64url"));
  assert.deepEqual(bytes.map(encoded), pieces);
  const held = marker.startsWith("d") ? bytes.map((each) => inflateRawSync(each)) : bytes;
  assert.equal(held.length, 2);
  assert.ok(held[0].length <= constants.projectBytes && held[1].length <= constants.programBytes);
  assert.deepEqual([reading.project, reading.program].map((text) => Buffer.from(text)), held);
  assert.deepEqual(await read(await written(reading)), reading);
  return "two_texts";
}

async function campaign(link, seconds, directory, seed) {
  const code = pathToFileURL(resolve(link));
  const [reader, tables] = [await import(code), await import(new URL(`page_tables${extname(link)}`, code))];
  const random = madeRandom(seed);
  const until = performance.now() + 1000 * seconds;
  let runs = 0;
  let found = 0;
  for (; performance.now() < until; runs++) {
    const fragment = changed(random);
    try {
      await check(reader, tables, fragment);
    } catch (error) {
      found++;
      mkdirSync(directory, { recursive: true });
      const file = join(directory, createHash("sha256").update(fragment).digest("hex").slice(0, 16));
      writeFileSync(file, JSON.stringify(fragment));
      console.error(`fuzz_link: ${error.message}; kept as ${file}`);
    }
  }
  console.log(`fuzz_link: seed ${seed}, ${runs} inputs, ${found} findings`);
  return found === 0 ? 0 : 1;
}

if (process.argv[1] !== undefined && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [seconds, directory, seed] = process.argv.slice(2);
  if (directory === undefined || process.env.LINK === undefined) throw new Error("usage: LINK=link.ts node fuzz_link.mjs SECONDS DIR [SEED]");
  process.exitCode = await campaign(process.env.LINK, Number(seconds), directory, seed === undefined || seed === "" ? Math.floor(Math.random() * 2 ** 32) : Number(seed));
}
