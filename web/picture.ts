// picture: the drawn board in the page.  The build drew each part in its place; the page
// shows those that are on its bench, each with a wire to the program's contact.

import { contacts } from "./contacts.ts";
import type { Placed } from "./page_tables.ts";
import { show } from "./text.ts";
import {
  BUTTON, canStand, HALF_TURN, HEIGHT, KNOB, line, places, SCALE, tips, wayTo, WIDTH, x, y, type Placeable,
} from "./wiring.ts";

// The contact of the board's own light, which has no wire.
const OWN = "LED";

// What the picture has for each device of the bench: the board's own light, the part in
// its place, or nothing where that place is taken or there is none.
export function standing(bench: readonly Placed[]): readonly (Placeable | typeof OWN | undefined)[] {
  const taken = new Set<string>();
  return bench.map(({ part, contacts: [name] }) => {
    const contact = name === undefined ? undefined : contacts[name];
    if (contact === undefined || !canStand(part)) return undefined;
    if (contact === OWN) return part === "light" ? OWN : undefined;
    const { spot } = places[part];
    if (taken.has(spot)) return undefined;
    taken.add(spot);
    return part;
  });
}

export type Picture = {
  // Lays the bench of a program that has started, and says of each device whether the
  // picture has it.
  place(bench: readonly Placed[]): readonly boolean[];
  // What the part of the device at this place of the bench shows.
  show(device: number, reading: number): void;
  // The parts stay, and show nothing.
  darken(): void;
  // Marks the device's part and its wire, or none.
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
// picture, so that it keeps its place at every width.
function layOver(element: HTMLElement, [u, v]: readonly [number, number], half: number): void {
  const [width, height] = [WIDTH * SCALE, HEIGHT * SCALE];
  element.style.left = `${(100 * x(u + half)) / width}%`;
  element.style.top = `${(100 * y(v + half)) / height}%`;
  element.style.width = `${(200 * half * SCALE) / width}%`;
  element.style.height = `${(200 * half * SCALE) / height}%`;
}

// over: what lies over the drawn button and over the drawn knob, for a hand.
export function madePicture(root: Element, over: Readonly<Record<"button" | "potentiometer", HTMLElement>>): Picture {
  const found = (chosen: string): Element => root.querySelector(chosen)!;
  const own = found(`[data-contact="${OWN}"]`);
  const pitch = found(".pitch");
  const hertz = found(".hertz");
  // The pin or the light of the picture that each device of the bench is on, and what is
  // drawn for it.
  let pins: (string | undefined)[] = [];
  let drawn: (Element | undefined)[] = [];

  function glow(element: Element, brightness: number): void {
    element.querySelector(".glow")?.setAttribute("opacity", String(brightness));
  }

  function quiet(): void {
    for (const element of [own, ...root.querySelectorAll("[data-part]")]) glow(element, 0);
    show(pitch, "");
    show(hertz, "");
  }

  function wired(element: Element, way: ReturnType<typeof wayTo>): Element {
    element.querySelector(".wire.signal")!.setAttribute("d", line(way));
    element.querySelector(".tip.signal")!.setAttribute("d", tips(way));
    return element;
  }

  layOver(over.button, BUTTON, 2.1);
  layOver(over.potentiometer, KNOB, 2.7);
  return {
    place(bench) {
      pins = bench.map(({ contacts: [name] }) => (name === undefined ? undefined : contacts[name]));
      drawn = standing(bench).map((stands, device) =>
        stands === undefined || stands === OWN ? (stands && own)
          : wired(found(`svg [data-part="${stands}"]`), wayTo(stands, pins[device]!)));
      for (const element of root.querySelectorAll("svg [data-part]")) {
        element.classList.toggle("away", !drawn.includes(element));
      }
      for (const [part, element] of Object.entries(over)) {
        element.hidden = !drawn.some((each) => each?.getAttribute("data-part") === part);
      }
      quiet();
      return drawn.map((element) => element !== undefined);
    },
    show(device, reading) {
      const element = drawn[device];
      if (element === undefined) return;
      if (element.getAttribute("data-part") !== "buzzer") return glow(element, reading);
      glow(element, reading > 0 ? 1 : 0);
      show(pitch, reading > 0 ? String(Math.round(reading)) : "");
      show(hertz, reading > 0 ? "Hz" : "");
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
        : pins.findIndex((each) => each !== undefined && each === pin);
      return device < 0 ? undefined : device;
    },
    described(contact) {
      const pin = contacts[contact] ?? contact;
      const element = [...root.querySelectorAll("[data-contact]")].find((each) => each.getAttribute("data-contact") === pin);
      return element?.getAttribute("data-says") ?? contact;
    },
  };
}
