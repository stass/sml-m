// site: writes the page as one directory of static files, which any host that serves a
// directory unchanged can publish.  Run where the repository begins:
//
//   node web/build/site.ts VERSION TABLES TYPESCRIPT MODULES COMPILER IMAGES ENTRIES WORK SITE
//
// VERSION is the runtime's, from which follows what the page says of the release.  TABLES is
// the directory of page_tables.ts and of notices.txt, the notices of what the
// site has of others, TYPESCRIPT that of the compiler of TypeScript, MODULES that of each
// board's module, page_BOARD.wasm, COMPILER the script of the compiler's, with its wasm in
// the directory of the same name beside it, and IMAGES the directory with what smlmc made
// of each example: NAME.img and its places, NAME.places.  ENTRIES is the directory of the
// tables of the boards whose pins a page shows, BOARD.txt.  WORK is this command's own, and
// SITE is written new.  It uses no network.  What it refuses it says in one line, and then
// there is no SITE.

import { spawnSync } from "node:child_process";
import { copyFileSync, existsSync, globSync, mkdirSync, readFileSync, renameSync, rmSync, statSync, writeFileSync } from "node:fs";
import { basename, dirname, extname, join, relative, resolve, sep } from "node:path";
import { imageIn, placesIn, wordsFor, type Answer } from "../compiler.ts";
import { boards, pictured, type DrawnBoard, type Sharing } from "./boards.ts";
import { examples, type Example } from "./examples.ts";
import { pages } from "./guide.ts";
import { letters, wordmark } from "./letters.ts";
import { foreignIn, tagsOf } from "./origins.ts";
import { barFor, filled, guideOf, type Guide } from "./pages.ts";
import { escaped, painted } from "./paint.ts";
import { figuresOf } from "./pinout.ts";
import { playerOf, sheetForLink } from "./player.ts";
import { Refusal, refuse } from "./refusal.ts";
import { ADDRESS, releaseOf, withoutGuideLinks, withoutLinks } from "./release.ts";
import { tuneFigure } from "./tune.ts";

const WEB = join(import.meta.dirname, "..");

// The kinds of file on the site: those that a browser reads for more to ask for, which
// are looked through, and those that it does not.  The map of the site is a search engine's.
const READ = [".css", ".html", ".js", ".svg"];
const NOT_READ = [".img", ".places", ".txt", ".wasm", ".woff2", ".xml"];

// The ways by which a text becomes markup, of which the page's code uses none.
const MARKUP = /\b(?:innerHTML|outerHTML|insertAdjacentHTML|setHTML\w*|srcdoc|DOMParser|createContextualFragment|document\.write\w*)\b/;

const places = process.argv.slice(2);
if (places.length !== 9) throw new Error("usage: site.ts VERSION TABLES TYPESCRIPT MODULES COMPILER IMAGES ENTRIES WORK SITE");
const [version, tables, typescript, modules, compiler, images, entries, work, site] = places as [string, string, string, string, string, string, string, string, string];

const read = (path: string): string => readFileSync(path, "utf8");
const programFile = (name: string): string => join("examples", name, `${name}.sml`);
const projectFile = (name: string): string => join(WEB, "examples", `${name}.toml`);
const program = (name: string): string => read(programFile(name));

// The names of these lists of the header, each with the number of its first GPIO.
function boardsContacts(file: string, lists: readonly string[]): Map<string, number> {
  const header = read(file);
  const list = (name: string): string =>
    new RegExp(`#define\\s+${name}\\(ROW\\)((?:.*\\\\\\n)*.*)`).exec(header)?.[1] ?? refuse(`${file} has no ${name}`);
  const rows = [...lists.map(list).join("").matchAll(/ROW\(\w+, "([^"]+)", (?:(\d+) \* 32 \+ )?(\d+)\)/g)];
  return new Map(rows.map(([, name, port, pin]) => [name!, 32 * Number(port ?? 0) + Number(pin)]));
}

function sharingOn({ header, contacts }: DrawnBoard): Sharing {
  const pins = boardsContacts(header, contacts);
  return (name) => [...pins].filter(([other, pin]) => other !== name && pin === pins.get(name)).map(([other]) => other);
}

type Contacts = Readonly<Record<string, readonly string[]>>;

// The names in the picture of each contact of the board, which prints some under two: one
// of a pin, and two of a pair for the I2C bus, its data and its clock.  Each pin that the
// picture has is one of the board's, and each GPIO that the board takes to a contact is
// in the picture once.
function picturesContacts({ header, contacts, pairs }: DrawnBoard, picture: string): Contacts {
  const board = boardsContacts(header, contacts);
  const named = pictured(picture);
  const strange = named.filter((name) => !board.has(name));
  if (strange.length > 0) refuse(`the picture names contacts that the board has not: ${strange.join(", ")}`);
  const pins = named.map((name) => board.get(name)!);
  const missing = [...board].filter(([, pin]) => !pins.includes(pin)).map(([name]) => name);
  if (missing.length > 0) refuse(`the picture lacks contacts of the board: ${missing.join(", ")}`);
  if (new Set(pins).size < pins.length) refuse("the picture has a contact twice");
  const pinned = (pin: number): string => named[pins.indexOf(pin)] ?? refuse(`the picture has no GPIO ${pin}, which a pair has`);
  return Object.fromEntries([
    ...[...board].map(([name, pin]) => [name, [pinned(pin)]]),
    ...[...boardsContacts(header, pairs)].map(([name, data]) => [name, [pinned(data), pinned(data + 1)]]),
  ]);
}

// The page's own code, checked and turned into JavaScript.
function compiled(contacts: Readonly<Record<string, Contacts>>, into: string): void {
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
    `// The contacts of each board, each with the names of its pins in the picture.\n` +
    `import type { Board } from "./page_tables.ts";\n` +
    `export type Contacts = Readonly<Record<string, readonly string[] | undefined>>;\n` +
    `export const contacts: Readonly<Record<Board, Contacts>> = ${JSON.stringify(contacts, null, 2)};\n`);
  const checker = join(typescript, "lib/tsc.js");
  if (!existsSync(checker)) refuse("TypeScript is not here: make fetch-web fetches it");
  const command = [checker, "-p", code, "--outDir", into];
  const { status, stdout } = spawnSync(process.execPath, command, { encoding: "utf8" });
  if (status !== 0) refuse(`the page's code is not well typed:\n${stdout}`);
}

// What of a file of the site a browser could ask for by itself.  The landing page is looked
// at whole, but for its links to the repository.
function askedIn(name: string, text: string): string {
  if (name === "index.html") return withoutLinks(text);
  return name.endsWith(".html") ? tagsOf(withoutGuideLinks(text)) : text;
}

function refuseForeign(directory: string): void {
  for (const path of globSync(join(directory, "**/*.*"))) {
    if (statSync(path).isDirectory()) continue;
    const kind = extname(path);
    if (NOT_READ.includes(kind)) continue;
    if (!READ.includes(kind)) refuse(`${basename(path)} is of a kind that the site has not`);
    const name = relative(directory, path);
    const foreign = foreignIn(askedIn(name, read(path)));
    if (foreign.length > 0) refuse(`${name} names another site: ${foreign.join(", ")}`);
  }
}

// The files that the site has as they are elsewhere.
function copied(into: string): void {
  mkdirSync(join(into, "fonts"), { recursive: true });
  for (const name of ["page.css", "guide.css", "mark.svg"]) copyFileSync(join(WEB, name), join(into, name));
  for (const path of globSync(join(WEB, "fonts/*.{woff2,txt}"))) copyFileSync(path, join(into, "fonts", basename(path)));
  for (const { name } of boards) copyFileSync(join(modules, `page_${name}.wasm`), join(into, `${name}.wasm`));
  copyFileSync(compiler, join(into, "page_compiler.js"));
  // Only what the script asks for: an older build may have left its own beside it.
  const [name] = /\bcode-[0-9a-f]+/.exec(read(compiler)) ?? refuse("the compiler's script names no wasm");
  mkdirSync(join(into, "page_compiler.assets"));
  copyFileSync(join(compiler.replace(/\.js$/, ".assets"), `${name}.wasm`), join(into, "page_compiler.assets", `${name}.wasm`));
  copyFileSync("LICENSE", join(into, "license.txt"));
  const notices = read(join(tables, "notices.txt"));
  const unread = boards.filter(({ name }) => !notices.includes(`${name}.wasm, a board`));
  if (unread.length > 0) refuse(`the notices are not those of ${unread.map(({ name }) => `${name}.wasm`).join(", ")}`);
  writeFileSync(join(into, "notices.txt"), notices);
}

// What the page's compiler makes of each example, by its name.
function builtInPage(): ReadonlyMap<string, Answer> {
  const answers = join(work, "answers");
  const list = join(work, "commands");
  mkdirSync(answers);
  writeFileSync(list, examples.map(({ name }) => [name, ...wordsFor(projectFile(name), programFile(name))].join("\t")).join("\n"));
  // The last word is the stack of the compiler's worker, in megabytes.
  const command = [join(WEB, "compile_programs.ts"), compiler, list, answers, "1"];
  const { status, stderr } = spawnSync(process.execPath, command, { encoding: "utf8" });
  if (status !== 0) refuse(`the page's compiler does not run:\n${stderr}`);
  return new Map(examples.map(({ name }) => {
    const answer = JSON.parse(read(join(answers, `${name}.json`)));
    if (answer.status !== 0) refuse(`the page's compiler does not build ${name}: ${answer.thrown ?? answer.stderr}`);
    const files = answer.files.map((file: { contents: string }) => ({ ...file, contents: Buffer.from(file.contents, "base64") }));
    return [name, { ...answer, files }];
  }));
}

// The image of each example with its places, as the release's compiler made them.  A
// visitor's Run of the same texts has to make the same.
function shipped(answers: ReadonlyMap<string, Answer>, into: string): void {
  for (const [name, answer] of answers) {
    const image = readFileSync(join(images, `${name}.img`));
    const places = Buffer.from(`${name}.toml\n${read(join(images, `${name}.places`))}`);
    if (!image.equals(imageIn(answer)) || !places.equals(placesIn(answer, `${name}.toml`))) {
      refuse(`${name}.img is stale: the page's compiler makes another image of the example's texts`);
    }
    writeFileSync(join(into, `${name}.img`), image);
    writeFileSync(join(into, `${name}.places`), places);
  }
}

// An example's project file: its text, the libraries that it names and the contacts of
// its devices; for the recorder of timed pulses, the contact of its line.
type Project = { readonly text: string; readonly libraries: readonly string[]; readonly contacts: readonly string[] };

function projectOf({ name }: Example, { libraries }: Answer): Project {
  const text = read(projectFile(name));
  const [, devices] = /^\[devices\]\n((?:.+\n)*)/m.exec(text) ?? refuse(`${name}.toml has no devices`);
  const contacts = devices!.trimEnd().split("\n").map((line) =>
    /^\w+ = (?:\{ at = (?:"PULSES", line = )?)?"([^"]+)"/.exec(line)?.[1] ?? refuse(`${name}.toml has a device with no contact: ${line}`));
  return { text, libraries, contacts };
}

// The examples to choose among: a tab for each and its sentences, the first shown.
const chosenAmong = (examples: readonly Example[]): Record<"tabs" | "says", string> => ({
  tabs: examples.map(({ name, tab }, i) => `<button type="button" aria-pressed="${i === 0}" data-example="${name}">${tab}</button>`).join(""),
  says: examples.map(({ name, says }, i) => `<p data-of="${name}"${i === 0 ? "" : " hidden"}>${escaped(says)}</p>`).join(""),
});

function placed({ texts, pictures }: Guide, into: string): void {
  const place = (name: string): string => {
    const path = join(into, name);
    mkdirSync(dirname(path), { recursive: true });
    return path;
  };
  for (const [name, text] of texts) writeFileSync(place(name), text);
  for (const [name, file] of pictures) copyFileSync(file, place(name));
}

function written(): void {
  const answers = builtInPage();
  const projects = new Map(examples.map((example) => [example, projectOf(example, answers.get(example.name)!)]));
  const pictures = new Map(boards.map((board) => {
    const own = examples.find((example) => example.board === board.name) ?? refuse(`${board.name} has no example`);
    return [board, board.picture(projects.get(own)!.contacts, sharingOn(board))];
  }));
  const contacts = Object.fromEntries([...pictures].map(([board, picture]) => [board.name, picturesContacts(board, picture)]));
  for (const [{ name, board }, project] of projects) {
    const strange = project.contacts.filter((contact) => !Object.hasOwn(contacts[board]!, contact));
    if (strange.length > 0) refuse(`${name}.toml names ${strange.join(", ")}, which the board has not`);
  }
  const release = releaseOf(version) ?? refuse(`${version} is no version`);
  const next = join(work, "site");
  copied(next);
  shipped(answers, next);
  compiled(contacts, next);
  const { headline, download, source } = release;
  const landing = filled("index.html", read(join(WEB, "index.html")), {
    headline, download, source, address: ADDRESS, letters, wordmark, sections: barFor(""),
    ...chosenAmong(examples),
    ...playerOf(
      [...projects].map(([{ name, board }, { text, libraries }]) => ({ name, board, libraries, program: program(name), project: text })),
      [...pictures].map(([{ name }, picture]) => ({ board: name, picture })),
    ),
    sheet_for_link: sheetForLink,
    "tune.sml": painted(program("tune")),
    "sonar.sml": painted(program("sonar")),
    "lamp.sml": painted(program("lamp")),
    tune: tuneFigure(program("tune")),
  });
  const template = read(join(WEB, "guide.html"));
  const foreign = foreignIn(template);
  if (foreign.length > 0) refuse(`guide.html names another site: ${foreign.join(", ")}`);
  placed(guideOf(pages, template, landing, release, figuresOf(entries)), next);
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
