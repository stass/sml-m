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
export const BUTTONS: Readonly<Record<string, readonly [left: number, top: number]>> = { A: [94, 81], B: [122, 81], BOOT: [150, 81] };
export const REACH = 11;
