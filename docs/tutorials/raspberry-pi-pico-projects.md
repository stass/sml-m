# Raspberry Pi Pico projects

You have a Raspberry Pi Pico and a kit of parts, and want to make something with them. Here is what there is to make, from a
light to a game. Each project is a whole program that you can read to its end and change. Its page, or the project file
beside it, says which part goes to which pin.

**The programs are in SML/M**, a small language for boards like this one, and not in MicroPython or Arduino's C++. Many of them you
can try in your browser before you wire anything. If you can program already, [one page](../language/for-programmers.md)
tells you what is different. If you never have, begin with [First steps](../guide/README.md), eight short pages from the box
to a small thermometer.

## Which one first?

- **With a screen in the kit:** [the thermometer](room-thermometer.md). It has the most explanation, and you can use it
  when it is done.
- **With no screen:** [the button and the light](a-button-and-a-light.md). It shows in three steps how a program is made.
- **With nothing at all yet:** either of them, in the browser.

For each project you need the Pico, with pins soldered on, its USB cable, a breadboard and some wires. The tables name the
rest. Their last two columns say:

- **In the browser:** "On its page" means that the program runs in the text, on a drawn Pico whose button you press.
  A word such as "Knob" is a program on the website's first page: press the name SML/M at the top, and then that word.
- **Seen on a board:** where the program ran on a real board. "Not yet" does not mean that it fails: nobody has tried. If you
  do, please tell us.

## A screen and a sensor

![A screen that shows 24 degrees Celsius, 45 percent and a bar, a DHT11 sensor, and a Pico](pictures/room-thermometer-5.svg)

| Project | You need | In the browser | Seen on a board |
|---|---|---|---|
| [**A room thermometer**](room-thermometer.md): temperature and humidity on a small screen, then in large digits with a bar. Five steps. What was seen is the shorter [`examples/screen`](../../examples/screen/screen.sml), with the same parts | DHT11, OLED screen with an SSD1306 | On its page | Raspberry Pi Pico W |
| [**How far away is it?**](../language/distance.md) The distance to the nearest thing, in millimeters, twice a second in your computer's terminal: [`examples/sonar`](../../examples/sonar/sonar.sml) | HC-SR04, [the kind for 3.3 V](../language/distance.md#the-wiring) | No | Raspberry Pi Pico W |
| [**A dot that a joystick moves**](../language/analog.md#a-thumb-joystick) over the small screen, faster the further you push it: [`examples/joystick`](../../examples/joystick/joystick.sml) | Thumb joystick, OLED screen with an SSD1306 | No | Raspberry Pi Pico W |

If you have a screen and do not know whether it is the right one, or it stays dark, see
[the page of the SSD1306](ssd1306.md).

## Lights, buttons and knobs

![A button that is held down, and a light that is on](pictures/a-button-and-a-light-1.svg)

| Project | You need | In the browser | Seen on a board |
|---|---|---|---|
| [**A button and a light**](a-button-and-a-light.md): on while you hold it, then switched by each press, then with a second light that blinks meanwhile. Three steps, of which the second is [`examples/switch`](../../examples/switch/switch.sml) again | LED, resistor of 330 ohms, push button | On its page | Not yet |
| [**A light as bright as you turn a knob**](../language/analog.md): [`examples/dimmer`](../../examples/dimmer/dimmer.sml) | LED, resistor of 330 ohms, potentiometer of 10 kilohms | Knob | Not yet |
| [**A rainbow that runs around a ring**](../language/color-leds.md) of color LEDs, or along a strip: [`examples/rainbow`](../../examples/rainbow/rainbow.sml) | NeoPixel (WS2812B) ring or a short strip | Rainbow | Raspberry Pi Pico W |
| [**A light that never misses a beat**](../language/processes.md#when-a-process-ends), while a second part of the program makes a mistake every four seconds and is started again: [`examples/restart`](../../examples/restart/restart.sml). It ran on another board, and nobody looked at the light | LED, resistor of 330 ohms | Mistake | Nordic nRF52840 Dongle |

## Things that move, and things that sound

| Project | You need | In the browser | Seen on a board |
|---|---|---|---|
| [**An arm that follows a knob**](../language/motors.md): a servo turns as far as you turn. What was seen is a steadier form of [`examples/knob`](../../examples/knob/knob.sml), which that page describes | Small servo of 9 g, potentiometer of 10 kilohms | No | Raspberry Pi Pico W |
| [**A tune, and a button that works meanwhile**](../language/tones.md): the music plays over and over and no press has to wait for a note: [`examples/melody`](../../examples/melody/melody.sml) | Passive piezo buzzer, push button, LED, resistor of 330 ohms | Buzzer, which shows each note and makes no sound | Not yet |

## Games on the small screen

![A flier between two walls](../language/pictures/games/gaps.svg)

| Project | You need | In the browser | Seen on a board |
|---|---|---|---|
| [**Fly through the gaps**](../language/games.md#a-game-with-one-button-and-a-buzzer) with one button. Each press lifts you, and each wall behind you is a point: [`examples/gaps`](../../examples/gaps/gaps.sml) | OLED screen with an SSD1306, push button, passive piezo buzzer | Game | Not yet |
| [**Keep the ball in the air**](../language/games.md#1-a-ball-that-moves) with a bat. You write it yourself, in four steps: [`examples/catch`](../../examples/catch/catch.sml) | OLED screen with an SSD1306, two push buttons | No | Not yet |
| [**A snake**](../language/games.md#a-snake) that grows with each apple: [`examples/snake`](../../examples/snake/snake.sml) | OLED screen with an SSD1306, two push buttons | No | Not yet |
| [**A ship among rocks**](../language/games.md#a-ship-among-rocks): turn, push and shoot: [`examples/rocks`](../../examples/rocks/rocks.sml) | OLED screen with an SSD1306, four push buttons, passive piezo buzzer | No | Not yet |

## Before you wire

Three things save your parts, whatever you make. Take out the USB cable before you move a wire. Feed a part from `3V3` unless
its page says otherwise. Give each LED its resistor. [The pinout](../pico.md) has every pin, and what can break the board.

## Put one on your Pico

1. SML/M goes onto the Pico once: [the first page of the first steps](../guide/1-first-blink.md) goes through it.
2. Make a directory with the project's two files: the program, which ends in `.sml`, and the project file, which ends in
   `.toml` and says which part is on which pin. Some of the examples were written for another board, whose pins are called
   `D5` or `D7`. Write a pin of your Pico there, such as `GP15`, and another one for each part.
3. Type `smlm run` in that directory.

It stays on the board, and starts by itself when the Pico gets power, also from a phone charger.

## More

- [One part, and a program for it](../tutorials.md#one-part-and-a-program-for-it): stepper motor, rain plate, clock with a
  battery, character display and the other parts of a kit.
- [What was tried](../tried.md) is the list behind the last column.
- Other boards: [BBC micro:bit, T-Deck, Pico 2 and more](../boards.md).
