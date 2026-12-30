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

Many kits for beginners have all of them. You also need a Mac with macOS 26 or later. There is no
file for Windows or Linux yet.

## What was tried

A screen and a DHT11 have worked on a Pico WH, with a Mac, though the DHT11 not yet with the words that these
pages use for it. The light and the button are not confirmed on a Pico yet, and nobody has followed the guide from its first page to its last.
Each program here is built, and run against parts that a program plays, whenever SMLMicro changes.

## Another board

| Board | What is different |
|---|---|
| Pico W, Pico WH | The file and the pins are the same. `smlm run` calls it "Raspberry Pi Pico W". Its own small light cannot be used by a program |
| Pico 2 | Its file is `smlmicro-0.1-dev-pico2.uf2`; the pins have the same names and places. Only a blinking program was tried. [Its page](../rp2350.md) |
| micro:bit V2 | It has lights and buttons of its own, and its pins have other names. Programs, the lights and the motion sensor were tried; dragging its file onto its drive, as its page says, was not. [Its page](../microbit.md) |
| LilyGO T-Deck | It has a screen and a keyboard, and no part of your own can be joined to it yet, so this guide is not for it. Its file is not in the download yet. Its keyboard, trackball and screen were tried on a T-Deck Plus. [Its page](../t-deck.md) |

[The files for every board](../download.md#which-file-is-for-your-board) has the rest, some of them
experimental.
