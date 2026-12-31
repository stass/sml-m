# The guide

Eight short pages take you from a new Raspberry Pi Pico to a small screen that shows the
temperature of your room. You need to know nothing about programming. Read them in order: each
uses what the one before it built, and each ends with something that works on your desk.

| Page | At its end |
|---|---|
| [1. The first blink](1-first-blink.md) | A light goes on and off |
| [2. What the words mean](2-what-the-words-mean.md) | The light flashes as you want it |
| [3. A change, and a mistake](3-a-change-and-a-mistake.md) | The light beats like a heart |
| [4. A button](4-a-button.md) | A button switches the light |
| [5. Two things at once](5-two-things-at-once.md) | The light blinks, and presses are counted meanwhile |
| [6. A sensor](6-a-sensor.md) | The computer shows the temperature |
| [7. A screen](7-a-screen.md) | The Pico shows it by itself |
| [8. Where to go next](8-where-to-go-next.md) | You choose |

When something does not work, look at the end of the page first, and then at
[When it does not work](when-it-does-not-work.md).

## What you need

| Part | For page | What to look for |
|---|---|---|
| Raspberry Pi Pico | 1 | With its pins soldered on: a "Pico H" has them, and a "Pico WH" too. Another board: see [below](#another-board) |
| USB cable | 1 | One that carries data. Some cables only charge |
| Breadboard and wires | 1 | Wires with a pin at both ends |
| LED and resistor | 1 | The resistor between 220 and 1000 ohms |
| Push button | 4 | One that fits into the breadboard |
| DHT11 | 6 | A sensor of temperature and humidity: a small blue box with a grille |
| Screen with the chip SSD1306 | 7 | 128 by 64 dots, four pins |

Many kits for beginners have all of them. You also need a Mac with macOS 14 or later. There is no
file for Windows or Linux yet.

## What was tried

**Tried on the Raspberry Pi Pico:** Only on a Pico W: programs loaded by `smlm run`, and of a kit the small screen, a DHT11, a sensor of distance, a sensor of motion and a knob.

Not tried: a Pico without the W, the light, the button, the DHT11 with the words that these pages use for
it, and the guide as a whole, from its first page to its last. [The list](../tried.md) has the rest.
Each program here is built, and run against parts that a program plays, whenever SML/M changes.

## Another board

| Board | What is different | Tried on a board |
|---|---|---|
| Raspberry Pi Pico W, also as Pico WH | The file and the pins are the same. `smlm run` calls it "Raspberry Pi Pico W". Its own small light cannot be used by a program | Only on a Pico W: programs loaded by `smlm run`, and of a kit the small screen, a DHT11, a sensor of distance, a sensor of motion and a knob |
| Raspberry Pi Pico 2 | Its file is `smlmicro-0.1-dev-pico2.uf2`; the pins have the same names and places. [Its page](../rp2350.md) | The program `blink` loaded by `smlm run`, with each of the board's two files; nobody looked at the light |
| BBC micro:bit V2 | It has lights and buttons of its own, and its pins have other names. [Its page](../microbit.md) | Programs loaded by `smlm run`, `heart` and `marble` among them, at whose lights nobody looked; its motion sensor; and with the file for Bluetooth a laptop heard `beacon` and read `battery`, and another board connected to `thermometer` |
| LilyGO T-Deck | It has a screen and a keyboard, and no part of your own can be joined to it yet, so this guide is not for it. [Its page](../t-deck.md) | Only on a T-Deck Plus: `smlm install`, `smlm run` and `smlm stop`; its keyboard, its trackball and its screen |

[The files for every board](../download.md#which-file-is-for-your-board) has the rest, some of them
experimental.
