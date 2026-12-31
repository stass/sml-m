// SPDX-License-Identifier: BSD-2-Clause
//
// A module of the site with a fault put in it, that a test must see.

import assert from "node:assert/strict";
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const { SITE, WORK } = process.env;

// The site's file with some places of it changed, each a pair of what stands there and
// what comes instead.
export async function seeded(file, name, ...changes) {
  let code = readFileSync(join(SITE, file), "utf8");
  for (const [right, wrong] of typeof changes[0] === "string" ? [changes] : changes) {
    assert.ok(code.includes(right), `the seed ${name} has no place for ${wrong}`);
    code = code.replace(right, wrong);
  }
  const imports = code.replaceAll('from "./', `from "${pathToFileURL(SITE)}/`);
  const path = join(WORK, `${name}.mjs`);
  writeFileSync(path, imports);
  return import(pathToFileURL(path));
}
