// SPDX-License-Identifier: BSD-2-Clause
//
// How each step of a tutorial is played, by its program's name: what a hand does and what the
// parts then show, in the order of time, each row with its thousandths of a second since the
// start.  A device is called as the step's project file calls it.  A light shows the share
// of its brightness, from 0 to 1, and a panel the colors of some of its LEDs, each by its
// place from the left and from the top: { "35 16": WHITE }.  The LEDs in rows and columns of
// a board are called as the first of their pins, with 1 for a lit one: ["00100", ...].
//
//	[MS, does, DEVICE, WHAT, VALUE]     WHAT as spec/page has it
//	[MS, sees, { DEVICE: READING }]
//	[MS, says, TEXT]                    the last line that the program has said by then
//	[MS, pictured]                      the picture of the step is the board of this moment

export const does = "does";
export const sees = "sees";
export const says = "says";
export const pictured = "pictured";

// The colors of the game on a panel: the ship, its flame, a rock, a shot, the score.
const WHITE = [140, 140, 140];
const ORANGE = [160, 50, 0];
const BROWN = [100, 60, 25];
const YELLOW = [160, 130, 0];
const GREEN = [0, 110, 0];
const DARK = [0, 0, 0];

// What a hand does in the last two steps of the snake.  It takes three apples, which lie at the
// same places in each play, since each has the same chance.  It leads the snake of four once
// round a square, where its head follows its tail.  Then it takes a fourth apple, and the snake
// bites itself.
const taps = (...hits) => hits.flatMap(([ms, button]) => [[ms, does, button, "pressed", 1], [ms + 60, does, button, "pressed", 0]]);
const THREE_APPLES = taps([200, "a"], [750, "a"], [1700, "a"], [3100, "a"], [3250, "a"], [3800, "b"]);
const FOLLOWS_ITS_TAIL = taps([4050, "b"], [4250, "b"], [4450, "b"], [4650, "b"]);
const BITES = taps([4900, "a"], [5450, "a"], [5600, "a"], [5750, "a"]);
// Two turns in each five LEDs lead a snake of any length over all 25, again and again.
const OVER_ALL_LEDS = Array.from({ length: 40 }, (_, i) => 9400 + 1600 * i).flatMap((ms) => taps([ms, "b"], [ms + 200, "a"]));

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
  "tutorials/snake-on-a-microbit/1/snake": [
    [200, sees, { col1: ["00000", "00000", "00100", "00000", "00000"] }],
    [200, pictured],
  ],
  "tutorials/snake-on-a-microbit/2/snake": [
    [200, sees, { col1: ["00000", "00000", "00100", "00000", "00000"] }],
    [600, sees, { col1: ["00000", "00000", "00010", "00000", "00000"] }],
    [1000, sees, { col1: ["00000", "00000", "00001", "00000", "00000"] }],
    [1000, pictured],
    [1400, sees, { col1: ["00000", "00000", "10000", "00000", "00000"] }],
  ],
  // A turns it up at once.  Then the two are pressed together, and both count: up to the left
  // and up again.
  "tutorials/snake-on-a-microbit/3/snake": [
    [600, does, "a", "pressed", 1],
    [700, sees, { col1: ["00000", "00010", "00000", "00000", "00000"] }],
    [700, pictured],
    [750, does, "a", "pressed", 0],
    [1200, sees, { col1: ["00010", "00000", "00000", "00000", "00000"] }],
    [1250, does, "a", "pressed", 1],
    [1250, does, "b", "pressed", 1],
    [1350, sees, { col1: ["00000", "00000", "00000", "00000", "00100"] }],
    [1350, does, "a", "pressed", 0],
    [1350, does, "b", "pressed", 0],
    [1800, sees, { col1: ["00000", "00000", "00000", "00100", "00000"] }],
    [1900, does, "b", "pressed", 1],
    [2000, sees, { col1: ["00000", "00000", "00000", "00010", "00000"] }],
  ],
  // Three apples make a snake of four, and a fourth apple is lit.
  "tutorials/snake-on-a-microbit/4/snake": [
    [150, sees, { col1: ["10000", "00000", "00100", "00000", "00000"] }],
    ...THREE_APPLES,
    [3930, sees, { col1: ["10000", "00000", "11000", "10000", "10000"] }],
    [3930, pictured],
    ...FOLLOWS_ITS_TAIL,
    ...BITES,
    // It lies over itself, and goes on.  The apple is lit, and then dark.
    [6300, sees, { col1: ["11000", "11100", "00001", "00000", "00000"] }],
    [6480, sees, { col1: ["11000", "11100", "00000", "00000", "00000"] }],
  ],
  // The same hand.  The bite ends the game, and the number 4 goes by.  Two presses after it do
  // not turn the next snake.  That one fills the LEDs, which ends its game too, and the 2 of its
  // 24 apples is seen.
  "tutorials/snake-on-a-microbit/5/snake": [
    ...THREE_APPLES,
    ...FOLLOWS_ITS_TAIL,
    ...BITES,
    [6100, sees, { col1: ["11000", "11000", "00000", "00000", "00000"] }],
    ...taps([6300, "a"], [7100, "b"]),
    [7510, sees, { col1: ["10010", "10010", "11110", "00010", "00010"] }],
    [7510, pictured],
    [8500, sees, { col1: ["00000", "00000", "00100", "00000", "00000"] }],
    [8900, sees, { col1: ["00000", "00000", "00010", "00000", "00000"] }],
    ...OVER_ALL_LEDS,
    [72900, sees, { col1: ["11111", "11111", "11111", "11111", "11111"] }],
    [74160, sees, { col1: ["11100", "00010", "01100", "10000", "11110"] }],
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
  "tutorials/asteroids-style-game/1/game": [
    [200, sees, { panel: { "32 13": WHITE, "32 19": DARK } }],
    [300, does, "turn", "pressed", 1],
    [700, sees, { panel: { "34 18": WHITE, "32 13": DARK } }],
    [700, pictured],
    [800, does, "turn", "pressed", 0],
    [1000, sees, { panel: { "33 19": WHITE } }],
    [1400, sees, { panel: { "33 19": WHITE } }],
  ],
  // It drifts on when the button is let go, and comes back at the lower edge.
  "tutorials/asteroids-style-game/2/game": [
    [300, does, "turn", "pressed", 1],
    [430, does, "turn", "pressed", 0],
    [600, does, "push", "pressed", 1],
    [900, sees, { panel: { "34 13": WHITE, "31 16": ORANGE } }],
    [900, pictured],
    [1000, does, "push", "pressed", 0],
    [3000, sees, { panel: { "52 27": WHITE, "31 16": DARK } }],
    [4200, sees, { panel: { "62 17": WHITE } }],
  ],
  // One rock flies over the lower edge.
  "tutorials/asteroids-style-game/3/game": [
    [200, sees, { panel: { "10 2": BROWN, "51 19": BROWN } }],
    [300, does, "turn", "pressed", 1],
    [430, does, "turn", "pressed", 0],
    [900, does, "push", "pressed", 1],
    [1250, does, "push", "pressed", 0],
    [1700, sees, { panel: { "14 4": BROWN, "48 24": BROWN, "48 2": BROWN, "38 9": WHITE } }],
    [1700, pictured],
    [8000, sees, { panel: { "32 24": BROWN } }],
  ],
  // The first shot went up from 32 6, and is gone after twelve frames.
  "tutorials/asteroids-style-game/4/game": [
    [200, sees, { panel: { "32 6": YELLOW } }],
    [300, does, "turn", "pressed", 1],
    [430, does, "turn", "pressed", 0],
    [900, does, "push", "pressed", 1],
    [1225, sees, { panel: { "39 8": YELLOW, "32 15": ORANGE } }],
    [1225, pictured],
    [1250, does, "push", "pressed", 0],
    [2600, sees, { panel: { "49 30": YELLOW, "32 26": DARK } }],
  ],
  // A rock of each size is there, and when the last one is hit the two of the start come again.
  "tutorials/asteroids-style-game/5/game": [
    [200, sees, { panel: { "0 0": DARK } }],
    [2900, does, "turn", "pressed", 1],
    [3400, does, "turn", "pressed", 0],
    [5000, sees, { panel: { "2 0": GREEN, "3 0": DARK, "24 10": BROWN, "46 10": BROWN, "35 9": BROWN } }],
    [5000, pictured],
    [7400, does, "turn", "pressed", 1],
    [9300, does, "turn", "pressed", 0],
    [24000, sees, { panel: { "13 0": GREEN, "14 0": DARK, "14 4": BROWN, "48 24": BROWN } }],
    [25000, does, "turn", "pressed", 1],
    [25800, does, "turn", "pressed", 0],
    // A program that measures no way over an edge has not hit this one.
    [27000, sees, { panel: { "14 0": GREEN, "15 0": DARK } }],
  ],
  // The second wave has three rocks.  One hits the ship, and the next game begins.
  "tutorials/asteroids-style-game/6/game": [
    [200, sees, { panel: { "32 13": WHITE } }],
    [2300, does, "turn", "pressed", 1],
    [5300, does, "turn", "pressed", 0],
    [29000, sees, { panel: { "13 0": GREEN, "14 0": DARK, "4 2": BROWN, "56 9": BROWN, "7 22": BROWN } }],
    [34400, sees, { panel: { "20 0": GREEN, "32 16": DARK } }],
    [34400, pictured],
    [37000, sees, { panel: { "32 13": WHITE, "0 0": DARK } }],
    [37000, says, "score 21"],
  ],
};
