// microbit: the picture of the BBC micro:bit V2 in the page, whose 25 LEDs and two buttons
// are the board's own.

import { contacts } from "./contacts.ts";
import { BUTTONS, HEIGHT, REACH, SIDE, WIDTH } from "./face.ts";
import { madeOwnParts } from "./own_parts.ts";
import { encoded, type Over, type Picture } from "./picture.ts";

export function madeMicrobit(root: Element, over: Over): Picture {
  const lights = [...root.querySelectorAll("svg .glow")];
  const light = (lightOf: (led: number) => number): void =>
    lights.forEach((each, led) => each.setAttribute("opacity", String(Number(encoded(lightOf(led)).toFixed(3)))));
  // A row of the LEDs has a pin of its own, and a column that of a contact.
  const pins = ["ROW", "COL"].flatMap((line) => Array.from({ length: SIDE }, (_, i) => contacts.microbit[`${line}${i + 1}`]![0]!));

  return madeOwnParts(root, contacts.microbit, over, {
    width: WIDTH, height: HEIGHT, buttons: BUTTONS, reach: REACH,
    others: Object.fromEntries(pins.map((pin) => [pin, "matrix"])),
    show(part, reading) {
      if (part === "matrix" && typeof reading !== "number") light((led) => reading[3 * led]! / 255);
    },
    quiet: () => light(() => 0),
  });
}
