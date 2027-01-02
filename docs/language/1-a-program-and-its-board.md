# 1. A program and its board

In Python, a program for a board opens its pins by itself. In SML/M the program says what it needs, and a second file
says where that is. In this chapter one light blinks, and then two take turns.

This is the first of four chapters for whoever can program already. [SML/M for programmers](for-programmers.md) comes
before it and has the signs that you need. You need no board: on [the
website](https://sml-m.org/language/a-program-and-its-board/) a drawn one stands below each program, which you can
change and run. On it all programs of these chapters ran. With real lights nobody has tried them yet.

## In Python

On a Raspberry Pi Pico, in the Python for small boards, MicroPython:

```python
from machine import Pin
from time import sleep

led = Pin(15, Pin.OUT)

while True:
    led.on()
    sleep(0.25)
    led.off()
    sleep(0.25)
```

Two things stand in one file: what the program does, and how the wires run on one table. The `15` is a wire.

## One light

In SML/M they are two files. The project file, `blink.toml`, has the wire:

```toml blink.toml
[devices]
led = "GP15"
```

`GP15` is a pin, a contact at the edge of the board, by the name that is printed there; [the Pico's page](../pico.md)
has them all. An LED, a small light, sits with its resistor between that pin and ground, as [the first
blink](../guide/1-first-blink.md) shows.

The program, `blink.sml`:

```sml blink.sml
fun blink led =
  ( Pin.set (led, true)
  ; Process.sleep (Time.fromMilliseconds 250)
  ; Pin.set (led, false)
  ; Process.sleep (Time.fromMilliseconds 250)
  ; blink led )

fun main {led : Pin.output} = blink led
```

![A Raspberry Pi Pico with an LED at GP15, which is on](pictures/1-a-program-and-its-board-1.svg)

- The program begins at `main`. What stands in its braces is what it asks for: a pin that it can switch, under the name
  `led`. The project file has a line of that name, so `main` is handed the pin GP15, ready for use. A program that asks
  for nothing has `()` in the place of the braces.
- `blink` switches it on, waits, switches it off, waits, and calls itself. That is the `while True`.
- No number of a pin stands in the program, and nothing like `from machine import Pin`.

**Why it is so.** On another board the light is on another pin. Then the line in `blink.toml` changes, as in
`led = "P0"` for a micro:bit, and the program stays as it was tried. And whoever reads the first line of `main` knows
all that it can switch: a pin that nobody handed to it, it cannot reach.

**On a board of your own** the two files stand in a directory, and there you type `smlm run`. [The first
blink](../guide/1-first-blink.md) goes through it from the cable on.

**Change it:** let the light flash once a second. Put `50` in the place of the first `250`, and `950` in the place of
the second.

## Two lights

The Pico has a small light of its own, which the project file calls `LED`. (On a Pico W that light hangs on the radio's
chip, and no program can use it. Join a second LED there, and write its pin.) A second line, and the program can have
both:

```toml blink.toml
[devices]
led = "GP15"
small = "LED"
```

```sml blink.sml
fun swap (led, small, lit) =
  ( Pin.set (led, lit)
  ; Pin.set (small, not lit)
  ; Process.sleep (Time.fromMilliseconds 250)
  ; swap (led, small, not lit) )

fun main {led : Pin.output, small : Pin.output} = swap (led, small, true)
```

![The LED at GP15 is dark, and the small light on the Pico is on](pictures/1-a-program-and-its-board-2.svg)

`lit` is `true` or `false`, and each round hands the opposite to the next, so one light is on while the other is off.
[The next chapter](2-a-name-keeps-its-value.md) has more on such loops.

**Change it, and leave the program alone.** In `blink.toml`, let the two pins change places:

```toml from
led = "GP15"
small = "LED"
```

becomes

```toml to
led = "LED"
small = "GP15"
```

Now the small light begins. For the program nothing is different: it still switches `led` first.

**Break it:** take this line out of `blink.toml`:

```toml without
small = "LED"
```

```text
smlmc build: blink.toml:1:1: [devices] has no line for small, which the program takes: add small = "NAME", where NAME is the name that the board prints beside it, such as D7 or I2C0
```

`smlmc` is the compiler. It reads both files and holds them against each other, so a light that is missing does not show
as a light that stays dark. Put the line back.

What is handed over has a type as well. `Pin.output` is a pin to switch, and `Pin.input` one to read. In Python you may
write `led.value(1)`, and `1` means on. Try that here:

```sml from
  ( Pin.set (led, lit)
```

becomes

```sml to
  ( Pin.set (led, 1)
```

```text
smlmc build: blink.sml:2:13: type mismatch in the argument of `Pin.set`: expected Pin.output * bool, found Pin.output * int; a bool is `true` or `false`, or what a comparison gives, as `n > 0` does
2 |   ( Pin.set (led, 1)
                ^^^^^^^^
```

Read the first line up to the `;`: it wanted a pin and a `bool`, and found a pin and an `int`. The rest is a hint.

## What is harder than in Python

Two files for one light are more than one. With one pin you gain little. It pays with the second board, and when ten
pins have names that a reader understands.

What the compiler cannot know is whether the LED is really on GP15. A wrong wire is as dark here as in Python, and [When
it does not work](../guide/when-it-does-not-work.md) helps with that.

## All of it

[The project file](project-file.md) has every line that `blink.toml` can have, and [Every device](every-device.md)
everything that a program can ask for.

Next: [2. A name keeps its value](2-a-name-keeps-its-value.md)
