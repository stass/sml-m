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
  "language/a-program-and-its-board/1/blink": [
    [100, sees, { led: 1 }],
    [100, pictured],
    [350, sees, { led: 0 }],
    [600, sees, { led: 1 }],
  ],
  "language/a-program-and-its-board/2/blink": [
    [100, sees, { led: 1, small: 0 }],
    [350, sees, { led: 0, small: 1 }],
    [350, pictured],
    [600, sees, { led: 1, small: 0 }],
  ],
  // Three flashes, and then it is dark.
  "language/a-name-keeps-its-value/1/count": [
    [75, sees, { led: 1 }],
    [75, pictured],
    [225, sees, { led: 0 }],
    [675, sees, { led: 1 }],
    [975, sees, { led: 0 }],
  ],
  // One flash, a second and a half behind its start two more.
  "language/a-name-keeps-its-value/2/count": [
    [75, sees, { led: 1 }],
    [1000, sees, { led: 0 }],
    [1375, sees, { led: 1 }],
    [1375, pictured],
    [1525, sees, { led: 0 }],
    [1675, sees, { led: 1 }],
    [1825, sees, { led: 0 }],
  ],
  "language/functions-and-types/1/knob": [
    [100, does, "knob", "turn", 20000],
    [700, sees, { led: 0 }],
    [700, does, "knob", "turn", 50000],
    [1300, sees, { led: 1 }],
    [1300, pictured],
  ],
  // Half of the way, and a quarter of the time.
  "language/functions-and-types/2/knob": [
    [100, does, "knob", "turn", 32768],
    [300, sees, { led: 0.25 }],
    [300, pictured],
    [400, does, "knob", "turn", 65535],
    [600, sees, { led: 1 }],
  ],
  "language/cases/1/lights": [
    [1000, sees, { red: 1, green: 0 }],
    [1000, pictured],
    [3000, sees, { red: 0, green: 1 }],
    [5000, sees, { red: 1, green: 0 }],
  ],
  "language/cases/2/lights": [
    [1000, sees, { red: 1, green: 0 }],
    [3000, sees, { red: 0, green: 1 }],
    [4150, sees, { red: 0, green: 0 }],
    [4450, sees, { red: 0, green: 1 }],
    [4450, pictured],
    [5650, sees, { red: 0, green: 1 }],
    [6000, sees, { red: 1, green: 0 }],
  ],
  "tutorials/room-thermometer/1/room": [
    [500, pictured],
  ],
  "tutorials/room-thermometer/2/room": [
    [3500, pictured],
  ],
  // The sliders are moved before the first question, which comes after two seconds.
  "tutorials/room-thermometer/3/room": [
    [1000, does, "climate", "dht11_temperature", 274],
    [1000, does, "climate", "dht11_humidity", 600],
    [2500, pictured],
  ],
  // The first pair comes after four seconds, and the next one four behind that.
  "tutorials/room-thermometer/4/room": [
    [7500, pictured],
  ],
  "tutorials/room-thermometer/5/room": [
    [1000, does, "climate", "dht11_temperature", 236],
    [6500, pictured],
  ],
  "tutorials/parts/ssd1306/1/hello": [
    [500, pictured],
  ],
  "tutorials/parts/ssd1306/2/hello": [
    [500, pictured],
  ],
};
