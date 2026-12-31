// examples: the programs that a visitor chooses among, in their order, the first one
// the page's first.  The program of each is examples/NAME/NAME.sml, and its project file
// for the drawn board web/examples/NAME.toml.

import type { DrawnBoard } from "./boards.ts";

export type Example = {
  readonly name: string;
  readonly board: DrawnBoard["name"];
  // The word to choose it by, and a few sentences beside its program.
  readonly tab: string;
  readonly says: string;
};

export const examples: readonly Example[] = [
  {
    name: "blink", board: "pico", tab: "Blink",
    says: "A loop is a function that calls itself. Change each 250, the thousandths of a second that it waits, to 50 and press Run.",
  },
  {
    name: "switch", board: "pico", tab: "Button",
    says: "Each press switches the light. Press the button on the board.",
  },
  {
    name: "dimmer", board: "pico", tab: "Knob",
    says: "The light is as bright as the knob is turned. Drag the knob on the board around, or move the slider.",
  },
  {
    name: "melody", board: "pico", tab: "Buzzer",
    says: "Two processes. One plays a tune, and this page shows each pitch and makes no sound. The other waits for the button.",
  },
  {
    name: "rainbow", board: "pico", tab: "Rainbow",
    says: "A function gives each LED its color, 50 times a second. In the project file, change pixels to 90 and press Run.",
  },
  {
    name: "screen", board: "pico", tab: "Room",
    says: "A sensor's two numbers on a small screen, drawn larger than it is. Move the sliders. It takes four seconds until both are read.",
  },
  {
    name: "gaps", board: "pico", tab: "Game",
    says: "Fly through the gaps. Press the button on the board, and from then on the space bar presses it too.",
  },
  {
    name: "restart", board: "pico", tab: "Mistake",
    says: "Two processes. One divides by zero every four seconds and is started again. The light never misses a beat.",
  },
  {
    name: "flames", board: "interstate75w", tab: "Flames",
    says: "A fire of 2,048 color LEDs, beside a process that makes a mistake. The real Interstate 75 W is experimental, and draws on its panel only with a test firmware.",
  },
  {
    name: "snake_leds", board: "microbit", tab: "Snake",
    says: "Eat the apple, which blinks. A turns the snake left, B right. Press one on the board, and from then on the keys A and B press them too.",
  },
];
