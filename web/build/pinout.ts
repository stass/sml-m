// pinout: the pins of a board as its page has them.  For the Markdown of the page, which
// reads at GitHub too, two pictures and the tables; for the site, in the place of the first
// picture, the same with a card for each contact, which a press on the contact shows.
//
// What is read for it is the text of each board's table in C (runtime/test/board_entries.c),
// in one directory under the board's name.  web/test/pins.mjs holds the pages to it.

import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { basename, dirname, join } from "node:path";
import { pico, pico2 } from "./pins_pico.ts";
import { drawnProject, escaped } from "./paint.ts";
import { microbit } from "./pins_microbit.ts";
import { tdeck } from "./pins_tdeck.ts";
import { factsOf, tableOf, type AllFacts, type Contact, type Edge, type Facts, type PageTable, type Way } from "./pins.ts";
import { refuse } from "./refusal.ts";

export const edges = [pico, pico2, microbit, tdeck] as readonly Edge[];

// The names in a sentence.
const listed = (names: readonly string[], last = "and"): string =>
  names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} ${last} ${names.at(-1)}`;

// Of these pins one at a time, in the order of their numbers.
const oneOf = (names: readonly string[]): string =>
  `Only one of ${listed([...names].sort((one, other) => one.localeCompare(other, "en", { numeric: true })))}`;

// What can be joined to a pin of the chip: nothing where it cannot.
type Pin = Facts & { readonly name: string; readonly select: string };
const ways: readonly ((pin: Pin) => Way | false | undefined | readonly Way[])[] = [
  ({ name, isOutput }) => isOutput && { what: "A light, a relay", line: `light = "${name}"`, type: "Pin.output" },
  ({ name, pulls }) => pulls.includes("up") && { what: "A button", line: `button = { at = "${name}", pull = "up" }`, type: "Pin.input" },
  ({ name, pulls }) => pulls.includes("none") && { what: "A motion detector", line: `motion = { at = "${name}", pull = "none" }`, type: "Pin.input" },
  ({ name, wave }) => wave && { what: "A light that dims, a servo, a buzzer", line: `servo = "${name}"`, type: "Pwm.output",
    ...(wave.length > 0 && { note: `${oneOf([name, ...wave])} at a time` }) },
  ({ name, isStrip }) => isStrip && { what: "A strip of color LEDs", line: `strip = { at = "${name}", pixels = 30 }`, type: "ColorLed.strip", note: "One strip in a program" },
  ({ name, hasPulses }) => hasPulses && { what: "A sensor that answers in pulses", line: `sensor = { at = "PULSES", line = "${name}" }`, type: "Pulse.line" },
  ({ name, isAnalog, also }) => isAnalog && { what: "A knob, a joystick", line: `knob = "${name}"`, type: "Analog.input",
    note: `From 0 to 3.3 V${also === undefined ? "" : `. ${also} is another name for it`}` },
  ({ name, touch }) => touch !== undefined && { what: "A finger on the ring itself", line: `ring = "${touch}"`, type: "Touch.pad", note: `${touch} and ${name} are one pad: one of them in a program` },
  ({ name, pair }) => pair && { what: "A screen or a sensor on I2C", line: `screen = { at = "${pair.name}", address = 0x3C }`, type: "I2c.device",
    note: `${name} is ${pair.is}, and ${pair.other} is ${pair.is === "SDA" ? "SCL" : "SDA"}. One pair in a program, with many parts on it` +
      (pair.short ? `. "${pair.short}" means this pair too` : "") },
  ({ name, spi, select }) => spi !== undefined && { what: "A part on SPI", line: `chip = { at = "SPI", select = "${select}" }`, type: "Spi.device",
    note: `${name} is the ${spi} of the bus. The select line is any other pin` },
  ({ name, serial }) => serial.map(({ line, is, among }) => ({
    what: is === "sends" ? "A part that hears a serial line" : "A GPS module, or another part that sends on a serial line",
    line: `${is === "sends" ? "printer" : "gps"} = "${name}"`, type: is === "sends" ? "Stream.writer" : "Stream.reader",
    note: among.length > MANY ? `It ${is} on the serial line. One pin of a program does` : `It ${is} on line ${line}. ${oneOf([name, ...among])} does at a time` })),
];
// So many pins are no list that helps anybody.
const MANY = 8;

// The lines on a contact's card.
export const waysOf = ({ select }: Edge, { pin, ways: own }: Contact, facts: AllFacts): readonly Way[] =>
  pin === undefined ? own ?? [] : ways.flatMap((way) => way({ name: pin, select, ...facts.get(pin)! }) || []);

/* ---- for the Markdown ---- */

const markdownOf = ({ heading, head, rows }: PageTable): string =>
  `${heading}\n\n` + [head, head.map(() => "---"), ...rows]
    .map((cells) => `|${cells.map((cell) => (cell === "---" ? cell : cell === "" ? " " : ` ${cell} `)).join("|")}|`).join("\n");

const svg = ({ width, height }: Pick<Edge, "width" | "height">, name: string, drawn: string, more: string): string =>
  `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${width} ${height}" ${more} role="img" aria-label="${escaped(name)}" font-family="Archivo, Helvetica, Arial, sans-serif">${drawn}</svg>`;

// A picture as a file, on a ground of its own, since a page may be dark.
function picture(edge: Pick<Edge, "width" | "height">, name: string, drawn: string): string {
  const MARGIN = 14;
  return `${svg({ width: edge.width + 2 * MARGIN, height: edge.height + 2 * MARGIN }, name,
    `\n<rect width="100%" height="100%" fill="#FFCE4A"/>\n<g transform="translate(${MARGIN} ${MARGIN})">\n${drawn}\n</g>\n`,
    `width="${edge.width + 2 * MARGIN}" height="${edge.height + 2 * MARGIN}"`)}\n`;
}

// The board turned over, whose picture may be less high.
const turned = ({ width, height, belowHeight = height }: Edge): Pick<Edge, "width" | "height"> => ({ width, height: belowHeight });

const nameOf = (edge: Edge): string => basename(edge.page, ".md");
// The files of the picture from above and of the one turned over.
const picturesOf = (edge: Edge): readonly [string, string] =>
  [join(dirname(edge.page), "pictures", `${nameOf(edge)}_pins.svg`), join(dirname(edge.page), "pictures", `${nameOf(edge)}_pins_below.svg`)];

// What the page has to hold, and its pictures by their files.
export function forMarkdown(edge: Edge, facts: AllFacts): { readonly tables: readonly string[]; readonly pictures: ReadonlyMap<string, string> } {
  const [from, under] = picturesOf(edge);
  return {
    // Each under its heading, so that none can stand under another's.
    tables: edge.markdown(facts).map(markdownOf),
    pictures: new Map([
      [from, picture(edge, `The pins of the ${edge.name}, from above`, edge.above(facts, (_, drawn) => `<g>${drawn}</g>\n`))],
      [under, picture(turned(edge), `The pins of the ${edge.name}, turned over`, edge.below(facts))],
    ]),
  };
}

/* ---- for the site ---- */

// What stands in the place of each picture of the page, by the picture's file.
function forSite(edge: Edge, facts: AllFacts): ReadonlyMap<string, string> {
  const [from, under] = picturesOf(edge);
  return new Map([[from, figure(edge, facts)],
    [under, svg(turned(edge), `The pins of the ${edge.name}, turned over`, edge.below(facts), 'class="edge alone"')]]);
}

function card(edge: Edge, contact: Contact, facts: AllFacts): string {
  const { printed, id, place, pin, is, more } = contact;
  const own = pin === undefined ? undefined : facts.get(pin)!;
  const frame = (of: Contact, name: string): string => {
    const [x, y, width, height] = edge.spot(of);
    return `<rect class="${name}" x="${x}" y="${y}" width="${width}" height="${height}"/>`;
  };
  const sharing = edge.contacts.filter((other) => other.pin !== undefined && own?.wave?.includes(other.pin));
  const way = ({ what, line, note }: Way): string =>
    `<dt>${escaped(what)}</dt><dd><code>${drawnProject(line).replace("\n", "")}</code>${note === undefined ? "" : `<span>${escaped(note)}</span>`}</dd>`;
  const says = own === undefined ? is!.says : edge.note?.(contact, own);
  const lines = waysOf(edge, contact, facts).map(way).join("");
  return `<div class="card">` +
    `<svg class="marks" viewBox="0 0 ${edge.width} ${edge.height}" aria-hidden="true">${sharing.map((other) => frame(other, "shares")).join("")}${frame(contact, "this")}</svg>` +
    `<section id="${id}"><h3>${printed}</h3><p class="place">${place}</p>` +
    (says === undefined ? "" : `<p>${escaped(says)}.</p>`) + (lines === "" ? "" : `<dl>${lines}</dl>`) +
    (more === undefined ? "" : `<p><a href="#${more.at}">${escaped(more.says)}</a></p>`) +
    '<a class="close" href="#closed">Close</a></section></div>';
}

// The picture from above, whose contacts lead to their cards, and the cards beside it.  A
// press is a link, and the page shows the card that its address names, so it has no script;
// to close a card is to go to a place that is always in sight.
function figure(edge: Edge, facts: AllFacts): string {
  const drawn = edge.above(facts, (contact, drawn) =>
    `<a href="#${contact.id}" aria-label="${escaped(contact.spoken)}">${drawn}</a>`);
  return `<div class="pins"><span id="closed"></span>${svg(edge, `The pins of the ${edge.name}, from above`, drawn, 'class="edge"').replace('role="img"', 'role="group"')}` +
    `<div class="cards"><p class="ask">Press a name: what it is for, and the line for your project file, come here.</p>` +
    `${edge.contacts.map((contact) => card(edge, contact, facts)).join("\n")}</div></div>`;
}

/* ---- the check ---- */

// The facts of a board, from the texts of its tables.
export function factsFrom(edge: Edge, tables: string): AllFacts {
  const [first, ...others] = edge.tables.map((name) => tableOf(readFileSync(join(tables, `${name}.txt`), "utf8")));
  const alike = JSON.stringify(first!.filter(({ name }) => !edge.lights.includes(name)));
  if (others.some((table) => JSON.stringify(table) !== alike)) refuse(`the boards of ${edge.page} differ in more than ${edge.lights.join(", ")}`);
  return factsOf(first!, edge);
}

// What stands in the place of each picture of these pages on the site, by the picture's file.
export const figuresOf = (tables: string): ReadonlyMap<string, string> =>
  new Map(edges.flatMap((edge) => [...forSite(edge, factsFrom(edge, tables))]));

// What is not as it has to be, a line for each.  What it has to be is then in work.
export function findings(edge: Edge, tables: string, work: string): string[] {
  const { tables: wanted, pictures } = forMarkdown(edge, factsFrom(edge, tables));
  const kept = (path: string, text: string): string => {
    mkdirSync(work, { recursive: true });
    const place = join(work, basename(path));
    writeFileSync(place, text);
    return place;
  };
  const page = readFileSync(edge.page, "utf8");
  const missing = wanted.filter((table) => !page.includes(`\n${table}\n`));
  return [
    ...(missing.length === 0 ? [] : [`${edge.page} has not the tables of its board: they are in ${kept(`${nameOf(edge)}_tables.md`, `${wanted.join("\n\n")}\n`)}`]),
    ...[...pictures].filter(([path, text]) => !existsSync(path) || readFileSync(path, "utf8") !== text)
      .map(([path, text]) => `${path} is not its board's picture: that is ${kept(path, text)}`),
  ];
}
