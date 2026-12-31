// interstate75w: the picture of the Interstate 75 W in the page: the panel on its socket,
// and what the board has of its own.  Nothing is wired to it here, so a device on the
// connector has no part.

import { contacts } from "./contacts.ts";
import type { Placed } from "./page_tables.ts";
import { colorOf, type Picture } from "./picture.ts";
import { madePointing, pinsOf } from "./pointing.ts";
import { BOARD_HEIGHT, BUTTONS, OWN, PANEL_HEIGHT, REACH, WIDTH } from "./wall.ts";

// madeWall: makes of a canvas what shows the colors of the panel's LEDs, or a dark panel;
// asked for once this board is drawn, since it is large and most visitors see another.
// over: as of the other picture, over all of this one.
export function madeInterstate75w(
  root: Element, madeWall: (canvas: HTMLCanvasElement) => (colors: Uint8Array | undefined) => void,
  over: Readonly<Record<"button" | "potentiometer", HTMLElement>>,
): Picture {
  const pointing = madePointing(root, contacts.interstate75w);
  const at = (contact: string): Element => root.querySelector(`svg [data-contact="${contact}"]`)!;
  const lens = root.querySelector("svg .lens")!;
  let parts: readonly (Placed["part"] | undefined)[] = [];
  let button: string | undefined;
  let wall: ReturnType<typeof madeWall> | undefined;

  const light = (colors: Uint8Array | undefined): void =>
    (wall ??= madeWall(root.querySelector("canvas")!))(colors);

  function quiet(): void {
    light(undefined);
    lens.setAttribute("fill", "#000");
  }

  // A hand has one button, the first that the program names.
  function layButton(contact: string | undefined): void {
    button = contact;
    over.potentiometer.hidden = true;
    over.button.hidden = contact === undefined;
    if (contact === undefined) return;
    const [left, top] = BUTTONS[contact]!;
    const height = PANEL_HEIGHT + BOARD_HEIGHT;
    over.button.style.left = `${100 * (left - REACH) / WIDTH}%`;
    over.button.style.top = `${100 * (PANEL_HEIGHT + top - REACH) / height}%`;
    over.button.style.width = `${200 * REACH / WIDTH}%`;
    over.button.style.height = `${200 * REACH / height}%`;
  }

  return {
    ...pointing,
    place(bench) {
      const pins = bench.map((placed) => pinsOf(contacts.interstate75w, placed)[0]);
      const first = bench.findIndex(({ part }, device) => part === "button" && OWN[pins[device] ?? ""] === part);
      const stands = bench.map(({ part }, device) => OWN[pins[device] ?? ""] === part && (part !== "button" || device === first));
      parts = bench.map(({ part }, device) => (stands[device] ? part : undefined));
      pointing.lay(bench, stands.map((stand, device) => (stand ? at(pins[device]!) : undefined)));
      layButton(pins[first]);
      quiet();
      return stands;
    },
    show(device, reading) {
      if (typeof reading === "number") return;
      if (parts[device] === "panel") light(reading);
      else if (parts[device] === "strip") lens.setAttribute("fill", colorOf([reading[0]!, reading[1]!, reading[2]!]));
    },
    darken: quiet,
    press(down) {
      if (button !== undefined) at(button).classList.toggle("down", down);
    },
    turn() {},
  };
}
