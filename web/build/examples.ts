// examples: the programs that a visitor chooses among, in their order, the first one
// the page's first.  The program of each is examples/NAME/NAME.sml, and its project file
// for the drawn board web/examples/NAME.toml.

export type Example = {
  readonly name: string;
  // The word to choose it by, and a few sentences beside its program.
  readonly tab: string;
  readonly says: string;
};

export const examples: readonly Example[] = [
  {
    name: "blink", tab: "Blink",
    says: "A loop is a function that calls itself. Change each 250, the thousandths of a second that it waits, to 50 and press Run.",
  },
  {
    name: "switch", tab: "Button",
    says: "Each press switches the light. Press the button on the board.",
  },
  {
    name: "dimmer", tab: "Knob",
    says: "The light is as bright as the knob is turned. Drag the knob on the board around, or move the slider.",
  },
  {
    name: "melody", tab: "Buzzer",
    says: "Two processes. One plays a tune, and this page shows each pitch and makes no sound. The other waits for the button.",
  },
  {
    name: "rainbow", tab: "Rainbow",
    says: "A function gives each LED its color, 50 times a second. In the project file, change pixels to 90 and press Run.",
  },
  {
    name: "screen", tab: "Room",
    says: "A sensor's two numbers on a small screen, drawn larger than it is. Move the sliders. It takes four seconds until both are read.",
  },
  {
    name: "gaps", tab: "Game",
    says: "Fly through the gaps. Press the button on the board, and from then on the space bar presses it too.",
  },
  {
    name: "restart", tab: "Mistake",
    says: "Two processes. One divides by zero every four seconds and is started again. The light never misses a beat.",
  },
];
