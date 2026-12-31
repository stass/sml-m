// SPDX-License-Identifier: BSD-2-Clause
//
// What a visitor's browser has to load, compressed as a host of static files does it.

import { globSync, readFileSync, statSync } from "node:fs";
import { join } from "node:path";
import { gzipSync } from "node:zlib";
import { examples } from "../build/examples.ts";

const FIRST_SCREEN_BYTES = 300_000;
const SITE_BYTES = 1_000_000;

const [first] = examples;
// What the page asks for only once its first example runs, or when a visitor asks.
const COMPILER = /^(?:compil|page_compiler)/;
const isAsked = (name) => /\.(?:img|places)$/.test(name) ? name.startsWith(`${first.name}.`) : !/\.txt$/.test(name);

const filesOf = (site) => globSync("**", { cwd: site }).filter((name) => statSync(join(site, name)).isFile()).sort();
export const firstScreen = (site) => filesOf(site).filter((name) => isAsked(name) && !COMPILER.test(name));

// What of the site is over its budget, each part in a sentence.  Others are files that
// stand for those of the site.
export function overBudget(site, others = {}) {
  const compressed = (names) =>
    names.map((name) => gzipSync(others[name] ?? readFileSync(join(site, name))).length).reduce((sum, bytes) => sum + bytes, 0);
  const parts = [["the first screen", firstScreen(site), FIRST_SCREEN_BYTES], ["the site", filesOf(site), SITE_BYTES]];
  return parts.map(([what, names, most]) => [what, compressed(names), most])
    .filter(([, bytes, most]) => bytes > most)
    .map(([what, bytes, most]) => `${what} takes ${bytes} bytes by gzip, and may take ${most}`);
}
