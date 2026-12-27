# The BBC micro:bit V2: your own programs

This page takes you from a micro:bit V2 to a program of your own on it. You need to know
nothing about the language. The board gets SMLMicro's firmware once, by a file that you drag
onto its drive. After that `smlm run` loads a program over the same cable, `smlm stop` removes
it, and the program starts whenever the board gets power.

What was tried and what was not: the firmware was built and tested on computers. **Nobody has
run it on a micro:bit yet.**

It is for the V2, which has a speaker and a gold logo on the front. The V1 has too little
memory.

## What you need

- A micro:bit V2 and a USB cable that carries data.
- For the second example, an LED with a resistor of 220 ohms or more, and two crocodile clips.
- The programs `smlm`, `smlmc` and `smlm-verify` in one directory, and one of two firmwares:

| File | For |
|---|---|
| `microbit_ready.hex` | Programs without Bluetooth. Start with this one |
| `microbit_bluetooth.hex` | Programs with Bluetooth, which have to say how much memory they want |

There is no download yet, so these are made from a copy of this repository, with the tools that
[the Dongle's page](dongle.md#what-you-need) names. In the copy, on a Mac:

```sh
eval $(opam env)
make fetch fetch-zephyr BUILD="$HOME/smlmicro"
make stage-smlmc zephyr-microbit BUILD="$HOME/smlmicro" \
    CC="$(brew --prefix llvm)/bin/clang" \
    ARM_TOOLCHAIN="$HOME/toolchains/ATfE-23.1.0"
```

The firmwares are then in `~/smlmicro/zephyr`, and the programs in `~/smlmicro/bin`.

## Install the firmware

Plug the board in. A drive named MICROBIT appears. Drag `microbit_ready.hex` onto it. The light
beside the USB plug flickers, and the drive goes away and comes back. If a file FAIL.TXT is on it
then, it says what went wrong.

This removes the program that the board came with.
[The makers' page](https://microbit.org/get-started/user-guide/meet-the-microbit-program/) has
it as a file; drag that file onto the drive and the board is as it was.

## A heart on the LEDs

```sh
cp -R examples/heart my_heart
cd my_heart
smlm run
```

HELLO! moves over the 25 LEDs, and then a heart beats. `smlm stop` ends it and removes the program
from the board. The button on the back starts the program again from the beginning.

To show something of your own, change `large` and `small` in `heart.sml`, where `#` is a lit LED,
or the text in `LedGrid.scroll`, and run it again.

**How it works.** The LEDs have no pin each. They share ten: the one in row 2 and column 4 is lit
while `ROW2` is high and `COL4` is low. So a program lights one row after another, so fast that
you see them all at once. The part `LedGrid` at the top of `heart.sml` does that in a process of
its own, and the rest of the program only hands it pictures:

| | |
|---|---|
| `LedGrid.picture [".#.#.", ...]` | A picture, drawn row by row from the top |
| `LedGrid.set (p, x, y, true)` | The picture `p` with one more LED lit. `x` counts from 0 at the left, `y` from 0 at the top |
| `LedGrid.show p` | Puts it on the LEDs, where it stays |
| `LedGrid.clear ()` | Makes them dark |
| `LedGrid.scroll "HELLO!"` | Moves a text through once |
| `LedGrid.dark`, `LedGrid.width`, `LedGrid.height` | The picture with no LED lit; 5; 5 |

An LED is on or off; there is no half. To use the LEDs in another program, copy `LedGrid` from
`heart.sml`, and the ten pins and the first `[[process]]` table from `heart.toml`.

While a program has the LEDs, the contacts `P3`, `P4`, `P6`, `P7` and `P10` are not free: they are
the five columns.

## A marble that rolls

The board has a motion sensor of its own, and nothing has to be wired to it:

```sh
cp -R examples/marble my_marble
cd my_marble
smlm run
```

A dot lights in the middle. Tilt the board, and it rolls to the edge that is lowest; hold the
board level, and it stays where it is.

The sensor is a part on two wires inside the board. The project file names them `SENSORS`, and
the sensor by its address:

```toml
sensor = { at = "SENSORS", address = 0x19 }
```

[Sensors on two wires](language/i2c.md) has the rest, also for a part of your own: its data goes to
`P20` and its clock to `P19`, and the file says `at = "I2C"`.

## Blink

Clip the LED's long leg, through the resistor, to ring 0, and its short leg to GND. Then:

```sh
cp -R examples/blink my_blink
cd my_blink
```

In `blink.toml` change the pin to `P0`:

```toml
[devices]
led = "P0"
```

```sh
smlm run
```

The LED blinks.

## The names of the pins

| Name | What it is |
|---|---|
| `P0`, `P1`, `P2` | The rings 0, 1 and 2 |
| `P3`, `P4`, `P6` to `P10`, `P12` to `P16`, `P19`, `P20` | The narrow contacts, by the names that breakout boards print |
| `A`, `B` | The two buttons, which read `false` while pressed. With `pull = "up"` |
| `P5`, `P11` | The same two buttons, at the edge |
| `ROW1` to `ROW5`, `COL1` to `COL5` | The rows of the 25 LEDs from the top and their columns from the left, to be driven. The columns are `P4`, `P7`, `P3`, `P6` and `P10` under a second name |
| `TEMPERATURE` | The chip's own temperature |
| `BLUETOOTH` | The radio, in `microbit_bluetooth.hex` alone |

## Programs with Bluetooth

Bluetooth takes about a quarter of the board's memory. With `microbit_bluetooth.hex` a program
has to say how large its heap is, or it is refused, and `smlm` names the size that was too large.
Add this to the project file:

```toml
[[process]]
heap_space_bytes = 49152
```

`examples/thermometer`, `beacon` and `battery` then need nothing else, and `remote` needs
`led = "P0"`. Anybody nearby can connect to the board and use what the program offers.

`examples/heart` runs there too. It has a `[[process]]` table for each process already: write the
line into the last two of them, with 16384.

With `microbit_ready.hex` most programs need no such line. One with many processes may, and
`smlm` says so in the same way.

## When it does not work

- **No board found.** The cable may carry power alone. The drive MICROBIT must appear.
- **The drive is named MAINTENANCE.** The board was plugged in with its button held. Unplug it and
  plug it in again.
- **`smlm run` finds the port and hears nothing.** The firmware is not on the board, or a serial
  terminal has the port open.
