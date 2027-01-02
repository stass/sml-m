// guide: the pages of the guide.  A page is a file of docs/ and a row here: its address
// below the site's own, its title, as a browser's tab and a search engine show it, and the
// sentence that a search engine shows with it.  An address that is published stays.

import type { DrawnBoard } from "./boards.ts";

export type Page = {
  readonly file: string;
  readonly at: string;
  readonly title: string;
  readonly description: string;
  // For a tutorial whose steps run in the page: the board that is drawn beside them.
  readonly board?: DrawnBoard["name"];
};

// The sections in the bar of every page, each with the address of its opening page.
export const sections = [
  { at: "language/", name: "Language" },
  { at: "boards/", name: "Boards" },
  { at: "tutorials/", name: "Tutorials" },
  { at: "reference/", name: "Reference" },
] as const;

export const entrance: Page = {
  file: "docs/README.md", at: "learn/",
  title: "Learn SML/M, a small typed language for microcontroller boards",
  description: "Where to begin with SML/M: with a language that you know already, with a Raspberry Pi Pico or another board in your hand, or with nothing at all.",
};

const language: readonly Page[] = [
  {
    file: "docs/language/for-programmers.md", at: "language/",
    title: "SML/M in ten minutes, for programmers who know Python",
    description: "Five short programs in Python and the same in SML/M, and two more: names that do not change, types that you do not write, processes in the place of callbacks.",
  },
  {
    file: "docs/language/1-a-program-and-its-board.md", at: "language/a-program-and-its-board/", board: "pico",
    title: "1. A program and its board: pins without numbers in the code",
    description: "A program in SML/M asks for a light, and a file beside it says on which pin that is. Blink one LED and then two, in your browser, and see what a mistake says.",
  },
  {
    file: "docs/language/2-a-name-keeps-its-value.md", at: "language/a-name-keeps-its-value/", board: "pico",
    title: "2. A name keeps its value: loops without a variable",
    description: "How a loop works in a language where nothing is changed: a light flashes three times, and then counts from one to five, in Python and in SML/M.",
  },
  {
    file: "docs/language/3-functions-and-types.md", at: "language/functions-and-types/", board: "pico",
    title: "3. Functions, and types that you do not write",
    description: "The compiler of SML/M finds the type of each value by itself. A knob switches a light and then dims it, and the messages show what that is good for.",
  },
  {
    file: "docs/language/4-cases.md", at: "language/cases/", board: "pico",
    title: "4. Cases in the place of classes: datatype and patterns",
    description: "Write down what a thing can be, and the compiler finds each function that forgets a case: a traffic light in SML/M, beside an Enum in Python.",
  },
  {
    file: "docs/language/the-language.md", at: "language/piece-by-piece/",
    title: "The SML/M language, piece by piece",
    description: "Every piece of an SML/M program with a short example: names, functions, types, cases, lists and records, and what the compiler says to habits from other languages.",
  },
  {
    file: "docs/language/standard-ml.md", at: "language/from-standard-ml/",
    title: "Coming from Standard ML to SML/M",
    description: "What SML/M leaves out of Standard ML, what it adds, and which names of the Basis do something else on a microcontroller.",
  },
  {
    file: "docs/language/locality.md", at: "language/regions-and-locality/",
    title: "Regions and locality in SML/M",
    description: "How region, at and the local mark keep short-lived values off the heap in SML/M, with code that the compiler takes and code that it refuses.",
  },
];

const boards: readonly Page[] = [
  {
    file: "docs/boards.md", at: "boards/",
    title: "Microcontroller boards that run SML/M",
    description: "Raspberry Pi Pico and Pico 2, BBC micro:bit V2, LilyGO T-Deck, and Nordic's nRF52840 Dongle and nRF54L15-PDK: what each has, and how to put a program on it.",
  },
  {
    file: "docs/pico.md", at: "boards/pico/",
    title: "Raspberry Pi Pico and Pico W pinout: each pin, and what it can do",
    description: "Which pin is GP16? The 40 pins of the Raspberry Pi Pico and Pico W from above and from below: PWM, analog, I2C, SPI and serial, and which pins never to join.",
  },
  {
    file: "docs/pico2.md", at: "boards/pico-2/",
    title: "Raspberry Pi Pico 2 pinout: each pin, and what it can do",
    description: "The 40 pins of the Raspberry Pi Pico 2 from above and from below: PWM, analog, I2C, SPI and serial, which pins never to join, and what differs from a Pico.",
  },
  {
    file: "docs/interstate75w.md", at: "boards/interstate-75-w/",
    title: "Pimoroni Interstate 75 W: what a program can do there",
    description: "Put SML/M on a Pimoroni Interstate 75 W with an RP2350, and light its color LED. Experimental: no program of the download draws on the panel yet.",
  },
  {
    file: "docs/microbit.md", at: "boards/microbit/",
    title: "micro:bit V2 pinout, lights and buttons, and seven projects",
    description: "The rings 0, 1, 2, 3V and GND and every narrow pin of the BBC micro:bit V2, its 25 LEDs, buttons and motion sensor, what breaks it, and projects to run.",
  },
  {
    file: "docs/t-deck.md", at: "boards/t-deck/",
    title: "LilyGO T-Deck pinout: screen, keyboard, trackball, speaker",
    description: "Each part of a LilyGO T-Deck or T-Deck Plus in one picture, with the line that gives it to a program. Then put SML/M on it, draw, and take it off again.",
  },
  {
    file: "docs/dongle.md", at: "boards/nrf52840-dongle/",
    title: "nRF52840 Dongle: a color light that a phone sets by Bluetooth",
    description: "From a new Nordic nRF52840 Dongle to a light whose color you set from your phone over Bluetooth, with nothing to wire.",
  },
  {
    file: "docs/nrf54l15.md", at: "boards/nrf54l15-pdk/",
    title: "nRF54L15-PDK: your own programs, and a lamp with Bluetooth",
    description: "From a Nordic nRF54L15-PDK to a program of your own on it, and then a lamp that is dimmed over Bluetooth Low Energy.",
  },
  {
    file: "docs/download.md", at: "boards/download/",
    title: "Download SML/M, and the file for each board",
    description: "Which computers SML/M runs on, which firmware file is for which board, how to build it yourself, and what to do when a board no longer answers.",
  },
  {
    file: "docs/tried.md", at: "boards/tried/",
    title: "What was tried on a real board",
    description: "Which boards, examples, libraries and parts have been seen working with SML/M on real hardware, and which nobody has tried yet.",
  },
];

const tutorials: readonly Page[] = [
  {
    file: "docs/tutorials.md", at: "tutorials/",
    title: "Microcontroller tutorials: from a first light to a small game",
    description: "Things to make with a Raspberry Pi Pico, a micro:bit or a T-Deck: a blinking light, a room thermometer, a voice messenger, a robot and small games.",
  },
  {
    file: "docs/guide/README.md", at: "tutorials/first-steps/",
    title: "First steps with a Raspberry Pi Pico, for beginners",
    description: "Eight short pages from a new Raspberry Pi Pico to a small screen that shows the temperature of your room. You need to know nothing about programming.",
  },
  {
    file: "docs/guide/1-first-blink.md", at: "tutorials/first-steps/first-blink/",
    title: "Blink an LED with a Raspberry Pi Pico",
    description: "Put an LED on a breadboard, connect a Raspberry Pi Pico by USB and make the light go on and off with your first program.",
  },
  {
    file: "docs/guide/2-what-the-words-mean.md", at: "tutorials/first-steps/what-the-words-mean/",
    title: "What the words of a first program mean",
    description: "The first blinking program word by word, and how to make the light flash as you want it.",
  },
  {
    file: "docs/guide/3-a-change-and-a-mistake.md", at: "tutorials/first-steps/a-change-and-a-mistake/",
    title: "Change a program, and read what a mistake says",
    description: "Make the light beat like a heart, make a mistake on purpose, and learn to read what the compiler answers.",
  },
  {
    file: "docs/guide/4-a-button.md", at: "tutorials/first-steps/a-button/",
    title: "A button that switches a light, on a Raspberry Pi Pico",
    description: "Wire a push button to a Raspberry Pi Pico and let it switch an LED on and off.",
  },
  {
    file: "docs/guide/5-two-things-at-once.md", at: "tutorials/first-steps/two-things-at-once/",
    title: "Two things at once: blink a light and count presses",
    description: "Run two processes side by side on a Raspberry Pi Pico: one blinks a light while the other counts the presses of a button.",
  },
  {
    file: "docs/guide/6-a-sensor.md", at: "tutorials/first-steps/a-sensor/",
    title: "Read a DHT11 temperature sensor with a Raspberry Pi Pico",
    description: "Wire a DHT11 to a Raspberry Pi Pico and show the temperature and humidity of your room on the computer.",
  },
  {
    file: "docs/guide/7-a-screen.md", at: "tutorials/first-steps/a-screen/",
    title: "Show the temperature on an SSD1306 OLED screen",
    description: "Join a small SSD1306 OLED screen to a Raspberry Pi Pico and let it show the room's temperature by itself.",
  },
  {
    file: "docs/guide/8-where-to-go-next.md", at: "tutorials/first-steps/where-to-go-next/",
    title: "Where to go after the first steps",
    description: "What to make after the first eight pages, and which page has what you need for it.",
  },
  {
    file: "docs/guide/when-it-does-not-work.md", at: "tutorials/first-steps/when-it-does-not-work/",
    title: "When a program or a wire does not work",
    description: "What to look at when the board is not found, the light stays dark, or a sensor or a screen does not answer.",
  },
  {
    file: "docs/tutorials/a-button-and-a-light.md", at: "tutorials/a-button-and-a-light/", board: "pico",
    title: "A button and a light on a Raspberry Pi Pico, in your browser",
    description: "Three short programs for a push button and an LED on a Raspberry Pi Pico, each of which you run and change in the page: no board needed to begin.",
  },
  {
    file: "docs/tutorials/room-thermometer.md", at: "tutorials/room-thermometer/", board: "pico",
    title: "A room thermometer: DHT11 and OLED on a Raspberry Pi Pico",
    description: "Wire a DHT11 and an SSD1306 OLED screen to a Raspberry Pi Pico and show the room's temperature and humidity: five short programs, each of which runs in the page.",
  },
  {
    file: "docs/tutorials/ssd1306.md", at: "tutorials/parts/ssd1306/", board: "pico",
    title: "SSD1306 OLED on a Raspberry Pi Pico: wiring, address, first program",
    description: "Join a small SSD1306 OLED screen to a Raspberry Pi Pico by four wires, find out whether it is 0x3C or 0x3D, and see what to do when it stays dark or shows noise.",
  },
  {
    file: "docs/tutorials/raspberry-pi-pico-projects.md", at: "tutorials/raspberry-pi-pico-projects/",
    title: "Raspberry Pi Pico projects that you can try in the browser first",
    description: "What to make with a Raspberry Pi Pico and a kit: a room thermometer, a rainbow, a servo on a knob, small games. Each says what you need and whether it was seen on a board, and many run in your browser.",
  },
  {
    file: "docs/tutorials/an-asteroids-style-game.md", at: "tutorials/asteroids-style-game/", board: "interstate75w",
    title: "An Asteroids-style game on a 64x32 RGB LED matrix, in your browser",
    description: "Make a game on an RGB LED matrix in six steps: a ship that turns and drifts, rocks that break, shots and a score. You play and change each step in the page.",
  },
  {
    file: "docs/tutorials/snake-on-a-microbit.md", at: "tutorials/snake-on-a-microbit/", board: "microbit",
    title: "Snake on a micro:bit: a game on its 25 LEDs, in your browser",
    description: "Make the game of Snake on a BBC micro:bit V2 in five steps, with its own LEDs and buttons and nothing to wire. You play and change each step in the page.",
  },
  {
    file: "docs/tutorials/voice-messages-on-a-microbit.md", at: "tutorials/voice-messages-on-a-microbit/", board: "microbit",
    title: "micro:bit walkie-talkie: voice messages by Bluetooth, in five steps",
    description: "Hold a button, speak, and the other BBC micro:bit V2 says it: a clap, a recording, a text by radio and a voice, in five programs that you run and change in the page.",
  },
  {
    file: "docs/language/games.md", at: "tutorials/small-games/",
    title: "Make a small game on an OLED screen, step by step",
    description: "Build a game with a ball and a bat in four steps, then a snake, a ship among rocks, a road race and more, on a Raspberry Pi Pico, a micro:bit or a T-Deck.",
  },
];

const reference: readonly Page[] = [
  {
    file: "docs/language/README.md", at: "reference/",
    title: "SML/M reference: every page by what you want to do",
    description: "Find the page for what you want to do in SML/M: numbers, text, lists, processes, pins, sensors, screens, motors, libraries and the command smlm.",
  },
  {
    file: "docs/language/numbers.md", at: "reference/numbers/",
    title: "Numbers: integers, bytes, reals and every function for them",
    description: "The kinds of numbers in SML/M, what each can hold, how one becomes another, and every function for them.",
  },
  {
    file: "docs/language/text.md", at: "reference/text/",
    title: "Text: strings, characters and every function for them",
    description: "How a text is written, put together and taken apart in SML/M, how a number comes out of one, and every function for strings and characters.",
  },
  {
    file: "docs/language/many-values.md", at: "reference/many-values/",
    title: "Lists, vectors, arrays and options",
    description: "How to keep many values in SML/M, which of the three ways to take, what to do where there may be none, and every function for them.",
  },
  {
    file: "docs/language/bytes.md", at: "reference/bytes/",
    title: "Bytes and bits: read and build a sensor's messages",
    description: "Take apart what a sensor or a radio sends by matching its bits, put together what it wants to be sent, and every function for bytes.",
  },
  {
    file: "docs/language/chance.md", at: "reference/chance/",
    title: "Random numbers",
    description: "Throw a die, shuffle a deck or let a lamp flicker with Random.below in SML/M.",
  },
  {
    file: "docs/language/processes.md", at: "reference/processes/",
    title: "Processes, messages and time",
    description: "Every function of SML/M for processes, for messages between them, for waiting and for time, with each answer that it may give.",
  },
  {
    file: "docs/language/waiting.md", at: "reference/waiting/",
    title: "Waiting for messages: six patterns",
    description: "How a process does work of several steps and still answers what it is sent meanwhile: six patterns, each a whole program.",
  },
  {
    file: "docs/language/log.md", at: "reference/log/",
    title: "Print a line of text from a microcontroller",
    description: "Let a program on a board say a line of text on your computer with Log.line, and see it with smlm run.",
  },
  {
    file: "docs/language/project-file.md", at: "reference/project-file/",
    title: "The project file, line by line",
    description: "Every line that a project file of SML/M can have: the pins and parts that a program uses, its libraries, its processes and their memory.",
  },
  {
    file: "docs/smlm.md", at: "reference/smlm/",
    title: "The command smlm: new, run, stop, install and the rest",
    description: "Begin a project, put a program on a board, see what it says and take it off again: each command of smlm, and what its messages mean.",
  },
  {
    file: "docs/language/every-device.md", at: "reference/devices/",
    title: "Every kind of device: pins, PWM, analog, I2C, SPI, Bluetooth",
    description: "What a program can do with each kind of device of a board in SML/M, and every answer that it may give.",
  },
  {
    file: "docs/language/when-your-app-ends.md", at: "reference/when-your-app-ends/",
    title: "What a pin does when your program ends",
    description: "What a board's pins do after a program has finished, made a mistake or been stopped, and how you choose it, before you join a motor or a relay.",
  },
  {
    file: "docs/language/watching.md", at: "reference/watching/",
    title: "Be told by a device in the place of asking it",
    description: "Let a device send your process a message when it is ready or has changed, in the place of asking it again and again.",
  },
  {
    file: "docs/language/libraries.md", at: "reference/libraries/",
    title: "Libraries for sensors, screens and motors",
    description: "Every library that comes with SML/M, for which part it is, and every function of those that have no page of their own.",
  },
  {
    file: "docs/language/programs-with-libraries.md", at: "reference/programs-with-libraries/",
    title: "Use libraries in a program: one part, two parts, and work beside",
    description: "A program for one sensor with a ready-made library, then one for two parts, and then one with work that goes on beside the rest.",
  },
  {
    file: "docs/language/writing-a-library.md", at: "reference/writing-a-library/",
    title: "Write a library for a sensor of your own",
    description: "Write a library in SML/M for a part that no library knows, beginning with a small one, with two that ship shown whole.",
  },
  {
    file: "docs/language/buttons.md", at: "reference/buttons/",
    title: "Read a button: wiring, pull resistors and bounce",
    description: "Wire a button to a pin, read it, be told when it changes, and count one press once, on a Raspberry Pi Pico and other boards.",
  },
  {
    file: "docs/language/analog.md", at: "reference/analog/",
    title: "Read a voltage: potentiometer and joystick",
    description: "Read a knob, a thumb joystick or another part that gives a voltage with an analog input, and why a reading is never quite still.",
  },
  {
    file: "docs/language/color-leds.md", at: "reference/color-leds/",
    title: "Light a NeoPixel (WS2812B) strip or ring",
    description: "Wire a strip, a ring or a panel of WS2812B color LEDs, often sold as NeoPixels, and give each LED its color.",
  },
  {
    file: "docs/language/color-lights.md", at: "reference/color-order/",
    title: "When a color LED shows the wrong colors",
    description: "Red comes out green, or orange pink? Tell the project file in which order your LED strip or panel takes its colors.",
  },
  {
    file: "docs/language/tones.md", at: "reference/tones/",
    title: "Play a tune on a piezo buzzer",
    description: "Make a small piezo buzzer play notes at the pitch and length that you choose, with the library tone.",
  },
  {
    file: "docs/language/sounds.md", at: "reference/sounds/",
    title: "Play sounds on a T-Deck's speaker",
    description: "Play notes and sounds on the loudspeaker of a LilyGO T-Deck with the library sound.",
  },
  {
    file: "docs/language/microphone.md", at: "reference/microphone/",
    title: "How loud it is: the microphone of a micro:bit",
    description: "Say how loud it is around a BBC micro:bit V2, and turn a light on and off with a clap, with the library microphone.",
  },
  {
    file: "docs/language/recording.md", at: "reference/recording/",
    title: "Record a voice on a micro:bit and play it again",
    description: "A BBC micro:bit V2 listens for some seconds and says again what it heard, from its own speaker, and how long a recording may be.",
  },
  {
    file: "docs/language/radio.md", at: "reference/radio/",
    title: "Send messages from board to board by Bluetooth",
    description: "Two boards or a whole class of them send each other texts and numbers with no wire and no phone, with the library radio.",
  },
  {
    file: "docs/language/voice.md", at: "reference/voice/",
    title: "Send your voice from one micro:bit to another",
    description: "Hold a button, speak, and the other BBC micro:bit V2 says it, by Bluetooth with no wire and no phone, with the library voice.",
  },
  {
    file: "docs/language/compass.md", at: "reference/compass/",
    title: "A compass on a micro:bit: which way its top edge points",
    description: "Show a needle that stays with the north on the LEDs of a BBC micro:bit V2, and read the heading in degrees, with the library compass.",
  },
  {
    file: "docs/language/light-level.md", at: "reference/light-level/",
    title: "How bright a room is, by a micro:bit's LEDs",
    description: "Light the 25 LEDs of a BBC micro:bit V2 when the room is dark: the LEDs themselves tell how bright it is, and nothing is wired.",
  },
  {
    file: "docs/language/touch.md", at: "reference/touch/",
    title: "Feel a finger on a micro:bit's logo and rings",
    description: "Turn a lamp on and off by a touch of the gold logo of a BBC micro:bit V2, and wait for a finger, a wire or a fruit at a ring.",
  },
  {
    file: "docs/language/motors.md", at: "reference/motors/",
    title: "Servos, stepper motors, DC motors and a robot",
    description: "Turn a hobby servo to an angle, drive a stepper motor or a motor behind a DRV8833, and steer a small robot with two wheels.",
  },
  {
    file: "docs/language/screens.md", at: "reference/screens/",
    title: "Text, pictures and graphs on a small screen: the library screen",
    description: "Write words on a small screen, draw boxes, lines, pictures and graphs, keep a program going while the screen is silent, and every function of the library screen.",
  },
  {
    file: "docs/language/lcd.md", at: "reference/lcd/",
    title: "Write on an LCD1602 or LCD2004 character display",
    description: "Wire a character display of two or four lines, LCD1602 or LCD2004, by I2C and write letters on it with the library lcd.",
  },
  {
    file: "docs/language/climate.md", at: "reference/climate/",
    title: "Measure temperature and humidity: DHT11, DHT22 and others",
    description: "Wire a DHT11, a DHT22 or a sensor on two wires, and read temperature, humidity and the pressure of the air.",
  },
  {
    file: "docs/language/distance.md", at: "reference/distance/",
    title: "Measure a distance with an HC-SR04",
    description: "Wire an HC-SR04 ultrasonic sensor to a Raspberry Pi Pico and read how many millimeters away the nearest thing is.",
  },
  {
    file: "docs/language/light.md", at: "reference/light/",
    title: "Measure light in lux with a VEML7700",
    description: "Wire a VEML7700 light sensor by I2C and read how bright it is, as an eye sees it.",
  },
  {
    file: "docs/language/relay-and-detectors.md", at: "reference/relay-and-detectors/",
    title: "PIR motion detector, relay and rain sensor",
    description: "Join a PIR motion detector, a relay module and a rain plate to a Raspberry Pi Pico, each with a whole program.",
  },
  {
    file: "docs/language/clock.md", at: "reference/clock/",
    title: "Keep the date and the time with a DS3231",
    description: "Wire a DS3231 clock with its battery to a board, set it once, and read the date and the time after the power was off.",
  },
  {
    file: "docs/language/keyboard.md", at: "reference/keyboard/",
    title: "Read the keyboard of a T-Deck",
    description: "Read each key that somebody types on the keyboard of a LilyGO T-Deck.",
  },
  {
    file: "docs/language/temperature.md", at: "reference/chip-temperature/",
    title: "Read the temperature of the chip itself",
    description: "Read the temperature sensor inside a microcontroller with Temperature.read, and what that number is good for.",
  },
  {
    file: "docs/language/i2c.md", at: "reference/i2c/",
    title: "Sensors on two wires: I2C",
    description: "Join a sensor or a display by SDA and SCL, find its address, and read and write its registers.",
  },
  {
    file: "docs/language/spi.md", at: "reference/spi/",
    title: "Parts on an SPI bus",
    description: "Join a converter, a sensor or another part by SPI: the four lines, the mode and speed in the project file, and an exchange of bytes.",
  },
  {
    file: "docs/language/serial.md", at: "reference/serial/",
    title: "A serial line (UART): GPS modules and other boards",
    description: "Hear a GPS module or talk with a second board over a serial line.",
  },
];

export const pages: readonly Page[] = [entrance, ...language, ...boards, ...tutorials, ...reference];
