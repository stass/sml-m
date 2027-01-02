// pins: what each contact of a board can do, from the board's own table in C.
//
// The table comes as the text that runtime/test/board_entries.c prints: of each entry its
// kind, its name, the pins that it occupies, the whole that it is a part of, and the pulls
// that an input admits.  Nothing here knows a chip.  A pin that no plain output or input has
// is something behind the contacts, such as the counter of a wave, and entries that have it
// in common are one at a time.  A table with what the page has no words for is refused.

import { refuse } from "./refusal.ts";

type Entry = { readonly kind: string; readonly name: string; readonly pins: readonly number[]; readonly whole: number; readonly pulls: readonly string[] };
export type Table = readonly Entry[];

// What can be joined to a pin of the chip, or had from a part of the board: in words, the
// line of the project file, the type that the program has for it, and what else there is to
// know.
export type Way = { readonly what: string; readonly line: string; readonly type: string; readonly note?: string };

// What a hand or a wire reaches on the board, with a card of its own.
export type Contact = {
  // As the board has it printed there, or what the part is called.
  readonly printed: string;
  // Its address within the page.
  readonly id: string;
  // Its name for who hears the picture, and where it is.
  readonly spoken: string;
  readonly place: string;
  // The name in a project file, where it is a pin of the chip.
  readonly pin?: string;
  // What it is where it is none: for the drawing, in a word if there is room, and in full.
  readonly is?: { readonly kind: "supply" | "ground" | "control" | "part"; readonly word?: string; readonly says: string };
  // Of a part of the board: the lines for it, the names that the table has for it, and the
  // heading of the page that tells more.
  readonly ways?: readonly Way[];
  readonly takes?: readonly string[];
  readonly more?: { readonly at: string; readonly says: string };
};

export type Facts = {
  // Another name that a project file may have for it.
  readonly also: string | undefined;
  readonly isOutput: boolean;
  // The pulls that it admits as an input: none of them where it is no input.
  readonly pulls: readonly string[];
  readonly hasPulses: boolean;
  readonly isStrip: boolean;
  readonly isAnalog: boolean;
  // The name by which it feels a finger.
  readonly touch: string | undefined;
  // The name of its pair, what it is there, the contact beside it, and the short name of
  // the pair that has one.
  readonly pair: { readonly name: string; readonly is: string; readonly other: string; readonly short: string | undefined } | undefined;
  readonly spi: string | undefined;
  // Of each serial line its number from 1 on, what the contact does there, and the others
  // that do the same there, of which a program has one.
  readonly serial: readonly { readonly line: number; readonly is: "sends" | "receives"; readonly among: readonly string[] }[];
  // The others that have no wave while this one has: contacts, and lights of the board.
  // Undefined where it has no wave itself.
  readonly wave: readonly string[] | undefined;
};
export type AllFacts = ReadonlyMap<string, Facts>;

// A table of the page, under its heading.
export type PageTable = { readonly heading: string; readonly head: readonly string[]; readonly rows: readonly (readonly string[])[] };

export type Edge<C extends Contact = Contact> = {
  // The page of docs/ that it is for, and what the board is called.
  readonly page: string;
  readonly name: string;
  // The tables of the boards that the page is of, which are alike but for the lights.
  readonly tables: readonly string[];
  readonly contacts: readonly C[];
  // The outputs that are at no contact and on no card.
  readonly lights: readonly string[];
  // The kinds of which the page says that every pin is one.
  readonly every: readonly string[];
  // The pin that stands for the select in the line of a part on SPI.
  readonly select: string;
  // What a card says of a pin before its lines, as what to keep away from it.
  note?(contact: C, facts: Facts): string | undefined;
  markdown(facts: AllFacts): readonly PageTable[];
  // The pictures, without the element around them: from above, with what the caller puts
  // around each contact, and turned over.
  readonly width: number;
  readonly height: number;
  above(facts: AllFacts, around: (contact: C, drawn: string) => string): string;
  readonly belowHeight?: number;
  below(facts: AllFacts): string;
  // Where a contact is in the picture from above: across, down, and how wide and high.
  spot(contact: C): readonly [number, number, number, number];
};

// The kinds of which a pin's card, or the page of every board, tells by itself.
const TOLD = ["Pin.output", "Pin.input", "Pwm.output", "ColorLed.strip", "Analog.input", "I2c.device", "Spi.device",
  "Stream.reader", "Stream.writer", "Pulse.line", "Store.bytes", "Store.number", "Temperature.sensor", "Touch.pad", "Light.row"];
const PAIR = ["SDA", "SCL"];
const SPI = ["clock", "data out", "data in"];

export function tableOf(text: string): Table {
  const words = (list: string): string[] => list.split(" ").filter((word) => word !== "");
  return text.split("\n").slice(0, -1).map((line) => {
    const [kind, name, pins, whole, pulls] = line.split("\t");
    if (pulls === undefined) refuse(`a board's table has a line of another form: ${line}`);
    return { kind: kind!, name: name!, pins: words(pins!).map(Number), whole: Number(whole), pulls: words(pulls!) };
  });
}

// Of each contact that is a pin of the chip, by its name, what the table has for it.
export function factsOf(table: Table, { contacts, lights, every }: Pick<Edge, "contacts" | "lights" | "every">): AllFacts {
  const named = (kind: string, name: string): Entry | undefined => table.find((entry) => entry.kind === kind && entry.name === name);
  const plain = table.filter(({ kind }) => kind === "Pin.output" || kind === "Pin.input");
  const isPlain = new Set(plain.flatMap(({ pins }) => pins));
  const pins = contacts.flatMap(({ pin }) => pin ?? []);
  const numberOf = (name: string): number => plain.find((entry) => entry.name === name)?.pins[0] ?? refuse(`the board's table has no pin ${name}`);
  // Where two contacts are one pin of the chip, the first has the number.
  const byNumber = new Map([...pins].reverse().map((name) => [numberOf(name), name]));
  const nameAt = (number: number): string => byNumber.get(number) ?? refuse(`the page has no contact for the board's pin ${number}`);

  const taken = new Set(contacts.flatMap(({ takes }) => takes ?? []));
  const absent = [...taken].filter((name) => !table.some((entry) => entry.name === name));
  if (absent.length > 0) refuse(`the page has a card for what the board's table lacks: ${absent.join(", ")}`);
  const unshown = plain.filter(({ name, pins: [number] }) => !byNumber.has(number!) && !lights.includes(name) && !taken.has(name));
  if (unshown.length > 0) refuse(`the page lacks contacts of the board: ${unshown.map(({ name }) => name).join(", ")}`);

  const untold = table.filter(({ kind, name }) => !TOLD.includes(kind) && !taken.has(name));
  if (untold.length > 0) refuse(`the page has no card for ${untold.map(({ kind, name }) => `${name}, a ${kind}`).join(", ")}`);

  // A pair has the names of its two contacts, or it is the only one and has any.
  const pairs = table.filter(({ kind, name }) => kind === "I2c.device" && !taken.has(name));
  const isFull = ({ name, pins }: Entry): boolean => pairs.length === 1 || name === pins.slice(0, 2).map(nameAt).join("/");
  const odd = pairs.find((pair) => !pairs.some((other) => isFull(other) && String(other.pins) === String(pair.pins)));
  if (odd !== undefined) refuse(`the page has no words for the pair ${odd.name}, whose name is not that of its contacts`);
  const buses = table.filter(({ kind, name }) => kind === "Spi.device" && !taken.has(name));
  if (buses.length > 1) refuse("the page has words for one SPI bus, and the board has more");
  // Behind its wires an entry has the numbers of the chip's controllers.
  const isUnseen = (wires: readonly string[]) => ({ pins }: Entry): boolean => pins.slice(0, wires.length).some((number) => !byNumber.has(number));
  const unseen = [...pairs.filter(isUnseen(PAIR)), ...buses.filter(isUnseen(SPI))];
  if (unseen.length > 0) refuse(`the page has no card for the bus ${unseen.map(({ name }) => name).join(", ")}`);

  // The names of the other entries of these kinds that have something behind them in common: a
  // contact's, a light's, or that of a part of the board whose pin is nobody else's.
  const among = (entry: Entry): string[] => {
    const behind = entry.pins.filter((pin) => !isPlain.has(pin));
    const sharing = table.filter(({ kind, name, pins }) => kind === entry.kind && !(taken.has(name) && isPlain.has(pins[0]!)) && pins.some((pin) => behind.includes(pin)));
    const parts = new Map(sharing.filter(({ name }) => taken.has(name)).map(({ name, pins }) => [pins[0], name]));
    return [...new Set(sharing.map(({ pins }) => pins[0]!))].filter((number) => number !== entry.pins[0])
      .map((number) => byNumber.get(number) ?? lights.find((light) => numberOf(light) === number) ?? parts.get(number) ?? refuse(`nothing is called ${number}`));
  };

  return new Map(pins.map((name) => {
    const number = numberOf(name);
    const lacking = every.filter((kind) => named(kind, name) === undefined);
    if (lacking.length > 0) refuse(`${name} has no ${lacking.join(", ")}, and the page says that every pin has`);
    const inPair = pairs.filter(({ pins }) => pins.slice(0, 2).includes(number));
    const full = inPair.find(isFull);
    const place = full?.pins.indexOf(number) ?? 0;
    const wave = named("Pwm.output", name);
    const isOutput = named("Pin.output", name) !== undefined;
    return [name, {
      also: plain.find((entry) => entry.pins[0] === number && entry.name !== name)?.name,
      isOutput,
      pulls: named("Pin.input", name)?.pulls ?? [],
      // The recorder drives the line to ask a sensor, and then listens.
      hasPulses: isOutput && table.some(({ kind }) => kind === "Pulse.line"),
      isStrip: named("ColorLed.strip", name) !== undefined,
      isAnalog: named("Analog.input", name) !== undefined,
      touch: table.find((entry) => entry.kind === "Touch.pad" && entry.pins[0] === number)?.name,
      pair: full && { name: full.name, is: PAIR[place]!, other: nameAt(full.pins[1 - place]!),
        short: inPair.find((entry) => entry !== full && !entry.name.includes("/"))?.name },
      spi: SPI[buses[0]?.pins.indexOf(number) ?? -1],
      serial: ([["Stream.writer", "sends"], ["Stream.reader", "receives"]] as const).flatMap(([kind, is]) => {
        const end = named(kind, name);
        return end === undefined ? [] : [{ line: end.whole, is, among: among(end) }];
      }),
      wave: wave && among(wave),
    }];
  }));
}
