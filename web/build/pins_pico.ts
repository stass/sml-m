// pins_pico: the contacts at the edge of a Raspberry Pi Pico, of a Pico W and of a Pico 2,
// and each board's two pictures, from above and turned over, both with the USB socket at the
// top.
//
// The places are those of the drawn board (../wiring.ts), and the maker's pinout is one for
// the Pico and the Pico 2 (RP-008301-DS-1).  What the contacts are that are no pin of the
// chip is from the three data sheets, which agree (RP-008307-DS-3, 2.1 and 4.5; the Pico W's
// release 8, 2.1; the Pico 2's RP-008299-DS-3, 3.1 and 5.5), and the printed names and their
// places from the photographs there.

import { FAR, NEAR } from "../wiring.ts";
import { CENTERED, COLORS, DRAWN, ENDING, PRESSED, box, kindOf, labels, spiWord, words } from "./pinned.ts";
import type { AllFacts, Contact, Edge, Facts, PageTable } from "./pins.ts";

// A hole at the edge: its number on the board, its side, and its row from the top, from 0 on.
type Hole = Contact & { readonly number: number; readonly side: "left" | "right"; readonly row: number };

// By the names that the drawn board has for them.
const OTHERS: Readonly<Record<string, { readonly printed?: string; readonly is: NonNullable<Contact["is"]> }>> = {
  GND: { is: { kind: "ground", says: "Ground. Each part needs a way to one of these" } },
  VBUS: { is: { kind: "supply", word: "5 V", says: "5 V from the USB cable. It feeds a small servo or a short strip. Never join it to a GP pin" } },
  VSYS: { is: { kind: "supply", word: "supply", says: "What the board runs from. A battery of 1.8 to 5.5 V can feed the board here while no USB cable is in it" } },
  EN: { printed: "3V3_EN", is: { kind: "control", says: "Not a supply: joined to GND it turns the board off. Leave it free" } },
  "3V3": { is: { kind: "supply", word: "3.3 V", says: "3.3 V out, for sensors, screens and knobs: less than 300 mA for all of them together" } },
  VREF: { printed: "ADC_VREF", is: { kind: "control", says: "What a voltage at GP26, GP27 and GP28 is measured against. Leave it free" } },
  RUN: { is: { kind: "control", word: "reset", says: "Joined to GND for a moment it starts the board again. Otherwise leave it free" } },
};
const ANALOG_GROUND = { printed: "AGND", is: { kind: "ground", says: "Ground too, the best one for a knob at GP26, GP27 or GP28" } } as const;
const ANALOG_GROUND_PIN = 33;

const ROWS = 20;
const ORDINALS = ["first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth"];
function placeOf(side: string, row: number): string {
  const [count, end] = row < ROWS / 2 ? [row, "top"] : [ROWS - 1 - row, "bottom"];
  return `${side} side, ${ORDINALS[count]} from the ${end}`;
}

function contact(side: Hole["side"], name: string, row: number): Hole {
  const number = side === "left" ? row + 1 : 2 * ROWS - row;
  const other = number === ANALOG_GROUND_PIN ? ANALOG_GROUND : OTHERS[name];
  const printed = other?.printed ?? name;
  // Ground alone is there more than once.
  const id = `${printed.toLowerCase().replaceAll("_", "-")}${printed === "GND" ? `-${number}` : ""}`;
  return { number, side, row, printed, id, spoken: `${printed}, pin ${number}`, place: `Pin ${number}: ${placeOf(side, row)}${other === undefined ? ". It takes 3.3 V at the most" : ""}`,
    ...(other === undefined ? { pin: name } : { is: other.is }) };
}

const contacts: readonly Hole[] =
  [...NEAR.map((name, row) => contact("left", name, row)), ...FAR.map((name, row) => contact("right", name, row)).reverse()];

const WIDTH = 360;
const HEIGHT = 568;
const PITCH = 26;
const MIDDLE = WIDTH / 2;
const yOf = (row: number): number => 44 + PITCH * row;

// A hole's ring: that of a ground has corners, as on the board.
const hole = (x: number, { row, is }: Hole): string =>
  (is?.kind === "ground" ? box(x - 7, yOf(row) - 7, 14, 14, `fill="${COLORS.sun}"`) : `<circle cx="${x}" cy="${yOf(row)}" r="7" fill="${COLORS.sun}"/>`) +
  `<circle cx="${x}" cy="${yOf(row)}" r="3.2" fill="${COLORS.ink}"/>`;

const board = (half: number): string =>
  box(MIDDLE - half, 24, 2 * half, 532, `rx="5" fill="${COLORS.ink}"`) +
  box(MIDDLE - 30, 5, 60, 41, `fill="${COLORS.pale}" stroke="${COLORS.ink}" stroke-width="2"`) +
  words(MIDDLE, 20, "USB", 11, COLORS.ink, CENTERED);

// What is different about a pin of the chip, in a word or two.
const wordsOf = (facts: Facts): string[] => [
  facts.also, facts.pair?.short && facts.pair.is, spiWord(facts), ...facts.serial.map(({ is }) => ({ sends: "TX", receives: "RX" })[is]),
].filter((word) => word !== undefined);

// What the picture puts around what it draws of a contact.
type Around = (contact: Hole, drawn: string) => string;

// What is the board's own among those of this shape: its page, its name, the one printed on
// it with the size that the drawing has room for, its chip and its tables.
type Model = Pick<Edge, "page" | "name" | "tables"> & { readonly printed: string; readonly size: number; readonly chip: string };

// From above: each contact with its number on the board, and beside the board its name and
// what is different about it.
function above(model: Model, facts: AllFacts, around: Around): string {
  const row = (contact: Hole): string => {
    const { number, side, printed, pin, is } = contact;
    const y = yOf(contact.row);
    const outward = side === "left" ? -1 : 1;
    const more = pin === undefined ? [is!.word].filter((word) => word !== undefined) : wordsOf(facts.get(pin)!);
    return around(contact, box(side === "left" ? 0 : MIDDLE + 50, y - PITCH / 2, MIDDLE - 50, PITCH, PRESSED) +
      hole(MIDDLE + outward * 61, contact) +
      words(MIDDLE + outward * 49, y + 4, String(number), 11, COLORS.sun, side === "left" ? "" : ENDING) +
      labels(MIDDLE + outward * 76, y, side, printed, kindOf(contact), more));
  };
  return board(72) + box(MIDDLE - 24, 62, 7, 11, `fill="${COLORS.red}"`) + words(MIDDLE - 12, 72, "LED", 9, COLORS.sun) +
    box(MIDDLE - 24, 96, 22, 26, DRAWN) + `<circle cx="${MIDDLE - 13}" cy="109" r="7" fill="${COLORS.sun}"/>` + words(MIDDLE - 24, 135, "BOOTSEL", 9, COLORS.sun) +
    box(MIDDLE - 24, 236, 48, 48, DRAWN) + words(MIDDLE, 263, model.chip, 9, COLORS.sun, CENTERED) +
    words(MIDDLE, 430, model.printed, model.size, COLORS.sun, CENTERED) + contacts.map(row).join("");
}

// Turned over: the numbers beside the board, and on it the names where they are printed.
// The first three and the last three of a side are printed nearer to one another than their
// holes are, so a line leads from each to its own.
function below(facts: AllFacts): string {
  const PRINTED = [1.25, 1.77, 2.28];
  const printedAt = (row: number): number => PRINTED[row] ?? (PRINTED[19 - row] === undefined ? row : 19 - PRINTED[19 - row]!);
  const row = (contact: Hole): string => {
    const inward = contact.side === "left" ? -1 : 1;
    const x = MIDDLE - inward * 88;
    const y = yOf(printedAt(contact.row));
    const side = contact.side === "left" ? ENDING : "";
    return hole(x, contact) +
      (y === yOf(contact.row) ? "" : `<path d="M${x + inward * 9} ${yOf(contact.row)}L${x + inward * 21} ${y}" stroke="${COLORS.sun}" stroke-width="1.2"/>`) +
      words(x + inward * 23, y + 4, [contact.printed, facts.get(contact.pin!)?.also].filter((name) => name !== undefined).join("_"), 11, COLORS.sun, side) +
      words(x - inward * 18, yOf(contact.row) + 4, String(contact.number), 11, COLORS.ink, side === "" ? ENDING : "");
  };
  return board(100) + contacts.map(row).join("");
}

// The two tables of the page, a side of the board each.
function markdown(facts: AllFacts): PageTable[] {
  const code = (names: readonly string[]): string => names.map((name) => `\`${name}\``).join(", ");
  const row = ({ number, printed, pin, is }: Hole): string[] => {
    if (pin === undefined) return [String(number), `**${printed}**`, is!.says, "", ""];
    const { also, isAnalog, pair, spi, serial, wave } = facts.get(pin)!;
    const more = [isAnalog && "reads a voltage", also && `also called \`${also}\``, spi && `SPI, ${spi}`,
      ...serial.map(({ line, is }) => `serial line ${line}, ${is}`)].filter((word) => word);
    return [String(number), `**${printed}**`, more.join("; "), pair ? `${pair.is}, with \`${pair.other}\`` : "", code(wave!)];
  };
  return (["left", "right"] as const).map((side) => ({
    heading: `### The ${side} side, from the top`,
    head: ["Pin", "Name", "What it has of its own", "On I2C", "Shares its wave with"],
    rows: contacts.filter((contact) => contact.side === side).sort((one, other) => one.row - other.row).map(row),
  }));
}

const edgeOf = (model: Model): Edge<Hole> => ({
  page: model.page, name: model.name, tables: model.tables, contacts, lights: ["LED"],
  every: ["Pin.output", "Pin.input", "Pwm.output", "ColorLed.strip"], select: "GP17", markdown,
  width: WIDTH, height: HEIGHT, above: (facts, around) => above(model, facts, around), below,
  // Where the contact is in the picture from above: across, down, and how wide and high.
  spot: ({ side, row }) => [side === "left" ? 2 : MIDDLE + 53, yOf(row) - PITCH / 2 + 1, MIDDLE - 55, PITCH - 2],
});

export const pico = edgeOf({ page: "docs/pico.md", name: "Raspberry Pi Pico", printed: "Pico", size: 26, chip: "RP2040", tables: ["pico", "pico_w"] });
export const pico2 = edgeOf({ page: "docs/pico2.md", name: "Raspberry Pi Pico 2", printed: "Pico 2", size: 21, chip: "RP2350", tables: ["pico2"] });
