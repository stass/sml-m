# Learn SML/M

SML/M is a small typed language for microcontroller boards: single chips with pins, to which you join lights,
buttons, sensors and screens. You write a short program on your computer, and it runs by itself on the board.
Where to begin depends on what you have.

## You can program already

You know Python, JavaScript or what an Arduino is programmed in. [SML/M for programmers](language/for-programmers.md) says
what is different here, and what that is good for. You need no board to read it.

## You have a board on the desk

| Board | Begin at |
|---|---|
| Raspberry Pi Pico, Pico W | [The first blink](guide/1-first-blink.md), and [its pins](pico.md) |
| Raspberry Pi Pico 2 | [The Pico 2, its pins first](pico2.md) |
| BBC micro:bit V2 | [The micro:bit, its pins first](microbit.md) |
| LilyGO T-Deck | [The T-Deck, its parts first](t-deck.md) |
| Nordic nRF52840 Dongle | [The Dongle](dongle.md) |
| Nordic nRF54L15-PDK | [The nRF54L15-PDK](nrf54l15.md) |

[The boards](boards.md) has them side by side, with what was tried on each.

## You have never programmed

[First steps](guide/README.md) takes you from a new Raspberry Pi Pico in its box to a small screen that shows the
temperature of your room, in eight short pages. It begins with what to buy.

## You want to make something

[Raspberry Pi Pico projects](tutorials/raspberry-pi-pico-projects.md) lists what to make with a kit of parts. [The tutorials](tutorials.md) go from a first light to small games, and say for each which board and parts it needs.

## You look for one thing

[The reference](language/README.md) has every page by what you want to do: a kind of number, a sensor, a line of the
project file, a command of `smlm`.
