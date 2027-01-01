// pins: what each contact at a board's edge can do, from the board's own table in C.
//
// The table comes as the text that runtime/test/board_entries.c prints: of each entry its
// kind, its name, the pins that it occupies and the whole that it is a part of.  Nothing
// here knows a chip.  A pin that no plain output has is something behind the contacts, such
// as the counter of a wave, and entries that have it in common are one at a time.  A table
// with what the page has no words for is refused.

import { refuse } from "./refusal.ts";

type Entry = { readonly kind: string; readonly name: string; readonly pins: readonly number[]; readonly whole: number };
export type Table = readonly Entry[];

export type Contact = {
  readonly number: number;
  readonly side: "left" | "right";
  // From the end at the top, from 0 on.
  readonly row: number;
  // As the board has it printed beside the contact.
  readonly printed: string;
  // The name in a project file, where it is a pin of the chip.
  readonly pin?: string;
  // What it is where it is none: for the drawing, in a word if there is room, and in full.
  readonly is?: { readonly kind: "supply" | "ground" | "control"; readonly word?: string; readonly says: string };
};

export type Facts = {
  // Another name that a project file may have for it.
  readonly also: string | undefined;
  readonly isAnalog: boolean;
  // The name of its pair, what it is there, the contact beside it, and the short name of
  // the pair that has one.
  readonly pair: { readonly name: string; readonly is: string; readonly other: string; readonly short: string | undefined } | undefined;
  readonly spi: string | undefined;
  // Which serial line, by its number from 1 on, what the contact does there, and the others
  // that do the same there, of which a program has one.
  readonly serial: { readonly line: number; readonly is: "sends" | "receives"; readonly among: readonly string[] } | undefined;
  // The others that have no wave while this one has: contacts, and lights of the board.
  readonly wave: readonly string[];
};

export type Edge = {
  // The page of docs/ that it is for, and what the board is called.
  readonly page: string;
  readonly name: string;
  // The tables of the boards that the page is of, which are alike but for the lights.
  readonly tables: readonly string[];
  readonly contacts: readonly Contact[];
  // The outputs that are at no contact.
  readonly lights: readonly string[];
  // The pictures, without the element around them: from above, with what the caller puts
  // around each contact, and turned over.
  readonly width: number;
  readonly height: number;
  above(facts: ReadonlyMap<string, Facts>, around: (contact: Contact, drawn: string) => string): string;
  below(facts: ReadonlyMap<string, Facts>): string;
  // Where a contact is in the picture from above: across, down, and how wide and high.
  spot(contact: Contact): readonly [number, number, number, number];
};

const PAIR = ["SDA", "SCL"];
const SPI = ["clock", "data out", "data in"];
// What the page says of every pin at once.
const EVERY = ["Pin.output", "Pin.input", "Pwm.output", "ColorLed.strip"];

export function tableOf(text: string): Table {
  return text.split("\n").slice(0, -1).map((line) => {
    const [kind, name, pins, whole] = line.split("\t");
    if (whole === undefined) refuse(`a board's table has a line of another form: ${line}`);
    return { kind: kind!, name: name!, pins: pins!.split(" ").filter((pin) => pin !== "").map(Number), whole: Number(whole) };
  });
}

// Of each contact that is a pin of the chip, by its name, what the table has for it.
export function factsOf(table: Table, contacts: readonly Contact[], lights: readonly string[]): ReadonlyMap<string, Facts> {
  const named = (kind: string, name: string): Entry | undefined => table.find((entry) => entry.kind === kind && entry.name === name);
  const outputs = table.filter(({ kind }) => kind === "Pin.output");
  const isContact = new Set(outputs.flatMap(({ pins }) => pins));
  const pins = contacts.flatMap(({ pin }) => pin ?? []);
  const numberOf = (name: string): number => named("Pin.output", name)?.pins[0] ?? refuse(`the board's table has no output ${name}`);
  const byNumber = new Map(pins.map((name) => [numberOf(name), name]));
  const nameAt = (number: number): string => byNumber.get(number) ?? refuse(`the page has no contact for the board's pin ${number}`);
  const unshown = outputs.filter(({ name, pins: [number] }) => !byNumber.has(number!) && !lights.includes(name));
  if (unshown.length > 0) refuse(`the page lacks contacts of the board: ${unshown.map(({ name }) => name).join(", ")}`);

  const pairs = table.filter(({ kind }) => kind === "I2c.device");
  const isFull = ({ name, pins }: Entry): boolean => name === pins.slice(0, 2).map(nameAt).join("/");
  const odd = pairs.find((pair) => !pairs.some((other) => isFull(other) && String(other.pins) === String(pair.pins)));
  if (odd !== undefined) refuse(`the page has no words for the pair ${odd.name}, whose name is not that of its contacts`);
  const buses = table.filter(({ kind }) => kind === "Spi.device");
  if (buses.length > 1) refuse("the page has words for one SPI bus, and the board has more");
  const both = pins.find((name) => named("Stream.writer", name) && named("Stream.reader", name));
  if (both !== undefined) refuse(`the page has no words for ${both}, which both sends and receives`);

  // The names of the other entries of these kinds that have something behind them in common.
  const among = (entry: Entry): string[] => {
    const behind = entry.pins.filter((pin) => !isContact.has(pin));
    const numbers = table.filter(({ kind, pins }) => kind === entry.kind && pins.some((pin) => behind.includes(pin)))
      .map(({ pins }) => pins[0]!);
    return [...new Set(numbers)].filter((number) => number !== entry.pins[0])
      .map((number) => byNumber.get(number) ?? lights.find((light) => numberOf(light) === number) ?? refuse(`nothing is called ${number}`));
  };

  return new Map(pins.map((name) => {
    const number = numberOf(name);
    const lacking = EVERY.filter((kind) => named(kind, name) === undefined);
    if (lacking.length > 0) refuse(`${name} has no ${lacking.join(", ")}, and the page says that every pin has`);
    const inPair = pairs.filter(({ pins }) => pins.slice(0, 2).includes(number));
    const full = inPair.find(isFull);
    const place = full?.pins.indexOf(number) ?? 0;
    const spi = buses[0]?.pins.indexOf(number) ?? -1;
    const writer = named("Stream.writer", name);
    const serial = writer ?? named("Stream.reader", name);
    return [name, {
      also: outputs.find((entry) => entry.pins[0] === number && entry.name !== name)?.name,
      isAnalog: named("Analog.input", name) !== undefined,
      pair: full && { name: full.name, is: PAIR[place]!, other: nameAt(full.pins[1 - place]!),
        short: inPair.find(({ name }) => !name.includes("/"))?.name },
      spi: SPI[spi],
      serial: serial && { line: serial.whole, is: writer === undefined ? "receives" : "sends", among: among(serial) },
      wave: among(named("Pwm.output", name)!),
    }];
  }));
}
