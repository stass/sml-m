// drawing_interstate75w: a Pimoroni Interstate 75 W with a panel of 64 by 32 color LEDs on
// its socket, as the text of the page, in the places of ../wall.ts.  The panel is a canvas,
// which the page paints.  The board is a sketch: what it has for a program is there, and
// not where the maker has put it.
//
// Each contact is marked with data-contact, and each part of the board's own with data-part.

import { BOARD_HEIGHT, BUTTONS, WIDTH } from "../wall.ts";

const box = (name: string, left: number, top: number, width: number, height: number): string =>
  `<rect class="${name}" x="${left}" y="${top}" width="${width}" height="${height}"/>`;
const dot = (name: string, left: number, top: number, radius: number): string =>
  `<circle class="${name}" cx="${left}" cy="${top}" r="${radius}"/>`;
const words = (name: string, left: number, top: number, text: string, size: number): string =>
  `<text class="${name}" x="${left}" y="${top}" font-size="${size}">${text}</text>`;
const times = (count: number, drawn: (index: number) => string): string =>
  Array.from({ length: count }, (_, i) => drawn(i)).join("");

// The socket with the ribbon to the panel above, a line for each of its sixteen.
function socket(): string {
  return '<g data-contact="HUB75" data-part="panel" data-says="HUB75, the socket for a panel">' +
    box("ribbon", 128, -1, 80, 27) + `<path class="lines" d="${times(15, (i) => `M${133 + 5 * i} -1v27`)}"/>` +
    box("pad", 124, 22, 88, 15) + times(16, (i) => box("bore", 131 + 10 * (i % 8), 24.5 + 6 * Math.floor(i / 8), 3.4, 3.4)) +
    words("silk", 226, 30, "HUB75", 6) + "</g>";
}

const line = (name: string, top: number, says: string): string =>
  `<g class="silk" data-contact="${name}" data-says="${name}, ${says} of the connector">${box("over", 72, top - 5, 32, 10)}` +
  `${words("silk", 97, top, name, 6)}${box("pad", 77, top - 1.4, 9, 2.8)}</g>`;

function buttons(): string {
  return Object.entries(BUTTONS).map(([name, [left, top]]) =>
    `<g data-contact="${name}" data-part="button" data-says="${name}, a button of the board">${dot("body", left, top, 7)}${dot("cap", left, top, 5)}` +
    `${words("silk", left + (name === "BOOT" ? 16 : 11), top, name, 6)}</g>`).join("");
}

export function drawingInterstate75w(): string {
  return '<div class="wall" data-part="panel"><canvas role="img" aria-label="A panel of 64 by 32 color LEDs"></canvas></div>' +
    `<svg viewBox="0 0 ${WIDTH} ${BOARD_HEIGHT}" role="img" aria-label="An Interstate 75 W, which the panel is plugged into">` +
    `<path class="cable" d="M286 57h900"/>${box("plug", 274, 47, 18, 20)}${box("pcb", 70, 14, 196, 81)}${socket()}` +
    `${box("usb", 252, 43, 24, 28)}${box("usb", 62, 44, 14, 26)}${line("SDA", 51, "the data")}${line("SCL", 63, "the clock")}` +
    `${box("chip", 116, 44, 22, 20)}${words("silk", 127, 54, "RP2350", 5.2)}${words("silk name", 195, 54, "Interstate 75 W", 13)}` +
    `${buttons()}<g data-contact="LED" data-says="LED, the board's own color light">${box("pad", 200, 76, 10, 10)}` +
    `<circle class="lens" cx="205" cy="81" r="3.6" fill="#000"/>${words("silk", 219, 81, "LED", 6)}</g></svg>`;
}
