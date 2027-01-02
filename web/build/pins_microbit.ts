// pins_microbit: the contacts at the edge of a BBC micro:bit V2, and what the board has of
// its own that a hand reaches or a program uses; and the board's two pictures, with the LEDs
// facing you and turned over, both with the edge below.
//
// The order, the widths and the names are those of the maker's table and picture of the edge
// (tech.microbit.org/hardware/edge-connector), a row of 40 places; what the supplies give is
// from its page on power; and where the parts are on the two faces is from its pictures of
// them (microbit.org/get-started/features/overview).

import { CENTERED, COLORS, DRAWN, PRESSED, box, kindOf, labels, named, spiWord, words } from "./pinned.ts";
import type { AllFacts, Contact, Edge, Facts, PageTable } from "./pins.ts";

// A contact of the edge: the first of its places in the row, and how many it has.  A ring has
// four, and those of the supply and of ground have a narrow contact on either side as well.
type Finger = Contact & { readonly place: string; readonly from: number; readonly wide: number };
type Room = readonly [left: number, top: number, width: number, height: number];
type Part = Contact & { readonly at: Room; readonly drawn: (room: Room) => string };
type Spot = Finger | Part;

const RING = 4;
const GUARDED = RING + 2;
const NARROW: readonly (readonly string[])[] = [["P4", "P5", "P6", "P7"], ["P8", "P9", "P10", "P11", "P12"], ["P13", "P14", "P15", "P16"], ["P19", "P20"]];
const RINGS = ["P0", "P1", "P2", "3V", "GND"];
const COUNTS = ["first", "second", "third", "fourth", "fifth"];
const lettered = (ring: string): string => ring.replace("P", "");

// The contacts that are for no part of a program's: the supplies, and the one that the maker
// keeps for itself.
const OTHERS: Readonly<Record<string, NonNullable<Contact["is"]>>> = {
  "3V": { kind: "supply", says: "About 3.3 V out, and less from two batteries, for small parts: at most 190 mA for all that is joined to the edge. It leads straight to the board's chips, so no battery and nothing of 5 V is ever joined to it" },
  GND: { kind: "ground", says: "Ground. Each part needs a way to it" },
  P12: { kind: "control", says: "Leave it free: the board's maker keeps it for an aid for people with a disability" },
};

const LIMIT = "It takes 3.3 V at the most";
function fingers(): Finger[] {
  let from = 0;
  const next = (name: string, wide: number, place: string): Finger => {
    const at = from;
    from += wide;
    const is = OTHERS[name];
    return { printed: name, id: name.toLowerCase(), spoken: wide > 1 ? `${name}, a large ring` : name, from: at, wide,
      ...(is === undefined ? { pin: name, place: `${place}. ${LIMIT}` } : { is, place, ...(/^P/.test(name) ? { takes: [name] } : {}) }) };
  };
  const corner = next("P3", 1, "The narrow contact at the left corner");
  return [corner, ...RINGS.flatMap((ring, i) => [
    next(ring, ring in OTHERS ? GUARDED : RING, `The large ring ${lettered(ring)}, ${COUNTS[i]} from the left${ring in OTHERS ? ", and the narrow contact on each side of it" : ""}`),
    ...(NARROW[i] ?? []).map((name, count) => next(name, 1, `A narrow contact between the rings ${lettered(ring)} and ${lettered(RINGS[i + 1]!)}, the ${COUNTS[count]} from the left`)),
  ])];
}
const edgeContacts = fingers();

const numbered = (name: string): string[] => Array.from({ length: 5 }, (_, i) => `${name}${i + 1}`);
const [LEFT, TOP, FOOT] = [34, 16, 300];
const PLACES = 40;
const PLACE = 10;

// Where the back has what stands behind the front too, as it is turned over.
const MOTION = [106, 200] as const;
const SPEAKER_X = 234;
const turned = (x: number): number => LEFT + PLACES * PLACE - (x - LEFT);

// A part that a program uses has its name on a pale ground, and another in a broken line.
const middle = ([left, top, width, height]: Room): [x: number, y: number] => [left + width / 2, top + height / 2];
const unused = (x: number, y: number, width: number, name: string): string =>
  box(x - width / 2, y - 10, width, 20, `${DRAWN} stroke-dasharray="3 2"`) + words(x, y + 4, name, 11, COLORS.sun, CENTERED);
const button = (name: string) => ([left, top, width]: Room): string =>
  named(left + width / 2, top + 12, name, "pin") + box(left + 8, top + 30, 48, 48, DRAWN) + `<circle cx="${left + width / 2}" cy="${top + 54}" r="14" fill="${COLORS.sun}"/>`;

const parts: readonly Part[] = [
  { printed: "25 LEDs", id: "leds", spoken: "The 25 LEDs", place: "In the middle", at: [176, 78, 116, 116],
    drawn: ([left, top]) => Array.from({ length: 25 }, (_, i) => box(left + 6 + 22 * (i % 5), top + 6 + 22 * Math.floor(i / 5), 16, 16, `fill="${COLORS.red}"`)).join(""),
    is: { kind: "part", says: "An LED is lit while its row is high and its column is low. The library grid does that for pictures and letters, with all ten" },
    ways: [{ what: "A row, ROW1 to ROW5 from the top", line: 'row = "ROW2"', type: "Pin.output" },
      { what: "A column, COL1 to COL5 from the left", line: 'column = "COL4"', type: "Pin.output" }],
    takes: [...numbered("ROW"), ...numbered("COL")], more: { at: "a-heart-on-the-leds", says: "A heart on the LEDs" } },
  { printed: "A", id: "a", spoken: "The button A", place: "The button on the left", pin: "A", at: [60, 94, 64, 88], drawn: button("A") },
  { printed: "B", id: "b", spoken: "The button B", place: "The button on the right", pin: "B", at: [344, 94, 64, 88], drawn: button("B") },
  { printed: "motion", id: "motion", spoken: "The motion sensor, on the back", place: "The motion sensor, on the back of the board", at: [turned(MOTION[0]) - 44, MOTION[1] - 12, 88, 28],
    drawn: (room) => named(...middle(room), "motion", "part"),
    is: { kind: "part", says: "It feels how the board is held and how it is moved. The library lsm303agr reads it, and nothing has to be wired" },
    ways: [{ what: "The sensor", line: 'imu = { at = "INTERNAL", address = 0x19 }', type: "I2c.device" }],
    takes: ["INTERNAL"], more: { at: "a-marble-that-rolls", says: "A marble that rolls" } },
  { printed: "logo", id: "logo", spoken: "The gold logo", place: "The gold sign above the LEDs", at: [196, 28, 76, 42],
    drawn: (room) => named(...middle(room), "logo", "part"),
    is: { kind: "part", says: "It feels a finger, and nothing has to be wired. The rings 0, 1 and 2 do too, as `TOUCH0`, `TOUCH1` and `TOUCH2`" },
    ways: [{ what: "A finger", line: 'logo = "LOGO"', type: "Touch.pad" }],
    takes: ["LOGO"], more: { at: "a-touch-that-turns-on-a-lamp", says: "A touch that turns on a lamp" } },
  { printed: "microphone", id: "microphone", spoken: "The microphone", place: "On the back. Its hole is beside the logo", at: [296, 28, 118, 42],
    drawn: ([left, top, , height]) => `<circle cx="${left + 10}" cy="${top + height / 2}" r="3" ${DRAWN}/>` + named(left + 69, top + height / 2, "microphone", "part"),
    is: { kind: "part", says: "It says how loud it is, by the library microphone, and nothing has to be wired. Its red light is on while it listens. Beside it no contact measures a voltage" },
    ways: [{ what: "How loud it is", line: 'microphone = "MICROPHONE"', type: "Samples.input" }],
    takes: ["MICROPHONE"], more: { at: "a-clap-that-turns-on-a-lamp", says: "A clap that turns on a lamp" } },
  { printed: "speaker", id: "speaker", spoken: "The speaker, on the back", place: "On the back of the board, behind the LEDs", at: [turned(SPEAKER_X) - 47, 194, 94, 28],
    drawn: (room) => named(...middle(room), "speaker", "part"),
    is: { kind: "part", says: "It plays notes, by the library tone, or sweeps and rows of them, by the library sound. Nothing has to be wired. Beside it P2 makes no wave" },
    ways: [{ what: "Notes and beeps", line: 'speaker = "SPEAKER"', type: "Pwm.output" }],
    takes: ["SPEAKER"], more: { at: "a-tune-from-the-boards-own-speaker", says: "A tune from the board's own speaker" } },
];

const WIDTH = 440;
const PITCH = 28;
const ROW = 344;
const HEIGHT = ROW + 4 * PITCH + 18;
const BELOW_HEIGHT = FOOT + 6;

const middleOf = ({ from, wide }: Finger): number => LEFT + PLACE * (from + wide / 2);
const isRing = ({ wide }: Finger): boolean => wide > 1;
const GOLD = `fill="${COLORS.sun}" stroke="${COLORS.ink}" stroke-width="1.5"`;

// The gold of a ring around x: a tab with a hole.
const ring = (x: number, letter: string): string =>
  `<path d="M${x - 19} ${FOOT}V268A19 19 0 0 1 ${x + 19} 268V${FOOT}Z" ${GOLD}/><circle cx="${x}" cy="267" r="12" fill="${COLORS.pale}" stroke="${COLORS.ink}" stroke-width="1.5"/>` +
  words(x, 295, letter, 12, COLORS.ink, CENTERED);
const strip = (left: number): string => box(left + 0.5, 264, PLACE - 1, FOOT - 264, GOLD);

const board = (): string =>
  box(204, 4, 60, 20, `fill="${COLORS.pale}" stroke="${COLORS.ink}" stroke-width="2"`) +
  `<path d="M${LEFT + 14} ${TOP}H${LEFT + PLACES * PLACE - 14}a14 14 0 0 1 14 14V${FOOT}H${LEFT}V${TOP + 14}a14 14 0 0 1 14 -14Z" fill="${COLORS.ink}"/>` +
  words(234, 14, "USB", 10, COLORS.ink, CENTERED);

// What the picture says of a pin behind its name.
const wordsOf = (facts: Facts): string[] => [facts.also, facts.pair?.is, spiWord(facts)].filter((word) => word !== undefined);

// A narrow contact: the gold, a line from it, and its name below.  Between two rings the names
// stand one below the other in the order of the contacts, and no line crosses another.
function narrow(contact: Finger, facts: AllFacts): string {
  const group = NARROW.find((names) => names.includes(contact.printed));
  const x = middleOf(contact);
  const behind = contact.pin === undefined ? [] : wordsOf(facts.get(contact.pin)!);
  const kind = kindOf(contact);
  const press = (left: number, right: number, y: number): string => box(left, y - PITCH / 2, right - left, PITCH, PRESSED) + box(x - PLACE / 2, 264, PLACE, 50, PRESSED);
  const way = (path: string): string => `<path d="${path}" fill="none" stroke="${COLORS.ink}" stroke-width="1.5"/>`;
  if (group === undefined) return press(0, 62, ROW) + strip(x - PLACE / 2) + way(`M${x} ${FOOT}V${ROW - 10}`) + labels(60, ROW, "left", contact.printed, kind, behind);
  const i = group.indexOf(contact.printed);
  const [near, y] = [spanOf(group)[1], ROW + PITCH * i];
  const gutter = near + 4 + 3 * i;
  return press(...spanOf(group), y) + strip(x - PLACE / 2) +
    way(`M${x} ${FOOT}V${FOOT + 4 * (group.length - i)}H${gutter}V${y}H${near}`) + labels(near, y, "left", contact.printed, kind, behind);
}

// The room of the names between two rings, which ends right of their contacts.
function spanOf(group: readonly string[]): [left: number, right: number] {
  const right = 128 + 88 * NARROW.indexOf(group);
  return [right - 68, right];
}

function finger(contact: Finger, facts: AllFacts): string {
  if (!isRing(contact)) return narrow(contact, facts);
  const x = middleOf(contact);
  const left = LEFT + PLACE * contact.from;
  const sides = contact.wide === GUARDED ? strip(left) + strip(left + PLACE * (GUARDED - 1)) : "";
  return box(left, 222, PLACE * contact.wide, FOOT - 222, PRESSED) + sides + ring(x, lettered(contact.printed)) + named(x, 236, contact.printed, kindOf(contact));
}

const part = ({ at, drawn }: Part): string => box(...at, PRESSED) + drawn(at);

const isPart = (contact: Spot): contact is Part => "at" in contact;

// Turned over: the rings are there again, from the right, and the narrow contacts are not.
function below(): string {
  const tag = (x: number, y: number, name: string, width = 84): string => box(x - width / 2, y - 13, width, 26, DRAWN) + words(x, y + 4, name, 11, COLORS.sun, CENTERED);
  return board() + tag(310, 42, "reset") + tag(394, 42, "battery", 74) + tag(126, 110, "processor") + tag(SPEAKER_X, 130, "speaker") + tag(...MOTION, "motion") +
    edgeContacts.filter(isRing).map((contact) => ring(turned(middleOf(contact)), lettered(contact.printed))).join("");
}

// What the board itself has at a pin, and what to keep away from it.
function note({ printed }: Spot, { also, pair, wave, isAnalog }: Facts): string | undefined {
  const column = also?.startsWith("COL") ? Number(also.slice(3)) : undefined;
  if (column !== undefined) {
    const knob = isAnalog ? ". It can read a knob" : "";
    return `It is the ${COUNTS[column - 1]} column of the LEDs too, ${also}: leave it free in a program that lights them${knob}`;
  }
  if (/^P\d/.test(also ?? "")) return `It reads false while it is pressed. ${also} at the edge is the same pin`;
  if (also !== undefined) return `It is the button ${also} too, which joins it to ground: nothing else belongs here`;
  if (pair !== undefined) return "A resistor of the board holds it high. Keep it for parts on I2C";
  if (RINGS.includes(printed)) {
    const waves = `It can read a knob, and dim a light or turn a servo${wave!.length === 0 ? "" : `, but not beside ${wave!.join(" or ")}`}`;
    return `A clip, a banana plug or a screw holds here. Keep the clip off the narrow contacts on both sides. ${waves}`;
  }
  return undefined;
}

function markdown(facts: AllFacts): PageTable[] {
  const line = (text: string): string => `\`${text}\``;
  const ofEdge = (contact: Finger): string[] => {
    const own = contact.pin === undefined ? undefined : facts.get(contact.pin)!;
    const bus = own?.pair ? `I2C, ${own.pair.is}, with ${line(own.pair.other)}` : own?.spi ? `SPI, ${own.spi}` : "";
    const free = `Free${own?.spi ? " while no part is on SPI" : ""}`;
    return [`**${contact.printed}**${isRing(contact) ? ", a large ring" : ""}`, bus, own === undefined ? contact.is!.says : note(contact, own) ?? free];
  };
  const ofPart = (contact: Part): string[] => [`**${contact.printed}**`,
    contact.pin === undefined ? (contact.ways ?? []).map(({ line: text }) => line(text)).join(" and ") : line(`button = { at = "${contact.pin}", pull = "up" }`),
    contact.pin === undefined ? contact.is!.says : note(contact, facts.get(contact.pin)!)!];
  return [
    { heading: "### The edge, from the left", head: ["Contact", "On a bus", "What to know"], rows: edgeContacts.map(ofEdge) },
    { heading: "### The board's own parts", head: ["Part", "The line for it", "What to know"], rows: parts.map(ofPart) },
  ];
}

export const microbit: Edge<Spot> = {
  page: "docs/microbit.md", name: "BBC micro:bit V2", tables: ["microbit"], contacts: [...edgeContacts, ...parts], lights: [],
  every: [], select: "P16", note, markdown,
  width: WIDTH, height: HEIGHT, belowHeight: BELOW_HEIGHT,
  above: (facts, around) => board() + words(92, 206, "micro:bit V2", 11, COLORS.sun, CENTERED) +
    [...edgeContacts, ...parts].map((contact: Spot) => around(contact, isPart(contact) ? part(contact) : finger(contact, facts))).join(""),
  below,
  spot: (contact) => {
    if (isPart(contact)) return contact.at;
    if (isRing(contact)) return [LEFT + PLACE * contact.from, 223, PLACE * contact.wide, FOOT - 222];
    const group = NARROW.find((names) => names.includes(contact.printed));
    const [left, right] = group === undefined ? [1, 62] : spanOf(group);
    return [left, ROW + PITCH * (group?.indexOf(contact.printed) ?? 0) - PITCH / 2 + 1, right - left, PITCH - 2];
  },
};
