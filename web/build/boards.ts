// boards: the boards that the page draws, the first one the page's first.  Of each the lists
// of its contacts in C, which its own table is made from too, and its picture.

import { drawing } from "./drawing.ts";
import { drawingInterstate75w } from "./drawing_interstate75w.ts";

export type DrawnBoard = {
  // As spec/page has it.
  readonly name: "pico" | "interstate75w";
  readonly header: string;
  // The lists of names with a pin each, and those of names with two pins in a row.
  readonly contacts: readonly string[];
  readonly pairs: readonly string[];
  // The text of the picture, as it is before the page has a program: with a light on the
  // contact, where the board has parts to wire.
  picture(contact: string): string;
};

export const boards: readonly DrawnBoard[] = [
  {
    name: "pico", header: "runtime/ports/rp2/pico_contacts.h",
    contacts: ["SMLM_PICO_CONTACTS", "SMLM_PICO_LED"], pairs: ["SMLM_PICO_I2C"], picture: drawing,
  },
  {
    name: "interstate75w", header: "runtime/ports/rp2/rp2350/interstate75w_contacts.h",
    contacts: ["CONNECTOR", "BUTTONS", "BOOT", "LED", "PANEL"].map((list) => `SMLM_INTERSTATE75W_${list}`), pairs: [],
    picture: drawingInterstate75w,
  },
];
