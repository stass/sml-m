# The BBC micro:bit V2: your own programs

This page takes you from a micro:bit V2 to a program of your own on it. You need to know
nothing about the language. The board gets SML/M's firmware once, by a file that you drag
onto its drive. After that `smlm run` loads a program over the same cable, `smlm stop` removes
it, and the program starts whenever the board gets power.

**Tried on the BBC micro:bit V2:** Programs loaded by `smlm run`, `heart` and `marble` among them, at whose lights nobody looked; its motion sensor; and with the file for Bluetooth a laptop heard `beacon` and read `battery`, and another board connected to `thermometer`.

The board said that these programs run. Not tried, or tried with no record of it: what the 25 LEDs show, by
eye; which way the marble rolls; the pins of the edge, the two wires `P20` and `P19` among them; the
buttons; a phone; and the drive that takes the file, since ours was written with a debugger's
program over the same cable. [The list](tried.md) has the rest.

It is for the V2, which has a speaker and a gold logo on the front. The V1 has too little
memory.

## What you need

- A micro:bit V2 and a USB cable that carries data.
- For the second example, an LED with a resistor of 220 ohms or more, and two crocodile clips.
- SML/M's directory for your computer: [Get SML/M](guide/1-first-blink.md#1-get-smlm). Open a terminal in it,
  and type this in every new window:

```sh
export PATH="$PWD/bin:$PATH"
```

Two files in its directory `firmware` are for this board:

| File | For |
|---|---|
| `smlmicro-0.1-dev-microbit.hex` | Programs without Bluetooth. Start with this one |
| `smlmicro-0.1-dev-microbit-bluetooth.hex` | Programs with Bluetooth, which have less memory for their data |

## Install the firmware

Plug the board in. A drive named MICROBIT appears. Drag
`smlmicro-0.1-dev-microbit.hex` onto it. The light
beside the USB plug flickers, and the drive goes away and comes back. If a file FAIL.TXT is on it
then, it says what went wrong. If the cable came out before the light was still, unplug the board,
plug it in, and drag the file again.

This removes the program that the board came with.
[The makers' page](https://microbit.org/get-started/user-guide/meet-the-microbit-program/) has
it as a file; drag that file onto the drive and the board is as it was.

## A heart on the LEDs

```sh
cp -R examples/heart my_heart
cd my_heart
smlm run
```

HELLO! moves over the 25 LEDs from right to left, in about five seconds. Then a heart lights and
stays, while the program beside it counts prime numbers without rest. `smlm stop` ends it and
removes the program from the board. The button on the back starts the program again from the
beginning.

To show something of your own, change the text between the quotes in `heart.sml` and run it again.
The LEDs have the letters, the digits and the signs `.,!?-+:/'`. Small letters appear as capitals.
A space is a gap, and so is anything else, such as `@` or `é`. Leave out `"` and `\`, which mean
something to the program itself.

Then change the picture, where `1` is a lit LED and `0` a dark one. A picture has five rows of five
characters. With any other the build stops and names the line where the picture is made.

**How it works.** The LEDs have no pin each. They share ten: the one in row 2 and column 4 is lit
while `ROW2` is high and `COL4` is low. So one row is lit after another, so fast that you see them
all at once. The library `grid` does that in a process of its own, and the rest of the program only
hands it pictures and texts:

| | |
|---|---|
| `Grid.picture ["01010", ...]` | A picture, drawn row by row from the top |
| `Grid.show (Services.screen, p)` | Sends the picture `p` to the process, which shows it until the next one. The answer is `Ok ()`; `Err Process.Full` when it has more pictures waiting than it has room for, so try again a moment later; or `Err Process.Closed` once it has ended |
| `Grid.scroll (Services.screen, "HELLO!")` | Moves the text through, in the place of what the LEDs showed, and returns once it is gone and they are dark. The next line of the program waits until then. An empty text makes them dark for a moment. The answer is `Ok ()`, or `Err Process.Closed` once the process has ended |

An LED is on or off; there is no half. To use the LEDs in another program, copy the line
`libraries = ["grid"]`, the ten pins and the last `[[process]]` table from `heart.toml`. The table's
`name = "screen"` is what the program calls `Services.screen`.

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
board level, and it stays where it is. Which way it rolls is not yet confirmed on a board: if
it climbs instead, please report it.

The library `lsm303agr` reads the sensor, which is a part of that name on two wires inside the
board. This program says how the board is held:

```toml
libraries = ["lsm303agr"]

[devices]
imu = { at = "INTERNAL", address = 0x19 }
```

```sml
fun main {imu : Lsm303agr.sensor} =
  let val {x, y, z} = Lsm303agr.acceleration imu in
    Log.line (Int.toString x ^ " " ^ Int.toString y ^ " " ^ Int.toString z)
  end
```

The three numbers are in thousandths of the earth's pull. A minus sign is written `~`.

| The board, held still | The line, or near it |
|---|---|
| Flat on the table, the LEDs up | `main: 0 0 ~1000` |
| Upright, on its right edge | `main: 1000 0 0` |
| Upright, on its bottom edge, where the contacts are | `main: 0 ~1000 0` |

- `Lsm303agr.acceleration` starts the sensor and waits for it, a fiftieth of a second each time.
- A program that reads faster starts it once, with `Lsm303agr.start imu`, and then reads with
  `Lsm303agr.read`. Each gives an `Err` where the sensor does not answer. `marble.sml` does so.
- `no LSM303AGR answers: ...` means that nobody has the address 0x19. The board's makers may fit
  another sensor one day, the FXOS8700CQ, which has another address and which no library reads.
  If your board says this line, please report it.

`examples/roll` makes [a game](language/games.md#a-game-that-you-tilt-on-the-microbit) of the marble.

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

## A snake

[`examples/snake_leds`](../examples/snake_leds/snake_leds.sml) is a game for the LEDs and the two buttons. The
snake goes on by itself, `A` turns it to its left and `B` to its right, and the LED that blinks is an apple:

```sh
cp -R examples/snake_leds my_snake
cd my_snake
smlm run
```

When the snake bites itself, the number of its apples goes by and the next game begins. [The page on
games](language/games.md#the-snake-on-a-microbit) tells how it is made. Nobody has played it on a board yet.

## The names of the pins

| Name | What it is |
|---|---|
| `P0`, `P1`, `P2` | The rings 0, 1 and 2 |
| `P3`, `P4`, `P6` to `P10`, `P12` to `P16`, `P19`, `P20` | The narrow contacts, by the names that breakout boards print |
| the same, with `Stream.reader` or `Stream.writer` | One end of a serial line, for a GPS module or a second board: [A serial line](language/serial.md) |
| `A`, `B` | The two buttons, which read `false` while pressed. With `pull = "up"` |
| `P5`, `P11` | The same two buttons, at the edge |
| `ROW1` to `ROW5`, `COL1` to `COL5` | The rows of the 25 LEDs from the top and their columns from the left, to be driven. The columns are `P4`, `P7`, `P3`, `P6` and `P10` under a second name |
| `TEMPERATURE` | The chip's own temperature |
| `BLUETOOTH` | The radio, with the file for Bluetooth alone |

## Programs with Bluetooth

Bluetooth takes about a quarter of the board's memory, so with the file for Bluetooth a
program has less for its data. A project file that says nothing about memory still works for
a program of up to about four processes: the board shares what it has among those that state
no heap, and gives none more than usual. A program that needs more than it got stops, and
`smlm run` then says how much this board had for it.

`examples/thermometer`, `beacon` and `battery` run as they are, and `remote` needs `led = "P0"`.
Anybody nearby can connect to the board and use what the program offers. `examples/heart` and
`examples/marble` run there too.

A size that the project file states is given exactly or not at all. A program that states more
than the board has is refused, and `smlm` says which line to make smaller. A program of more
than about four processes that states nothing can be refused too: there is no room for 8 KB of
heap each, the least that the board gives by itself. State smaller heaps, one `[[process]]`
table for each process, for example:

```toml
[[process]]
entry = "main"
heap_space_bytes = 4096
```

The file without Bluetooth has room for more processes, but not for any number.

## When it does not work

- **No board found.** The cable may carry power alone. The drive MICROBIT must appear.
- **The drive is named MAINTENANCE.** The board was plugged in with its button held. Unplug it and
  plug it in again.
- **`SML/M itself failed`.** Please report it. The board started again by itself
  and did not start your program. Type the same `smlm run` again.
- **Your program begins twice.** On a Mac this is normal, and nothing is broken. The board starts
  again whenever a program on the Mac lets go of the cable's serial port: `smlm run` does so when it
  is done, and a serial terminal when you close it. So `HELLO!` may begin, stop and begin again. To
  watch a program without a new start, leave the terminal open. Other computers were not tried.
- **`smlm run` finds the port and hears nothing.** The firmware is not on the board, or a serial
  terminal has the port open.
