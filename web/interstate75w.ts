// interstate75w: the picture of the Interstate 75 W in the page: the panel on its socket,
// and what the board has of its own.

import { contacts } from "./contacts.ts";
import { madeOwnParts } from "./own_parts.ts";
import { colorOf, type Over, type Picture } from "./picture.ts";
import { BOARD_HEIGHT, BUTTONS, PANEL_HEIGHT, REACH, WIDTH } from "./wall.ts";

// madeWall: makes of a canvas what shows the colors of the panel's LEDs, or a dark panel;
// asked for once this board is drawn, since it is large and most visitors see another.
export function madeInterstate75w(
  root: Element, madeWall: (canvas: HTMLCanvasElement) => (colors: Uint8Array | undefined) => void, over: Over,
): Picture {
  const lens = root.querySelector("svg .lens")!;
  let wall: ReturnType<typeof madeWall> | undefined;
  const light = (colors: Uint8Array | undefined): void =>
    (wall ??= madeWall(root.querySelector("canvas")!))(colors);

  return madeOwnParts(root, contacts.interstate75w, over, {
    width: WIDTH, height: PANEL_HEIGHT + BOARD_HEIGHT,
    buttons: Object.fromEntries(Object.entries(BUTTONS).map(([name, [left, top]]) => [name, [left, PANEL_HEIGHT + top]])), reach: REACH,
    others: { HUB75: "panel", LED: "strip" },
    show(part, reading) {
      if (typeof reading === "number") return;
      if (part === "panel") light(reading);
      else if (part === "strip") lens.setAttribute("fill", colorOf([reading[0]!, reading[1]!, reading[2]!]));
    },
    quiet() {
      light(undefined);
      lens.setAttribute("fill", "#000");
    },
  });
}
