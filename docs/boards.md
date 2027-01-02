# The boards

A microcontroller board is a chip with a USB socket and a row of contacts, its pins. It runs one program, and begins it
by itself when it gets power. SML/M comes to a board once, as a file. After that `smlm run` puts your programs on it over
the USB cable.

**No board yet?** Take a Raspberry Pi Pico with its pins soldered on: most pages here are written for it, and most kits
have one. A micro:bit V2 has lights, buttons and a motion sensor of its own, so there is nothing to wire.

| Board | What it has for a program | Tried on a board |
|---|---|---|
| Raspberry Pi Pico or Pico W. [Which pin is which](pico.md), and [first steps](guide/README.md) | Pins on both sides for lights, buttons, knobs, sensors and screens | Programs run on a Pico W, and a kit's small screen, distance sensor, motion sensor, DHT11, knob, joystick, servo and ring of color LEDs work with it. A plain Pico was not tried |
| Raspberry Pi Pico 2. [Which pin is which](pico2.md) | The pins of the Pico at the same places, and a faster chip | `blink` runs with either of the board's two files. With nothing wired, tests measured its waves, its analog inputs and the signal for a strip of LEDs. Nobody has watched a light on it yet |
| BBC micro:bit V2. [Its pins, lights and projects](microbit.md) | 25 lights, two buttons, a motion sensor, a speaker, a microphone, Bluetooth, and pins at its edge | Programs run, its motion sensor works, and its speaker was heard with notes and with a spoken sentence. Over Bluetooth a laptop read `battery`, another board connected to `thermometer`, and messages went to a nRF52840 Dongle and back. Its microphone recorded a person's voice, which came back quiet and noisy. Nobody has watched its lights yet |
| LilyGO T-Deck. [Its parts and programs](t-deck.md) | A color screen, a keyboard, a trackball, a speaker and microphones. No part of your own can be joined to it yet | `smlm install` works on a T-Deck Plus, its keyboard, trackball and screen work, the game `wall` was played on it, and it recorded a person's voice and played it back |
| [Nordic nRF52840 Dongle](dongle.md) | A color light, a button, pins at its edge and Bluetooth, in the size of a USB stick | `blink` runs. Over Bluetooth a laptop read `battery` and set the color of `rgb_lamp`, whose light nobody has watched yet |
| [Nordic nRF54L15-PDK](nrf54l15.md) | Lights, buttons, pins and Bluetooth, on a board for developers | Programs run. `lamp` says that it sends over Bluetooth, but no other device has received it yet |

What the last column leaves out is not tried. [What was tried](tried.md) has every example, library and part.

Three more boards are experimental, and nothing is promised of them: the
[Pimoroni Interstate 75 W](interstate75w.md), the Adafruit KB2040 and the Adafruit Feather RP2040 DVI.
[The download](download.md#which-file-is-for-your-board) has the file for each board.

## Before you join a motor or a relay

When a program ends, its pins are let go, and a motor or a relay may take that for "on".
[What a pin does when your app ends](language/when-your-app-ends.md) shows how to choose otherwise.
