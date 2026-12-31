// site: writes the page as one directory of static files, which any host that serves a
// directory unchanged can publish.  Run where the repository begins:
//
//   node web/build/site.ts TABLES TYPESCRIPT MODULE IMAGES WORK SITE
//
// TABLES is the directory of page_tables.ts, TYPESCRIPT that of the compiler of
// TypeScript, MODULE the board's module, and IMAGES the directory with NAME.img for
// each example.  WORK is this command's own, and SITE is written new.  It uses no
// network.  What it refuses it says in one line, and then there is no SITE.

import { spawnSync } from "node:child_process";
import { copyFileSync, existsSync, globSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { basename, extname, join, resolve, sep } from "node:path";
import { drawing, pictured } from "./drawing.ts";
import { foreignIn } from "./origins.ts";
import { painted, paintedProject } from "./paint.ts";
import { tuneFigure } from "./tune.ts";

const WEB = join(import.meta.dirname, "..");
const CONTACTS = "runtime/ports/rp2/pico_contacts.h";
const FIRST = "blink";

// The kinds of file on the site: those that a browser reads for more to ask for, which
// are looked through, and those that it does not.
const READ = [".css", ".html", ".js", ".svg"];
const NOT_READ = [".img", ".txt", ".wasm", ".woff2"];

// The ways by which a text becomes markup, of which the page's code uses none.
const MARKUP = /\b(?:innerHTML|outerHTML|insertAdjacentHTML|setHTML\w*|srcdoc|DOMParser|createContextualFragment|document\.write\w*)\b/;

class Refusal extends Error {}
const refuse = (why: string): never => { throw new Refusal(why); };

const places = process.argv.slice(2);
if (places.length !== 6) throw new Error("usage: site.ts TABLES TYPESCRIPT MODULE IMAGES WORK SITE");
const [tables, typescript, module, images, work, site] = places as [string, string, string, string, string, string];

const read = (path: string): string => readFileSync(path, "utf8");
const program = (name: string): string => read(join("examples", name, `${name}.sml`));

// The contacts of the board's table and of its LED, each with the number of its GPIO.
function boardsContacts(): Map<string, number> {
  const header = read(CONTACTS);
  const list = (name: string): string =>
    new RegExp(`#define\\s+${name}\\(ROW\\)((?:.*\\\\\\n)*.*)`).exec(header)?.[1] ?? refuse(`${CONTACTS} has no ${name}`);
  const rows = [...(list("SMLM_PICO_CONTACTS") + list("SMLM_PICO_LED")).matchAll(/ROW\(\w+, "([^"]+)", (\d+)\)/g)];
  return new Map(rows.map(([, name, pin]) => [name!, Number(pin)]));
}

// The picture's contacts with their numbers: each is one of the board's, and each GPIO
// that the board takes to a contact is in the picture once.
function picturesContacts(picture: string): Record<string, number> {
  const board = boardsContacts();
  const named = pictured(picture);
  const strange = named.filter((name) => !board.has(name));
  if (strange.length > 0) refuse(`the picture names contacts that the board has not: ${strange.join(", ")}`);
  const pins = named.map((name) => board.get(name)!);
  const missing = [...board].filter(([, pin]) => !pins.includes(pin)).map(([name]) => name);
  if (missing.length > 0) refuse(`the picture lacks contacts of the board: ${missing.join(", ")}`);
  if (new Set(pins).size < pins.length) refuse("the picture has a contact twice");
  return Object.fromEntries(named.map((name) => [name, board.get(name)!]));
}

// The page's own code, checked and turned into JavaScript.
function compiled(contacts: Record<string, number>, into: string): void {
  const code = join(work, "code");
  mkdirSync(code);
  for (const path of globSync(join(WEB, "*.ts"))) {
    const markup = MARKUP.exec(read(path))?.[0];
    if (markup !== undefined) refuse(`${basename(path)} writes markup into the page, by ${markup}`);
    copyFileSync(path, join(code, basename(path)));
  }
  copyFileSync(join(WEB, "tsconfig.json"), join(code, "tsconfig.json"));
  copyFileSync(join(tables, "page_tables.ts"), join(code, "page_tables.ts"));
  writeFileSync(join(code, "contacts.ts"),
    `// The contacts in the picture, each with the number of its GPIO.\n` +
    `export const contacts: Readonly<Record<string, number>> = ${JSON.stringify(contacts, null, 2)};\n`);
  const compiler = join(typescript, "lib/tsc.js");
  if (!existsSync(compiler)) refuse("TypeScript is not here: make fetch-web fetches it");
  const command = [compiler, "-p", code, "--outDir", into];
  const { status, stdout } = spawnSync(process.execPath, command, { encoding: "utf8" });
  if (status !== 0) refuse(`the page's code is not well typed:\n${stdout}`);
}

// The page's text, in which each {{NAME}} stands for a part, and each part has a place.
function filled(text: string, parts: Readonly<Record<string, string>>): string {
  const left = new Set(Object.keys(parts));
  const page = text.replace(/\{\{([\w.]+)\}\}/g, (_, name: string) => {
    left.delete(name);
    return parts[name] ?? refuse(`index.html wants a part that there is not: ${name}`);
  });
  if (left.size > 0) refuse(`index.html has no place for ${[...left].join(", ")}`);
  return page;
}

function refuseForeign(directory: string): void {
  for (const path of globSync(join(directory, "**/*.*"))) {
    const kind = extname(path);
    if (NOT_READ.includes(kind)) continue;
    if (!READ.includes(kind)) refuse(`${basename(path)} is of a kind that the site has not`);
    const foreign = foreignIn(read(path));
    if (foreign.length > 0) refuse(`${basename(path)} names another site: ${foreign.join(", ")}`);
  }
}

// The files that the site has as they are elsewhere.
function copied(into: string): void {
  mkdirSync(join(into, "fonts"), { recursive: true });
  for (const name of ["page.css", "mark.svg"]) copyFileSync(join(WEB, name), join(into, name));
  for (const path of globSync(join(WEB, "fonts/*.{woff2,txt}"))) copyFileSync(path, join(into, "fonts", basename(path)));
  copyFileSync(module, join(into, "page.wasm"));
  copyFileSync(join(images, `${FIRST}.img`), join(into, `${FIRST}.img`));
  copyFileSync("LICENSE", join(into, "license.txt"));
}

function written(): void {
  const project = read(join(WEB, "examples", `${FIRST}.toml`));
  const contact = /^led = "([^"]+)"/m.exec(project)?.[1] ?? refuse(`${FIRST}.toml names no contact for its led`);
  const picture = drawing(contact);
  const contacts = picturesContacts(picture);
  if (!(contact in contacts)) refuse(`${FIRST}.toml names ${contact}, which the board has not`);
  const next = join(work, "site");
  copied(next);
  compiled(contacts, next);
  writeFileSync(join(next, "index.html"), filled(read(join(WEB, "index.html")), {
    board: picture,
    "blink.sml": painted(program(FIRST)),
    "blink.toml": paintedProject(project, new Set(Object.keys(contacts))),
    "tune.sml": painted(program("tune")),
    "sonar.sml": painted(program("sonar")),
    "lamp.sml": painted(program("lamp")),
    tune: tuneFigure(program("tune")),
  }));
  refuseForeign(next);
  renameSync(next, site);
}

for (const place of [work, site]) {
  if (`${WEB}${sep}`.startsWith(`${resolve(place)}${sep}`)) throw new Error(`${place} holds the page's source`);
}
rmSync(site, { recursive: true, force: true });
rmSync(work, { recursive: true, force: true });
mkdirSync(work, { recursive: true });
try {
  written();
} catch (error) {
  if (!(error instanceof Refusal)) throw error;
  console.error(`the site is not written: ${error.message}`);
  process.exitCode = 1;
}
