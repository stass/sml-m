// picture: the drawn board in the page.  The build drew each part in its place; the page
// shows those that are on its bench, each with its wires to the program's contacts.

import { contacts } from "./contacts.ts";
import { showing, type Change, type Placed } from "./page_tables.ts";
import { show } from "./text.ts";
import {
  BUTTON, canStand, HALF_TURN, heightWith, KNOB, LED_PITCH, ledAt, LEDS_IN_ROW, line, places, SCALE, tips, waysTo, WIDTH, x, y,
  type Placeable, type Point,
} from "./wiring.ts";

// The contact of the board's own light, which has no wire.
const OWN = "LED";

// The pins of a device in the picture's names, or none where it has not got its contact.
const pinsOf = ({ contacts: [name] }: Placed): readonly string[] => (name === undefined ? undefined : contacts[name]) ?? [];

// What the picture has for each device of the bench: the board's own light, the part in
// its place, or nothing where that place is taken or there is none.
export function standing(bench: readonly Placed[]): readonly (Placeable | typeof OWN | undefined)[] {
  const taken = new Set<string>();
  return bench.map((placed) => {
    const { part } = placed;
    const pins = pinsOf(placed);
    if (pins.length === 0 || !canStand(part)) return undefined;
    if (pins[0] === OWN) return part === "light" ? OWN : undefined;
    const { spot } = places[part];
    if (taken.has(spot)) return undefined;
    taken.add(spot);
    return part;
  });
}

// The lit dots of a glass as the outline of an SVG, a dot one wide and high: of each row
// the pieces that have no dark one in them.
export function outlined(dots: Uint8Array): string {
  const { width } = showing.screen;
  const pieces: string[] = [];
  for (let from = dots.indexOf(1); from >= 0; ) {
    const rowsEnd = (Math.floor(from / width) + 1) * width;
    let to = from + 1;
    while (to < rowsEnd && dots[to] === 1) to++;
    pieces.push(`M${from % width} ${Math.floor(from / width)}h${to - from}v1h${from - to}z`);
    from = dots.indexOf(1, to);
  }
  return pieces.join("");
}

// The share of a screen's light that a share of the LED's light needs.
const encoded = (light: number): number => (light <= 0.0031308 ? 12.92 * light : 1.055 * light ** (1 / 2.4) - 0.055);

// The color of an LED on a page.  Its hue is the one that was sent.  An eye finds an LED
// at a sixth of its light nearly as bright as at all of it, and a page would show that
// one black, so the brightness here goes by the sixth root.
export function colorOf([red, green, blue]: readonly [number, number, number]): string {
  const most = Math.max(red, green, blue);
  if (most === 0) return "#000";
  const bright = 255 * (most / 255) ** (1 / 6);
  return `rgb(${[red, green, blue].map((each) => Math.round(bright * encoded(each / most))).join(" ")})`;
}

export type Picture = {
  // Lays the bench of a program that has started, and says of each device whether the
  // picture has it.
  place(bench: readonly Placed[]): readonly boolean[];
  // What the part of the device at this place of the bench shows.
  show(device: number, reading: Change["reading"]): void;
  // The parts stay, and show nothing.
  darken(): void;
  // Marks the device's part and its wires, or none.
  mark(device: number | undefined): void;
  press(down: boolean): void;
  // The share of the knob's turn, from 0 to 1.
  turn(share: number): void;
  // The device that this place of the picture belongs to: its part, or its pin.
  deviceAt(element: Element): number | undefined;
  // The contact in the picture's words, its pin among them.
  described(contact: string): string;
};

// Lays the element over the square of the picture around the middle, by shares of the
// picture, which has the top and the height, so that it keeps its place at every width.
function layOver(element: HTMLElement, [u, v]: Point, half: number, [top, height]: readonly [number, number]): void {
  const width = WIDTH * SCALE;
  element.style.left = `${(100 * x(u + half)) / width}%`;
  element.style.top = `${(100 * (y(v + half) - top)) / height}%`;
  element.style.width = `${(200 * half * SCALE) / width}%`;
  element.style.height = `${(200 * half * SCALE) / height}%`;
}

// over: what lies over the drawn button and over the drawn knob, for a hand.
export function madePicture(root: Element, over: Readonly<Record<"button" | "potentiometer", HTMLElement>>): Picture {
  const found = (chosen: string): Element => root.querySelector(chosen)!;
  const own = found(`[data-contact="${OWN}"]`);
  const pitch = found(".pitch");
  const hertz = found(".hertz");
  const dots = found(".dots");
  const leds = found(".leds");
  const [led] = leds.children;
  // The pins or the light of the picture that each device of the bench is on, and what is
  // drawn for it.
  let pins: (readonly string[])[] = [];
  let drawn: (Element | undefined)[] = [];

  function glow(element: Element, brightness: number): void {
    element.querySelector(".glow")?.setAttribute("opacity", String(brightness));
  }

  function showPitch(buzzer: Element, reading: number): void {
    glow(buzzer, reading > 0 ? 1 : 0);
    show(pitch, reading > 0 ? String(Math.round(reading)) : "");
    show(hertz, reading > 0 ? "Hz" : "");
  }

  function showColors(colors: Uint8Array): void {
    leds.querySelectorAll("circle").forEach((lens, i) =>
      lens.setAttribute("fill", colorOf([colors[3 * i]!, colors[3 * i + 1]!, colors[3 * i + 2]!])));
  }

  function quiet(): void {
    for (const element of [own, ...root.querySelectorAll("[data-part]")]) glow(element, 0);
    show(pitch, "");
    show(hertz, "");
    dots.setAttribute("d", "");
    for (const lens of leds.querySelectorAll("circle")) lens.setAttribute("fill", "#000");
  }

  function wired(element: Element, ways: readonly (readonly Point[])[]): Element {
    const [wires, ends] = [".wire.signal", ".tip.signal"].map((kind) => element.querySelectorAll(kind));
    ways.forEach((way, i) => {
      wires![i]!.setAttribute("d", line(way));
      ends![i]!.setAttribute("d", tips(way));
    });
    return element;
  }

  // Lays a strip of so many LEDs.
  function layStrip(count: number): void {
    leds.replaceChildren(...Array.from({ length: count }, (_, i) => {
      const each = led!.cloneNode(true) as Element;
      each.setAttribute("transform", `translate(${ledAt(i).join(" ")})`);
      return each;
    }));
    const [[right, top], [left], [, bottom]] = [ledAt(0), ledAt(Math.min(count, LEDS_IN_ROW) - 1), ledAt(count - 1)];
    const tape = found(".tape");
    // As long as its LEDs, and at least as its three pads.
    const from = Math.min(left, 260) - 4;
    tape.setAttribute("x", String(from));
    tape.setAttribute("y", String(top - 4));
    tape.setAttribute("width", String(right + LED_PITCH + 4 - from));
    tape.setAttribute("height", String(bottom - top + LED_PITCH + 8));
  }

  // Lays the picture of a bench that has these parts.
  function layFrame(has: (part: Placeable) => boolean, count: number): void {
    const [top, height] = heightWith(has("screen"), count);
    found("svg").setAttribute("viewBox", `0 ${top} ${WIDTH * SCALE} ${height}`);
    layOver(over.button, BUTTON, 2.1, [top, height]);
    layOver(over.potentiometer, KNOB, 2.7, [top, height]);
    over.button.hidden = !has("button");
    over.potentiometer.hidden = !has("potentiometer");
  }

  return {
    place(bench) {
      pins = bench.map(pinsOf);
      const stand = standing(bench);
      drawn = stand.map((stands, device) => {
        if (stands === undefined) return undefined;
        if (stands === OWN) return own;
        return wired(found(`svg [data-part="${stands}"]`), waysTo(stands, pins[device]!));
      });
      for (const element of root.querySelectorAll("svg [data-part]")) {
        element.classList.toggle("away", !drawn.includes(element));
      }
      const count = bench[stand.indexOf("strip")]?.width ?? 0;
      if (count > 0) layStrip(count);
      layFrame((part) => stand.includes(part), count);
      quiet();
      return drawn.map((element) => element !== undefined);
    },
    show(device, reading) {
      const element = drawn[device];
      if (element === undefined) return;
      const part = element.getAttribute("data-part");
      if (typeof reading === "number") {
        if (part === "buzzer") showPitch(element, reading);
        else glow(element, reading);
      } else if (part === "screen") dots.setAttribute("d", outlined(reading));
      else if (part === "strip") showColors(reading);
    },
    darken: quiet,
    mark(device) {
      for (const element of root.querySelectorAll("svg .lit")) element.classList.remove("lit");
      if (device !== undefined) drawn[device]?.classList.add("lit");
    },
    press(down) {
      found('svg [data-part="button"]').classList.toggle("down", down);
    },
    turn(share) {
      found(".hand").setAttribute("transform", `rotate(${(2 * share - 1) * HALF_TURN})`);
    },
    deviceAt(element) {
      const part = element.closest("[data-part]")?.getAttribute("data-part");
      const pin = element.closest("[data-contact]")?.getAttribute("data-contact");
      const device = part !== undefined
        ? drawn.findIndex((each) => each?.getAttribute("data-part") === part)
        : pins.findIndex((each) => pin != null && each.includes(pin));
      return device < 0 ? undefined : device;
    },
    described(contact) {
      const drawnPins = [...root.querySelectorAll("[data-contact]")];
      const says = (contacts[contact] ?? []).map((pin) =>
        drawnPins.find((each) => each.getAttribute("data-contact") === pin)!.getAttribute("data-says"));
      return says.join(", and ") || contact;
    },
  };
}
