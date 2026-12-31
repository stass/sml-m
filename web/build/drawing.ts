// drawing: a Raspberry Pi Pico on a breadboard with a light, as the text of an SVG.
//
// The unit is a tenth of an inch, which is the pitch of the pins and of the holes.
// (u, v) runs along the Pico from its USB end, and across it from the side of pin 40,
// at v = 5, to the side of pin 1, at v = 12.  The board lies on its side, with the
// USB end to the right.  What is on the Pico itself is in millimeters from the corner
// at its USB end beside pin 1, as its data sheet measures.
//
// Each contact that has a name of a GPIO, and the Pico's own LED, is marked with
// data-contact.  For each there is a wire to the light, of which the page shows one.

type Point = readonly [u: number, v: number];

const SCALE = 10;
const LENGTH = 32;
const TOP = 19.4;
const WIDTH = 33.6;
const HEIGHT = 20.8;

const MM_PER_UNIT = 2.54;
const PICO_END = 0.46;
const PICO_SIDE = 12.63;
const PICO_FAR_SIDE = 4.37;

// The pins from the USB end: 1 to 20, and 40 down to 21 on the other side.
const NEAR = "GP0 GP1 GND GP2 GP3 GP4 GP5 GND GP6 GP7 GP8 GP9 GND GP10 GP11 GP12 GP13 GND GP14 GP15".split(" ");
const FAR = "VBUS VSYS GND EN 3V3 VREF GP28 GND GP27 GP26 RUN GP22 GND GP21 GP20 GP19 GP18 GND GP17 GP16".split(" ");
const IN_FULL: Readonly<Record<string, string>> = { EN: "3V3_EN", "3V3": "3V3(OUT)", VREF: "ADC_VREF" };

const LIGHT: Point = [26.5, 11];
const LIGHT_WIRE: Point = [23, 14];

const rounded = (number: number): number => Number(number.toFixed(2));
const x = (u: number): number => rounded((LENGTH - u) * SCALE);
const y = (v: number): number => rounded((TOP - v) * SCALE);
const at = ([u, v]: Point): string => `${x(u)} ${y(v)}`;
const line = (...points: Point[]): string => `M${points.map(at).join("L")}`;
const times = <T>(count: number, drawn: (index: number) => T): T[] => Array.from({ length: count }, (_, i) => drawn(i));

function box(name: string, [u0, v0]: Point, [u1, v1]: Point): string {
  const [left, right] = [x(Math.max(u0, u1)), x(Math.min(u0, u1))];
  const [top, bottom] = [y(Math.max(v0, v1)), y(Math.min(v0, v1))];
  return `<rect class="${name}" x="${left}" y="${top}" width="${rounded(right - left)}" height="${rounded(bottom - top)}"/>`;
}

const dot = (name: string, [u, v]: Point, radius: number): string =>
  `<circle class="${name}" cx="${x(u)}" cy="${y(v)}" r="${rounded(radius * SCALE)}"/>`;

function words(name: string, point: Point, text: string, size: number, turned = 0): string {
  const [left, top] = at(point).split(" ");
  const turn = turned === 0 ? "" : ` transform="rotate(${turned} ${left} ${top})"`;
  return `<text class="${name}" x="${left}" y="${top}" font-size="${size}"${turn}>${text}</text>`;
}

// The end of a wire: a line of no length, which its round ends make a dot.
const tips = (...points: Point[]): string => `<path class="tip" d="${points.map((point) => `M${at(point)}h0`).join("")}"/>`;
const wire = (...points: Point[]): string =>
  `<path class="wire" d="${line(...points)}"/>${tips(points[0]!, points.at(-1)!)}`;

// A place on the Pico, along millimeters from its USB end and across from its side.
const onPico = (along: number, across: number): Point =>
  [PICO_END + along / MM_PER_UNIT, PICO_SIDE - across / MM_PER_UNIT];
const picoBox = (name: string, along: number, across: number, length: number, width: number): string =>
  box(name, onPico(along - length / 2, across - width / 2), onPico(along + length / 2, across + width / 2));
const picoDot = (name: string, along: number, across: number, radius: number): string =>
  dot(name, onPico(along, across), radius / MM_PER_UNIT);

function breadboard(): string {
  const side = 0.34 * SCALE;
  const hole = (u: number, v: number): string =>
    `M${rounded(x(u) - side / 2)} ${rounded(y(v) - side / 2)}h${side}v${side}h${-side}z`;
  const holes = times(30, (i) => i + 1).flatMap((u) => [
    ...[3, 4, 5, 6, 7, 10, 11, 12, 13, 14].map((v) => hole(u, v)),
    ...(u % 6 === 0 ? [] : [0, 1, 16, 17].map((v) => hole(u, v))),
  ]);
  const rail = (name: string, v: number): string => box(name, [0.8, v], [30.2, v + 0.08]);
  return `<g class="bread">${box("body", [0, -1.2], [31, 18.2])}${box("gap", [0, 8.15], [31, 8.85])}` +
    rail("plus", 17.62) + rail("plus", -0.7) + rail("minus", 15.32) + rail("minus", 1.6) +
    `<path class="holes" d="${holes.join("")}"/></g>`;
}

function pads(): string {
  return times(20, (i) => [[12, PICO_SIDE], [5, PICO_FAR_SIDE]].map(([v, edge]) =>
    box("pad", [i + 0.68, v!], [i + 1.32, edge!]) + dot("pad", [i + 1, v!], 0.32) +
    dot("bore", [i + 1, v!], 0.18)).join("")).join("");
}

function pico(): string {
  const mounts = [[2, 4.8], [2, 16.2], [49, 4.8], [49, 16.2]].map(([along, across]) =>
    picoDot("ring", along!, across!, 1.7) + picoDot("bore", along!, across!, 1.05));
  const debugPads = [8, 10.5, 13].map((across) =>
    picoBox("pad", 50.1, across, 1.8, 1.5) + picoDot("bore", 49.5, across, 0.5));
  const resistors = times(7, (i) => picoBox("part", 20.8, 10.2 + i * 1.05, 1.1, 0.55));
  return `<g class="pico"><path class="cable" d="M${at([-1.6, 8.5])}h900"/>` +
    box("plug", [-1.7, 6.5], [-0.2, 10.5]) + box("pcb", [PICO_END, PICO_FAR_SIDE], [20.54, PICO_SIDE]) +
    pads() + mounts.join("") + picoBox("usb", 2.15, 10.5, 6.9, 8) +
    `<g data-contact="LED" data-says="LED, the Pico's own light">${picoBox("part", 5.4, 4.8, 1.1, 1.7)}` +
    `<g class="glow" opacity="0">${picoBox("red", 5.4, 4.8, 1.1, 1.7)}</g></g>` +
    words("silk", onPico(7.3, 4.8), "LED", 4.6, 90) +
    picoBox("part", 11.9, 6.8, 4.6, 3.5) + picoDot("bore", 11.9, 6.8, 1.3) +
    words("silk", onPico(16.4, 6.8), "BOOTSEL", 4.6, 90) +
    picoBox("chip", 10.6, 13.3, 2.9, 2.5) + picoBox("chip", 10.6, 16.2, 2.6, 1.8) +
    picoBox("part", 7, 13.2, 1.3, 2.2) + picoBox("part", 13.6, 13.2, 1.3, 2.2) +
    picoBox("chip", 20.4, 6.6, 3, 2.2) + picoBox("chip", 25.9, 10.4, 7, 7) + picoDot("part", 23.4, 7.9, 0.45) +
    words("silk", onPico(25.9, 10.4), "RP2040", 5.2) + resistors.join("") +
    picoBox("part", 34.6, 8.1, 2.2, 3.2) + words("silk name", onPico(41.5, 10.5), "Pico", 13) +
    debugPads.join("") + "</g>";
}

// The names along both sides, each over its pin.
function names(): string {
  const side = (list: readonly string[], v: number, low: number, high: number, number: (i: number) => number): string =>
    list.map((name, i) => {
      const contact = /^GP\d+$/.test(name) ? ` data-contact="${name}"` : "";
      return `<g class="pin"${contact} data-says="${IN_FULL[name] ?? name}, pin ${number(i)}">` +
        box("over", [i + 0.52, low], [i + 1.48, high]) + words(name === "GND" ? "ground" : "", [i + 1, v], name, 5, -90) + "</g>";
    }).join("");
  return `<g class="card">${box("strip", [0.5, 12.72], [20.5, 13.52])}${box("strip", [0.5, 3.48], [20.5, 4.28])}` +
    side(NEAR, 13.12, 11.6, 13.52, (i) => i + 1) + side(FAR, 3.88, 3.48, 5.4, (i) => 40 - i) + "</g>";
}

// The light with its resistor and its way to ground, and a wire from each contact.
function light(contact: string): string {
  const wires = [
    ...NEAR.map((name, i) => [name, [i + 1, 14], [i + 1, 14.6], [23, 14.6]] as const),
    ...FAR.map((name, i) => [name, [i + 1, 3], [i + 1, 2.3], [22, 2.3], [22, 14.6], [23, 14.6]] as const),
  ].filter(([name]) => /^GP\d+$/.test(name)).map(([name, ...way]) =>
    `<g data-wire="${name}"${name === contact ? "" : ` class="unused"`}>${wire(...way, LIGHT_WIRE)}</g>`);
  const ray = `<path class="red" d="M-2.6 -14L0 -29L2.6 -14Z"/>`;
  const rays = times(12, (i) => `<g transform="translate(${at(LIGHT)}) rotate(${i * 30})">${ray}</g>`);
  const [left, top] = [x(LIGHT[0]), y(LIGHT[1])];
  return `<g id="light">${wires.join("")}${wire([27, 14], [27, 16])}` +
    `<path class="lead" d="${line([23, 13], [26, 13], [26, 11])}${line([27, 13], [27, 11])}"/>` +
    box("resistor", [23.6, 12.62], [25.4, 13.38]) + box("band", [23.95, 12.62], [24.15, 13.38]) +
    box("band", [24.35, 12.62], [24.55, 13.38]) + box("band red", [24.75, 12.62], [24.95, 13.38]) +
    `${dot("bulb", LIGHT, 1)}<g class="glow" opacity="0">${rays.join("")}${dot("bulb red", LIGHT, 1)}</g>` +
    `<path class="shine" d="M${left - 5} ${rounded(top - 1.5)}A5.5 5.5 0 0 1 ${left - 0.5} ${rounded(top - 5.6)}"/></g>`;
}

// The whole picture, with the light wired to the contact.
export function drawing(contact: string): string {
  const ground = wire([18, 14], [18, 15.3], [17, 15.3], [17, 16]);
  return `<svg viewBox="0 0 ${WIDTH * SCALE} ${HEIGHT * SCALE}" role="img" aria-label="A Raspberry Pi Pico on a breadboard with a light">` +
    `${breadboard()}${pico()}${names()}${ground}${light(contact)}</svg>`;
}

// The contacts that the picture names, in its order.
export const pictured = (svg: string): string[] =>
  [...svg.matchAll(/ data-contact="([^"]*)"/g)].map((match) => match[1]!);
