// own_parts: the picture of a board to which nothing is wired in the page: what it has is its
// own, each part on its contacts.  A device on another contact has no part.

import type { Contacts } from "./contacts.ts";
import type { Change, Part, Placed } from "./page_tables.ts";
import { layOver, type Over, type Picture } from "./picture.ts";
import { madePointing, pinsOf } from "./pointing.ts";

// Where the board's own parts lie, in the units of the whole picture, from its top left.
export type OwnParts = {
  readonly width: number;
  readonly height: number;
  // The middle of each button, by its name in the picture, and how far from there a hand can
  // take hold of it.
  readonly buttons: Readonly<Record<string, readonly [left: number, top: number]>>;
  readonly reach: number;
  // What else the board has on each contact, or as an entry of its table with no contact that a
  // hand could reach.  The picture shows one of the second kind, which it marks with data-entry,
  // only to a program that has it.
  readonly others: Readonly<Record<string, Part>>;
  show(part: Part, reading: Change["reading"]): void;
  // The parts show nothing.
  quiet(): void;
};

export function madeOwnParts(root: Element, contacts: Contacts, over: Over, own: OwnParts): Picture {
  const pointing = madePointing(root, contacts);
  const at = (place: string): Element => root.querySelector(`svg [data-contact="${place}"]`) ?? root.querySelector(`svg [data-entry="${place}"]`)!;
  const partAt = (contact: string): Part | undefined => (Object.hasOwn(own.buttons, contact) ? "button" : own.others[contact]);
  let parts: readonly (Part | undefined)[] = [];
  // The buttons that a hand has, by their names in the picture.
  let buttons: readonly string[] = [];

  function layButtons(): void {
    for (const contact of Object.keys(own.buttons)) at(contact).setAttribute("data-hand", String(buttons.indexOf(contact)));
    over.potentiometer.hidden = true;
    over.buttons.forEach((each, i) => {
      const contact = buttons[i];
      each.hidden = contact === undefined;
      if (contact === undefined) return;
      const [left, top] = own.buttons[contact]!;
      layOver(each, [left - own.reach, top - own.reach, 2 * own.reach, 2 * own.reach], [0, 0, own.width, own.height]);
    });
  }

  return {
    ...pointing,
    place(bench: readonly Placed[]) {
      const pins = bench.map((placed) => pinsOf(contacts, placed)[0] ?? placed.contacts[0] ?? "");
      const isOwn = bench.map(({ part }, device) => partAt(pins[device]!) === part);
      // As many as a hand can have, by the order in which the program names them.
      const pressed = bench.flatMap(({ part }, device) => (part === "button" && isOwn[device] ? [device] : [])).slice(0, over.buttons.length);
      const stands = bench.map(({ part }, device) => isOwn[device]! && (part !== "button" || pressed.includes(device)));
      parts = bench.map(({ part }, device) => (stands[device] ? part : undefined));
      buttons = pressed.map((device) => pins[device]!);
      pointing.lay(bench, stands.map((stand, device) => (stand ? at(pins[device]!) : undefined)));
      layButtons();
      for (const entry of root.querySelectorAll("svg [data-entry]")) entry.classList.toggle("away", !pins.includes(entry.getAttribute("data-entry")!));
      own.quiet();
      return stands;
    },
    show(device, reading) {
      const part = parts[device];
      if (part !== undefined) own.show(part, reading);
    },
    darken: own.quiet,
    press(button, down) {
      const contact = buttons[button];
      if (contact !== undefined) at(contact).classList.toggle("down", down);
    },
    turn() {},
  };
}
