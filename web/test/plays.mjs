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
//	[MS, hears, DEVICE, WHETHER]        a speaker has played the 100 ms before, or not
//	[MS, says, TEXT]                    the last line that the program has said by then
//	[MS, pictured]                      the picture of the step is the board of this moment

export const does = "does";
export const sees = "sees";
export const hears = "hears";
export const says = "says";
export const pictured = "pictured";

// The colors of the game on a panel: the ship and its wings, its flame, a rock, a shot, the score.
const WHITE = [140, 140, 140];
const BLUE = [0, 80, 160];
const ORANGE = [160, 50, 0];
const BROWN = [90, 32, 4];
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

// The pictures of a micro:bit that hears, sends and speaks.
const DARK_LEDS = { col1: ["00000", "00000", "00000", "00000", "00000"] };
const HEART = { col1: ["01010", "11111", "11111", "01110", "00100"] };
const EAR = { col1: ["01110", "10001", "00110", "00000", "00100"] };
const WAVES = { col1: ["11100", "00010", "11001", "00101", "10101"] };
const MOUTH = { col1: ["00000", "10001", "11111", "01110", "00000"] };
// A is held for two seconds, and the made-up voice says both of its words.
const SPEAK = [[300, does, "a", "pressed", 1], [1000, sees, EAR], [2300, does, "a", "pressed", 0]];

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
  "tutorials/voice-messages-on-a-microbit/1/voice": [
    [500, sees, DARK_LEDS],
    [600, does, "microphone", "clap", 1],
    [700, sees, HEART],
    [700, pictured],
    [1500, sees, HEART],
    [1600, does, "microphone", "clap", 1],
    [1700, sees, DARK_LEDS],
  ],
  // The message is as long as the button was held, with a pause between its two words.
  "tutorials/voice-messages-on-a-microbit/2/voice": [
    ...SPEAK,
    [2300, hears, "speaker", false],
    [2800, hears, "speaker", true],
    [2800, sees, MOUTH],
    [2800, pictured],
    [3600, hears, "speaker", true],
    [4700, hears, "speaker", false],
    [4700, sees, DARK_LEDS],
  ],
  "tutorials/voice-messages-on-a-microbit/3/voice": [
    [300, does, "a", "pressed", 1],
    [360, does, "a", "pressed", 0],
    [900, sees, DARK_LEDS],
    [1200, sees, HEART],
    [1200, pictured],
    [2300, sees, DARK_LEDS],
  ],
  // Two thirds of two seconds to the parrot, half a second of its own, and a third until all of it
  // has come back once.
  "tutorials/voice-messages-on-a-microbit/4/voice": [
    [300, does, "a", "pressed", 1],
    [1000, sees, EAR],
    [1000, pictured],
    [2300, does, "a", "pressed", 0],
    [4600, hears, "speaker", false],
    [4600, sees, DARK_LEDS],
    [5200, hears, "speaker", true],
    [5200, sees, MOUTH],
    [7300, hears, "speaker", false],
    [7300, sees, DARK_LEDS],
  ],
  // At first B is a tone, and then the last message as often as it is pressed.
  "tutorials/voice-messages-on-a-microbit/5/voice": [
    [50, does, "b", "pressed", 1],
    [110, does, "b", "pressed", 0],
    [200, hears, "speaker", true],
    ...SPEAK.map(([ms, ...rest]) => [ms + 300, ...rest]),
    [3000, sees, WAVES],
    [3000, pictured],
    [4900, hears, "speaker", false],
    [5500, hears, "speaker", true],
    [5500, sees, MOUTH],
    [7600, sees, DARK_LEDS],
    [7700, does, "b", "pressed", 1],
    [7760, does, "b", "pressed", 0],
    [8200, hears, "speaker", true],
    [8200, sees, MOUTH],
    [10100, hears, "speaker", false],
    [10100, sees, DARK_LEDS],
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
    [200, sees, { panel: { "32 14": WHITE, "31 16": BLUE, "33 16": BLUE, "32 17": DARK } }],
    [300, does, "turn", "pressed", 1],
    [700, sees, { panel: { "34 18": WHITE, "32 14": BLUE } }],
    [700, pictured],
    [800, does, "turn", "pressed", 0],
    [1000, sees, { panel: { "32 18": WHITE } }],
    [1400, sees, { panel: { "32 18": WHITE } }],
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
    [200, sees, { panel: { "10 5": BROWN, "11 7": DARK, "50 22": BROWN } }],
    [300, does, "turn", "pressed", 1],
    [430, does, "turn", "pressed", 0],
    [900, does, "push", "pressed", 1],
    [1250, does, "push", "pressed", 0],
    [2100, sees, { panel: { "15 8": BROWN, "46 29": BROWN, "47 1": BROWN, "41 6": WHITE } }],
    [2100, pictured],
    [8000, sees, { panel: { "32 17": BROWN } }],
  ],
  // The first shot went up from 32 16, and does not come back at the lower edge.  The flame is
  // long in one frame and short in the next.
  "tutorials/asteroids-style-game/4/game": [
    [200, sees, { panel: { "32 6": YELLOW } }],
    [370, sees, { panel: { "32 14": WHITE, "32 30": DARK, "32 28": DARK, "32 26": DARK } }],
    [400, does, "turn", "pressed", 1],
    [530, does, "turn", "pressed", 0],
    [900, does, "push", "pressed", 1],
    [1225, sees, { panel: { "39 8": YELLOW, "32 15": ORANGE, "31 16": ORANGE } }],
    [1225, pictured],
    [1245, sees, { panel: { "32 15": ORANGE, "31 16": DARK } }],
    [1250, does, "push", "pressed", 0],
    [2600, sees, { panel: { "44 3": WHITE, "32 15": DARK } }],
  ],
  // A rock of each size is there, and when the last one is hit the two of the start come again.
  "tutorials/asteroids-style-game/5/game": [
    [200, sees, { panel: { "0 0": DARK } }],
    [2298, does, "turn", "pressed", 1],
    [2540, does, "turn", "pressed", 0],
    [5000, sees, { panel: { "2 0": GREEN, "3 0": DARK, "23 13": BROWN, "32 2": BROWN, "51 13": BROWN } }],
    [5000, pictured],
    // A program that measures no way over an edge has not hit this one.
    [10500, sees, { panel: { "6 0": GREEN, "7 0": DARK } }],
    [23800, sees, { panel: { "13 0": GREEN, "14 0": DARK, "10 5": BROWN, "49 23": BROWN } }],
  ],
  // The second wave has five rocks, each on a way of its own, and four of them are whole when one
  // hits the ship.  Then the next game begins.
  "tutorials/asteroids-style-game/6/game": [
    [200, sees, { panel: { "32 14": WHITE } }],
    [604, does, "turn", "pressed", 1],
    [1585, does, "turn", "pressed", 0],
    [7028, does, "turn", "pressed", 1],
    [8421, does, "turn", "pressed", 0],
    [30260, sees, { panel: { "29 0": GREEN, "30 0": DARK, "4 1": BROWN, "0 28": BROWN, "62 29": BROWN, "59 3": BROWN, "58 0": BROWN } }],
    [33950, sees, { panel: { "30 0": GREEN, "31 0": DARK, "32 6": ORANGE, "32 16": DARK, "15 9": BROWN, "10 13": BROWN, "46 19": BROWN, "18 26": BROWN } }],
    [33950, pictured],
    [37000, sees, { panel: { "32 14": WHITE, "7 0": DARK } }],
    [37000, says, "score 31"],
  ],
};
