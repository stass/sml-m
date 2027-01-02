// drawing_microbit: a BBC micro:bit V2, the side with the LEDs, as the text of an SVG, in the
// places of ../face.ts.  It is a sketch: what a hand and an eye need is larger than it is.
//
// Each pin of the board is marked with data-contact once, and each part of the board's own
// with data-part.  A part that has an entry of the board's table and no pin is marked with
// data-entry, and stays away until a program has it.

import { BUTTONS, EDGE, HEIGHT, LEDS, MICROPHONE, OTHER, RINGS, SIDE, SPEAKER, WIDTH } from "../face.ts";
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

const entry = (name: string, part: string, says: string, drawn: string): string =>
  `<g class="away" data-entry="${name}" data-part="${part}" data-says="${says}">${drawn}</g>`;

// Arcs around a place, to its right or to its left, as far from there as each radius says.
const arcs = (left: number, top: number, side: 1 | -1, radii: readonly number[]): string =>
  `<path class="waves" d="${radii.map((r) => `M${left + side * r * 0.64} ${top - r * 0.77}A${r} ${r} 0 0 ${side === 1 ? 1 : 0} ${left + side * r * 0.64} ${top + r * 0.77}`).join("")}"/>`;

function listener(): string {
  const [left, top] = MICROPHONE;
  return entry("MICROPHONE", "microphone", "MICROPHONE, the board's own",
    `${dot("rim", left, top, 11)}${dot("pad", left, top, 4)}${dot("eye", left + 21, top, 4)}${words("silk", left, top + 24, "microphone", 12)}`);
}

function speaker(): string {
  const [left, top] = SPEAKER;
  return entry("SPEAKER", "loudspeaker", "SPEAKER, on the other side of the board",
    `${dot("rim", left, top, 13)}${dot("pad", left, top, 5)}${arcs(left, top, 1, [19, 26])}${arcs(left, top, -1, [19, 26])}${words("silk", left, top + 24, "speaker", 12)}`);
}

// The other board is small, as somewhere else, with a light of its own.
function other(): string {
  const [left, top] = OTHER;
  return entry("RADIO", "other_board", "RADIO, and another board nearby",
    `${box("rim", left - 15, top - 11, 30, 22)}${dot("eye", left, top, 4)}${arcs(left - 14, top, -1, [6, 12, 18])}`);
}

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
    `${times(SIDE, row)}${buttons()}${words("silk name", WIDTH / 2, 192, "BBC micro:bit V2", 13)}${listener()}${speaker()}${other()}${edge(sharing)}</svg>`;
}
