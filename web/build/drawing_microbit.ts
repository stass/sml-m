// drawing_microbit: a BBC micro:bit V2, the side with the LEDs, as the text of an SVG, in the
// places of ../face.ts.  It is a sketch: what a hand and an eye need is larger than it is.
//
// Each pin of the board is marked with data-contact once, and each part of the board's own
// with data-part.

import { BUTTONS, EDGE, HEIGHT, LEDS, RINGS, SIDE, WIDTH } from "../face.ts";
import type { Sharing } from "./boards.ts";
import { box, dot, times, words } from "./shapes.ts";

const row = (y: number): string =>
  `<g data-contact="ROW${y + 1}" data-part="matrix" data-says="ROW${y + 1}, a row of the 25 LEDs">` +
  box("over", LEDS.left - 4.5, LEDS.top + LEDS.pitch * y - 4.5, LEDS.pitch * SIDE, LEDS.pitch) + times(SIDE, (x) => {
    const [left, top] = [LEDS.left + LEDS.pitch * x, LEDS.top + LEDS.pitch * y];
    return `${box("lamp", left, top, LEDS.size, LEDS.size)}<g class="glow" opacity="0">${box("red", left, top, LEDS.size, LEDS.size)}</g>`;
  }) + "</g>";

const buttons = (): string => Object.entries(BUTTONS).map(([name, [left, top]]) =>
  `<g data-contact="${name}" data-part="button" data-says="${name}, a button of the board">${box("body", left - 28, top - 28, 56, 56)}` +
  `${dot("cap", left, top, 21)}${words("silk letter", left, top - 45, name, 22)}</g>`).join("");

const [SMALL, WIDE, GAP] = [8.4, 26, 1];

// A contact whose pin is a button's too is marked at the button.
function edge(sharing: Sharing): string {
  let left = (WIDTH - EDGE.reduce((sum, _, i) => sum + (i in RINGS ? WIDE : SMALL) + GAP, -GAP)) / 2;
  return EDGE.map((name, i) => {
    const width = i in RINGS ? WIDE : SMALL;
    const middle = left + width / 2;
    left += width + GAP;
    const others = sharing(name);
    const button = others.find((other) => other in BUTTONS);
    const column = others.find((other) => other.startsWith("COL"));
    const [contact, says] = !/^P\d/.test(name) ? ["", `${name}, ${name === "GND" ? "ground" : "the supply"}`]
      : button !== undefined ? ["", `${name}, the same pin as the button ${button}`]
      : [` data-contact="${name}"`, column !== undefined ? `${name}, and ${column}, a column of the LEDs` : `${name}, a contact of the edge`];
    const drawn = i in RINGS ? `${dot("bore", middle, 229, 8)}${words("", middle, 247, RINGS[i]!, 9)}`
      : `<text x="${middle}" y="235" font-size="5.4" transform="rotate(-90 ${middle} 235)">${name}</text>`;
    return `<g class="finger"${contact} data-says="${says}">${box("pad", middle - width / 2, 214, width, HEIGHT - 214)}${drawn}</g>`;
  }).join("");
}

export function drawingMicrobit(_: readonly string[], sharing: Sharing): string {
  return `<svg class="face" viewBox="0 0 ${WIDTH} ${HEIGHT}" role="img" aria-label="A BBC micro:bit V2">` +
    `${box("usb", 154, 0, 28, 14)}<rect class="pcb" x="1" y="7" width="${WIDTH - 2}" height="${HEIGHT - 27}" rx="13"/>${box("pcb", 1, HEIGHT - 60, WIDTH - 2, 60)}` +
    `${times(SIDE, row)}${buttons()}${words("silk name", WIDTH / 2, 192, "BBC micro:bit V2", 13)}${edge(sharing)}</svg>`;
}
