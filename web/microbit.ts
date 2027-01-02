// microbit: the picture of the BBC micro:bit V2 in the page, whose 25 LEDs, two buttons,
// microphone and speaker are the board's own, and with it the other board on its air.

import { contacts } from "./contacts.ts";
import { BUTTONS, HEIGHT, REACH, SIDE, WIDTH } from "./face.ts";
import { madeOwnParts } from "./own_parts.ts";
import { otherByCode } from "./page_tables.ts";
import { encoded, type Over, type Picture } from "./picture.ts";

export function madeMicrobit(root: Element, over: Over): Picture {
  const lights = [...root.querySelectorAll("svg .glow")];
  const light = (lightOf: (led: number) => number): void =>
    lights.forEach((each, led) => each.setAttribute("opacity", String(Number(encoded(lightOf(led)).toFixed(3)))));
  // A row of the LEDs has a pin of its own, and a column that of a contact.
  const pins = ["ROW", "COL"].flatMap((line) => Array.from({ length: SIDE }, (_, i) => contacts.microbit[`${line}${i + 1}`]![0]!));

  // The parts that the picture shows by a class of theirs.
  const entry = (name: string): Element => root.querySelector(`svg [data-entry="${name}"]`)!;
  const listen = (listens: boolean): void => void entry("MICROPHONE").classList.toggle("listens", listens);
  const play = (plays: boolean): void => void entry("SPEAKER").classList.toggle("plays", plays);
  function talk(code: number): void {
    for (const does of ["hears", "speaks"] as const) entry("RADIO").classList.toggle(does, otherByCode[code] === does);
  }

  return madeOwnParts(root, contacts.microbit, over, {
    width: WIDTH, height: HEIGHT, buttons: BUTTONS, reach: REACH,
    others: { ...Object.fromEntries(pins.map((pin) => [pin, "matrix"] as const)), MICROPHONE: "microphone", SPEAKER: "loudspeaker", RADIO: "other_board" },
    show(part, reading) {
      if (part === "microphone") return listen(reading === 1);
      if (part === "other_board") return talk(Number(reading));
      if (typeof reading === "number") return;
      if (part === "loudspeaker") play(reading.length > 0);
      if (part === "matrix") light((led) => reading[3 * led]! / 255);
    },
    quiet() {
      light(() => 0);
      listen(false);
      play(false);
      talk(0);
    },
  });
}
