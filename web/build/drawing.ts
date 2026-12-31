// drawing: a Raspberry Pi Pico on a breadboard with the parts of the examples, as the
// text of an SVG, in the places of ../wiring.ts.  What is on the Pico itself is in
// millimeters from the corner at its USB end beside pin 1, as its data sheet measures.
//
// Each contact that has a name of a GPIO, and the Pico's own LED, is marked with
// data-contact, and each part with data-part.  The page shows the parts that are on its
// bench, and leads the wires with the class signal from each to its contacts.

import {
  at, BUTTON, canStand, FAR, GLASS, HALF_TURN, HEIGHT, KNOB, LED_PITCH, line, NEAR, places, SCALE, tips, waysTo, WIDTH,
  x, y,
  type Placeable, type Point,
} from "../wiring.ts";

const MM_PER_UNIT = 2.54;
const PICO_END = 0.46;
const PICO_SIDE = 12.63;
const PICO_FAR_SIDE = 4.37;

const IN_FULL: Readonly<Record<string, string>> = { EN: "3V3_EN", "3V3": "3V3(OUT)", VREF: "ADC_VREF" };

const LIGHT: Point = [26.5, 11];
const BUZZER: Point = [24.5, 5.7];

const rounded = (number: number): number => Number(number.toFixed(2));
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

const lead = (...points: Point[]): string => `<path class="lead" d="${line(points)}"/>`;
const wire = (points: readonly Point[], kind = ""): string =>
  `<path class="wire${kind}" d="${line(points)}"/><path class="tip${kind}" d="${tips(points)}"/>`;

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

// So many of the same around the point, the first and each step in degrees from the top.
const around = (point: Point, count: number, first: number, step: number, drawn: string): string =>
  times(count, (i) => `<g transform="translate(${at(point)}) rotate(${first + i * step})">${drawn}</g>`).join("");

// The light with its resistor and its way to ground.
function light(): string {
  const [left, top] = [x(LIGHT[0]), y(LIGHT[1])];
  return wire([[27, 14], [27, 16]]) + lead([23, 13], [26, 13], [26, 11]) + lead([27, 13], [27, 11]) +
    box("resistor", [23.6, 12.62], [25.4, 13.38]) + box("band", [23.95, 12.62], [24.15, 13.38]) +
    box("band", [24.35, 12.62], [24.55, 13.38]) + box("band red", [24.75, 12.62], [24.95, 13.38]) +
    `${dot("bulb", LIGHT, 1)}<g class="glow" opacity="0">` +
    around(LIGHT, 12, 0, 30, `<path class="red" d="M-2.6 -14L0 -29L2.6 -14Z"/>`) + `${dot("bulb red", LIGHT, 1)}</g>` +
    `<path class="shine" d="M${left - 5} ${rounded(top - 1.5)}A5.5 5.5 0 0 1 ${left - 0.5} ${rounded(top - 5.6)}"/>`;
}

// The button over the gap, with a way to ground from the leg across.
function button(): string {
  const [u, v] = BUTTON;
  return wire([[30, 14], [30, 15.3], [29, 15.3], [29, 16]]) + lead([28, 10], [28, 7]) + lead([30, 10], [30, 7]) +
    box("body", [u - 1.25, v - 1.25], [u + 1.25, v + 1.25]) + dot("cap", BUTTON, 0.82);
}

// The way to ground on the far side of the Pico, from its pin 33.
const farGround = wire([[8, 3], [8, 1]]);
// The supply, from its pin 36 to the red rail.
const supply = wire([[5, 3], [5, 0]], " hot");

// The knob between ground and the supply, which is red.  It points up in the middle of
// its turn, and the page turns it.
function potentiometer(): string {
  return farGround + supply + wire([[27, 3], [27, 1]]) + wire([[23, 3], [23, 0]], " hot") +
    [23, 25, 27].map((u) => lead([u, 3], [u, 4])).join("") + box("body", [22.5, 3.55], [27.5, 5.7]) +
    around(KNOB, 11, -HALF_TURN, HALF_TURN / 5, `<path class="tick" d="M0 -26.5V-30"/>`) + dot("cap", KNOB, 2.35) +
    `<g transform="translate(${at(KNOB)})"><path class="hand" d="M0 -5V-19"/></g>`;
}

// The buzzer, with its pitch over it, and waves on both sides while it sounds.
function buzzer(): string {
  const waves = [27, 32].map((radius) => {
    const [across, up] = [rounded(radius * Math.cos(Math.PI / 6)), radius / 2];
    return `M${across} ${-up}A${radius} ${radius} 0 0 1 ${across} ${up}M${-across} ${-up}A${radius} ${radius} 0 0 0 ${-across} ${up}`;
  });
  return farGround + wire([[26, 3], [26, 1]]) + lead([23, 3], [23, 5]) + lead([26, 3], [26, 5]) +
    dot("body", BUZZER, 2.3) + dot("ring", BUZZER, 1.95) + dot("mouth", BUZZER, 0.35) +
    `<g class="glow" opacity="0">${dot("body", BUZZER, 0.4)}<path class="wave" transform="translate(${at(BUZZER)})" d="${waves.join("")}"/></g>` +
    words("pitch", [BUZZER[0], BUZZER[1] + 0.25], "", 17) + words("hertz", [BUZZER[0], BUZZER[1] - 1.1], "", 6);
}

// A thermometer with four legs, one of which is on nothing.
const thermometer = (name: string) => (): string => {
  const slots = times(4, (row) => times(3, (column): string => {
    const [u, v] = [26.65 - column * 1.35, 7.35 - row * 0.62];
    return box("slot", [u, v], [u - 0.95, v - 0.32]);
  }).join(""));
  return farGround + supply + wire([[26, 3], [26, 0]], " hot") + wire([[23, 3], [23, 1]]) +
    [23, 24, 25, 26].map((u) => lead([u, 3], [u, 4])).join("") + box("body", [22.3, 3.6], [27, 7.75]) +
    slots.join("") + words("silk", [24.65, 4.35], name, 9);
};

// The screen, larger than it is beside the breadboard, so that its dots can be told.  It
// has its supply around the end of the breadboard, from the red rail there.
function screen(): string {
  const { left, top, dot: size } = GLASS;
  const rect = (name: string, x0: number, y0: number, width: number, height: number): string =>
    `<rect class="${name}" x="${x0}" y="${y0}" width="${width}" height="${height}"/>`;
  const pins: readonly (readonly [string, number])[] = [["VCC", 27], ["GND", 25], ["SCL", 23], ["SDA", 21]];
  return supply + wire([[29, 0], [31.4, 0], [31.4, 17], [29, 17]], " hot") + wire([[27, 17], [27, 20.2]], " hot") +
    wire([[25, 16], [25, 20.2]]) + rect("plate", 26, -176, 284, 168) + rect("glass", left - 7, top - 7, 128 * size + 14, 64 * size + 14) +
    pins.map(([name, u]) => dot("pad", [u, 20.2], 0.42) + `<text x="${x(u)}" y="-19" font-size="7">${name}</text>`).join("") +
    `<path class="dots" transform="translate(${left} ${top}) scale(${size})"/>`;
}

// The strip with its first LED, by which the page lays the others.
function strip(): string {
  const pads: readonly (readonly [string, number])[] = [["+5V", 1], ["GND", 3], ["DIN", 5]];
  return wire([[1, 3], [1, -2.9]], " hot") + wire([[3, 3], [3, -2.9]]) + '<rect class="tape"/>' +
    pads.map(([, u]) => dot("pad", [u, -2.9], 0.42)).join("") +
    `<g class="leds"><g class="led"><rect x="1" y="1" width="${LED_PITCH - 2}" height="${LED_PITCH - 2}"/><circle cx="${LED_PITCH / 2}" cy="${LED_PITCH / 2}" r="3.2" fill="#000"/></g></g>`;
}

const drawn: Readonly<Record<Placeable, () => string>> = {
  light, button, potentiometer, buzzer, screen, strip, dht11: thermometer("DHT11"), dht22: thermometer("DHT22"),
};

// A part with the wires to its contacts, or put away.
function part(name: Placeable, contact: string | undefined): string {
  const signal = contact === undefined ? places[name].wires.map(() => '<path class="wire signal"/><path class="tip signal"/>')
    : waysTo(name, [contact]).map((way) => wire(way, " signal"));
  return `<g data-part="${name}"${contact === undefined ? ' class="away"' : ""}>${signal.join("")}${drawn[name]()}</g>`;
}

// The whole picture, with a light on the contact, and the other parts put away.
export function drawing(contact: string): string {
  const ground = wire([[18, 14], [18, 15.3], [17, 15.3], [17, 16]]);
  const parts = Object.keys(places).filter(canStand).map((name) => part(name, name === "light" ? contact : undefined));
  return `<svg viewBox="0 0 ${WIDTH * SCALE} ${HEIGHT * SCALE}" role="img" aria-label="A Raspberry Pi Pico on a breadboard">` +
    `${breadboard()}${pico()}${names()}${ground}${parts.join("")}</svg>`;
}

// The contacts that the picture names, in its order.
export const pictured = (svg: string): string[] =>
  [...svg.matchAll(/ data-contact="([^"]*)"/g)].map((match) => match[1]!);
