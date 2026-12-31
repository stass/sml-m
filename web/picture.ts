// picture: what the picture of any board is to the page, and what the pictures of the
// boards have in common.

import type { Change, Placed } from "./page_tables.ts";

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
  // The button of the bench of that number, from 0, of those that the picture has.
  press(button: number, down: boolean): void;
  // The share of the knob's turn, from 0 to 1.
  turn(share: number): void;
  // The device that this place of the picture belongs to: its part, or its pin.
  deviceAt(element: Element): number | undefined;
  // The contact in the picture's words, its pin among them.
  described(contact: string): string;
};

// What lies over a picture for a hand: over each button that a picture can have, the first
// over the first of the bench, and over the knob.
export type Over = { readonly buttons: readonly HTMLElement[]; readonly potentiometer: HTMLElement };

// Lays the element over a place of the picture, by shares of the whole, so that it keeps its
// place at every width.
type Place = readonly [left: number, top: number, width: number, height: number];
export function layOver(element: HTMLElement, [left, top, width, height]: Place, [allLeft, allTop, allWidth, allHeight]: Place): void {
  element.style.left = `${(100 * (left - allLeft)) / allWidth}%`;
  element.style.top = `${(100 * (top - allTop)) / allHeight}%`;
  element.style.width = `${(100 * width) / allWidth}%`;
  element.style.height = `${(100 * height) / allHeight}%`;
}

// The share of a screen's light that a share of the LED's light needs.
export const encoded = (light: number): number => (light <= 0.0031308 ? 12.92 * light : 1.055 * light ** (1 / 2.4) - 0.055);

// The color of an LED on a page.  Its hue is the one that was sent.  An eye finds an LED
// at a sixth of its light nearly as bright as at all of it, and a page would show that
// one black, so the brightness here goes by the sixth root.
export function colorOf([red, green, blue]: readonly [number, number, number]): string {
  const most = Math.max(red, green, blue);
  if (most === 0) return "#000";
  const bright = 255 * (most / 255) ** (1 / 6);
  return `rgb(${[red, green, blue].map((each) => Math.round(bright * encoded(each / most))).join(" ")})`;
}
