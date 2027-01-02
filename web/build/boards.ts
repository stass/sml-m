// boards: the boards that the page draws.  Of each the lists of its contacts in C, which its
// own table is made from too, and its picture.

import { drawingInterstate75w } from "./drawing_interstate75w.ts";
import { drawingMicrobit } from "./drawing_microbit.ts";
import { drawingPico } from "./drawing_pico.ts";

// The other names that the board has for the pin of this one.
export type Sharing = (name: string) => readonly string[];

export type DrawnBoard = {
  // As spec/page has it.
  readonly name: "pico" | "interstate75w" | "microbit";
  readonly header: string;
  // The lists of names with a pin each, and those of names with two pins in a row.
  readonly contacts: readonly string[];
  readonly pairs: readonly string[];
  // The text of the picture, as it is before the page has a program: where the board has
  // parts to wire, with those of its first example, whose devices are on these contacts.
  picture(contacts: readonly string[], sharing: Sharing): string;
};

export const boards: readonly DrawnBoard[] = [
  {
    name: "pico", header: "runtime/ports/rp2/pico_contacts.h",
    contacts: ["SMLM_PICO_CONTACTS", "SMLM_PICO_LED"], pairs: ["SMLM_PICO_I2C"],
    // A light alone.
    picture: ([light]) => drawingPico(light!),
  },
  {
    name: "interstate75w", header: "runtime/ports/rp2/rp2350/interstate75w_contacts.h",
    contacts: ["CONNECTOR", "BUTTONS", "BOOT", "LED", "PANEL"].map((list) => `SMLM_INTERSTATE75W_${list}`), pairs: [],
    picture: drawingInterstate75w,
  },
  {
    name: "microbit", header: "runtime/ports/zephyr/microbit/microbit_contacts.h",
    contacts: ["CONTACTS", "HELD_HIGH", "LIGHT_ROW", "LED_ROWS", "LED_COLUMNS", "BUTTONS"].map((list) => `SMLM_MICROBIT_${list}`), pairs: [],
    picture: drawingMicrobit,
  },
];

// The contacts that the picture names, in its order.
export const pictured = (svg: string): string[] =>
  [...svg.matchAll(/ data-contact="([^"]*)"/g)].map((match) => match[1]!);

// The entries of the board's table that the picture shows and that have no contact.
export const entriesIn = (svg: string): string[] =>
  [...svg.matchAll(/ data-entry="([^"]*)"/g)].map((match) => match[1]!);
