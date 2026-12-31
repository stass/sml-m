// wall: where everything lies on the drawn Interstate 75 W with its panel, in the units of
// the other picture (wiring.ts), from the top left: the panel in a frame, and under it the
// board, with the ribbon from its socket.

export const WIDTH = 336;
export const FRAME = 8;
// The panel is twice as wide as high.
export const PANEL_HEIGHT = 2 * FRAME + (WIDTH - 2 * FRAME) / 2;
export const BOARD_HEIGHT = 100;

// The middle of each button, from the top of the board's own drawing, and half of what a
// hand can take hold of.
export type Point = readonly [left: number, top: number];
export const BUTTONS: Readonly<Record<string, Point>> = { A: [94, 81], B: [122, 81], BOOT: [150, 81] };
export const REACH = 11;

// What the board has of its own on each contact, and nothing else has a place here.
export const OWN: Readonly<Record<string, string | undefined>> = {
  HUB75: "panel", LED: "strip", ...Object.fromEntries(Object.keys(BUTTONS).map((name) => [name, "button"])),
};
