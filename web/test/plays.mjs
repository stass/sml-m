// SPDX-License-Identifier: BSD-2-Clause
//
// How each step of a tutorial is played, by its program's name: what a hand does and what the
// parts then show, in the order of time, each row with its thousandths of a second since the
// start.  A device is called as the step's project file calls it.  A light shows the share
// of its brightness, from 0 to 1.
//
//	[MS, does, DEVICE, WHAT, VALUE]     WHAT as spec/page has it
//	[MS, sees, { DEVICE: READING }]
//	[MS, pictured]                      the picture of the step is the board of this moment

export const does = "does";
export const sees = "sees";
export const pictured = "pictured";

export const plays = {
  "tutorials/a-button-and-a-light/1/light": [
    [200, sees, { lamp: 0 }],
    [300, does, "button", "pressed", 1],
    [400, sees, { lamp: 1 }],
    [400, pictured],
    [500, does, "button", "pressed", 0],
    [600, sees, { lamp: 0 }],
  ],
  "tutorials/a-button-and-a-light/2/light": [
    [200, sees, { lamp: 0 }],
    [300, does, "button", "pressed", 1],
    [400, does, "button", "pressed", 0],
    [600, sees, { lamp: 1 }],
    [600, pictured],
    [700, does, "button", "pressed", 1],
    [800, sees, { lamp: 0 }],
    [800, does, "button", "pressed", 0],
    [1000, sees, { lamp: 0 }],
  ],
  // The Pico's own light changes each 400, and the button is heard meanwhile.
  "tutorials/a-button-and-a-light/3/light": [
    [200, sees, { lamp: 0, led: 1 }],
    [450, does, "button", "pressed", 1],
    [550, does, "button", "pressed", 0],
    [600, sees, { lamp: 1, led: 0 }],
    [1000, sees, { lamp: 1, led: 1 }],
    [1000, pictured],
    [1400, sees, { lamp: 1, led: 0 }],
  ],
};
