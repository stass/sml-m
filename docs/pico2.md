# Raspberry Pi Pico 2 pinout

Lay the board down with its USB socket at the top and its parts facing you. Pin 1 is at the top left. Count down the
left side to 20, go across to 21 at the bottom right, and count up to 40 beside the socket. **Each pin has the name and
the place that it has on a [Pico](pico.md)**, so what was wired for a Pico fits, but for
[a button that needs a pull down](#what-to-write-for-a-pin). A program uses the name, never the number.

![The 40 pins of the Pico 2 from above, each with its number and its name; the two tables below say the same](pictures/pico2_pins.svg)

| In the picture | What it is |
|---|---|
| A name on a pale ground | A pin for your program: a light, a button, a sensor |
| A name on red | It gives power, or takes it. Look twice before you join a wire |
| A name on black, and a hole with corners | `GND` or `AGND`, ground. It closes every circuit |
| A name in a broken line | Leave it free |
| `SDA`, `SCL` | The two wires of I2C, where most programs have them |
| `SCK`, `MOSI`, `MISO` | The clock, the data out and the data in of SPI |
| `TX`, `RX` | A serial line: this pin sends, or this pin receives |
| `A0`, `A1`, `A2` | The pin can measure a voltage |

## The names are printed on the underside

Turn the board over as you turn a page, with the socket still at the top: now pin 1 is at the **right**.

![The underside of the Pico 2: pin 1 at the top right, pin 40 at the top left](pictures/pico2_pins_below.svg)

At each end three names stand closer together than their holes, and the name beside the second hole belongs to the
first. Count the holes there: the third from each end is ground, and has corners.

## Each pin

Every pin whose name begins with `GP` can switch a light, read a button, dim a light or turn a servo with a wave, light
a strip of color LEDs, hear a sensor that answers in pulses, and be one end of a serial line. The tables say which end,
and what a pin has beside that.

### The left side, from the top

| Pin | Name | What it has of its own | On I2C | Shares its wave with |
|---|---|---|---|---|
| 1 | **GP0** | serial line 1, sends | SDA, with `GP1` | `GP1`, `GP16`, `GP17` |
| 2 | **GP1** | serial line 1, receives | SCL, with `GP0` | `GP0`, `GP16`, `GP17` |
| 3 | **GND** | Ground. Each part needs a way to one of these | | |
| 4 | **GP2** | serial line 1, sends | SDA, with `GP3` | `GP3`, `GP18`, `GP19` |
| 5 | **GP3** | serial line 1, receives | SCL, with `GP2` | `GP2`, `GP18`, `GP19` |
| 6 | **GP4** | serial line 2, sends | SDA, with `GP5` | `GP5`, `GP20`, `GP21` |
| 7 | **GP5** | serial line 2, receives | SCL, with `GP4` | `GP4`, `GP20`, `GP21` |
| 8 | **GND** | Ground. Each part needs a way to one of these | | |
| 9 | **GP6** | serial line 2, sends | SDA, with `GP7` | `GP7`, `GP22` |
| 10 | **GP7** | serial line 2, receives | SCL, with `GP6` | `GP6`, `GP22` |
| 11 | **GP8** | serial line 2, sends | SDA, with `GP9` | `GP9`, `LED` |
| 12 | **GP9** | serial line 2, receives | SCL, with `GP8` | `GP8`, `LED` |
| 13 | **GND** | Ground. Each part needs a way to one of these | | |
| 14 | **GP10** | serial line 2, sends | SDA, with `GP11` | `GP11`, `GP26`, `GP27` |
| 15 | **GP11** | serial line 2, receives | SCL, with `GP10` | `GP10`, `GP26`, `GP27` |
| 16 | **GP12** | serial line 1, sends | SDA, with `GP13` | `GP13`, `GP28` |
| 17 | **GP13** | serial line 1, receives | SCL, with `GP12` | `GP12`, `GP28` |
| 18 | **GND** | Ground. Each part needs a way to one of these | | |
| 19 | **GP14** | serial line 1, sends | SDA, with `GP15` | `GP15` |
| 20 | **GP15** | serial line 1, receives | SCL, with `GP14` | `GP14` |

### The right side, from the top

| Pin | Name | What it has of its own | On I2C | Shares its wave with |
|---|---|---|---|---|
| 40 | **VBUS** | 5 V from the USB cable. It feeds a small servo or a short strip. Never join it to a GP pin | | |
| 39 | **VSYS** | What the board runs from. A battery of 1.8 to 5.5 V can feed the board here while no USB cable is in it | | |
| 38 | **GND** | Ground. Each part needs a way to one of these | | |
| 37 | **3V3_EN** | Not a supply: joined to GND it turns the board off. Leave it free | | |
| 36 | **3V3** | 3.3 V out, for sensors, screens and knobs: less than 300 mA for all of them together | | |
| 35 | **ADC_VREF** | What a voltage at GP26, GP27 and GP28 is measured against. Leave it free | | |
| 34 | **GP28** | reads a voltage; also called `A2`; serial line 1, sends | | `GP12`, `GP13` |
| 33 | **AGND** | Ground too, the best one for a knob at GP26, GP27 or GP28 | | |
| 32 | **GP27** | reads a voltage; also called `A1`; serial line 2, receives | SCL, with `GP26` | `GP10`, `GP11`, `GP26` |
| 31 | **GP26** | reads a voltage; also called `A0`; serial line 2, sends | SDA, with `GP27` | `GP10`, `GP11`, `GP27` |
| 30 | **RUN** | Joined to GND for a moment it starts the board again. Otherwise leave it free | | |
| 29 | **GP22** | serial line 2, sends | | `GP6`, `GP7` |
| 28 | **GND** | Ground. Each part needs a way to one of these | | |
| 27 | **GP21** | serial line 2, receives | SCL, with `GP20` | `GP4`, `GP5`, `GP20` |
| 26 | **GP20** | serial line 2, sends | SDA, with `GP21` | `GP4`, `GP5`, `GP21` |
| 25 | **GP19** | SPI, data out; serial line 1, receives | SCL, with `GP18` | `GP2`, `GP3`, `GP18` |
| 24 | **GP18** | SPI, clock; serial line 1, sends | SDA, with `GP19` | `GP2`, `GP3`, `GP19` |
| 23 | **GND** | Ground. Each part needs a way to one of these | | |
| 22 | **GP17** | serial line 1, receives | SCL, with `GP16` | `GP0`, `GP1`, `GP16` |
| 21 | **GP16** | SPI, data in; serial line 1, sends | SDA, with `GP17` | `GP0`, `GP1`, `GP17` |

- **Shares its wave with:** of these pins and this one, only one at a time dims a light, turns a servo or plays a tone.
  `smlm run` refuses a second. For everything else they are free. `LED` is the light on the board.
- **On I2C:** a program has one such pair, and many parts on it, each with its own address.
- **Serial line:** there are two, and a program has one pin that sends and one that receives on each.

## What to write for a pin

The lines of the project file are the Pico's, for every part: [the table](pico.md#what-to-write-for-a-pin) has them, and
each leads to a page with the wiring. One differs. **For a button take `pull = "up"`, and not `"down"`,** with the button
between the pin and `GND`. A pin of a chip of revision A2 cannot hold itself low: `smlm run` takes the line without a
word, and once pressed the button can seem pressed for ever. A line of `pull = "none"`, with a resistor of your own from
the pin to `GND`, needs one of 8.2 kohm or less there; the usual 10 kohm can fail. On such a chip the first printed line
is `RP2350A0A2`.

## What can break the board

- **A `GP` pin gets 3.3 V at the most.** A part that runs on 5 V may send 5 V back. So feed it from `3V3`, pin 36,
  unless its page here says `VBUS`.
- **`VBUS` is 5 V, and `VSYS` nearly that, while the USB cable is in.** Take out the cable, and the battery if there is
  one, before you move a wire.
- **Never feed the board twice.** While the USB cable is in, a battery at `VSYS` needs a Schottky diode in its own wire.
- **A lithium battery needs a protection of its own** against charging and emptying it too far and against a short
  circuit. Without one it can catch fire.
- **`3V3_EN` is not `3V3`.** It is the hole beside it, and joined to ground it turns the board off.

The [rest of the Pico's list](pico.md#what-can-break-the-board), on LEDs, resistors and motors, is true here too.

## Pico or Pico 2

| | Pico | Pico 2 |
|---|---|---|
| The 40 pins | The same | The same |
| The chip | RP2040 | RP2350, faster and with twice the memory |
| Pins for a serial line | 13 of them | Each `GP` pin |
| `pull = "down"` for a button | Works | Does not work on a chip of revision A2 |
| The longest period of a wave | 133 thousandths of a second | 111 |
| SML/M's file | `smlmicro-0.1-dev-pico.uf2` | `smlmicro-0.1-dev-pico2.uf2` |

The Pico 2 W, which has a radio, is another board and has no file yet.

## The first program

You need the board, a USB cable that carries data, and SML/M's directory for your computer:
[Get SML/M](guide/1-first-blink.md#1-get-smlm). Nothing has to be wired.

**Put SML/M on the board, once.** Unplug the board. Hold its button BOOTSEL down, plug the cable in, and let go. The
board now waits for a file. In the terminal, in SML/M's directory, type this. Every new window needs the first line again:

```sh
export PATH="$PWD/bin:$PATH"
picotool load -v -x firmware/smlmicro-0.1-dev-pico2.uf2
```

It ends by saying that the board was restarted. This removes whatever was on the board. If the cable came out on the
way, do all of it again. The board also shows itself as a drive named `RP2350`, and dragging the file onto that is meant
to do the same. **Take no other board's file:** this board would take that of an Interstate 75 W too, and use its pins
wrongly. If the board no longer shows itself after a cable came out, read
[the last part of this page](#if-the-button-no-longer-wakes-the-board).

**Make a directory for the program:**

```sh
cd ~
smlm new blink
cd blink
```

**Say which pin the light is on.** `blink.toml` names a pin of another board. Write `"LED"` there, the light on the
board itself:

```toml
[devices]
led = "LED"
```

**Type `smlm run`.** It builds the program and puts it on the board. The light goes on and off twice in every second.
Ctrl-C ends `smlm`, and the light goes on blinking. From now on the program starts whenever the board gets power, and
`smlm stop` takes it off.

For an LED of your own, wire it [as the guide shows](guide/1-first-blink.md#3-join-the-light) and write the name of its
pin. The other pages of [the guide](guide/README.md) are for this board too.

**Tried on the Raspberry Pi Pico 2:** `blink` runs with either of the board's two files. With nothing wired, tests measured its waves, its analog inputs and the signal for a strip of LEDs. Nobody has watched a light on it yet.

So nobody has joined a knob, a strip or a servo to one: what this page says that you will see is what the same steps do
on a Pico. [The list](tried.md) has every board. If something else happens, please report it.

## Dim a light, read a knob, color a strip

**The light on the board grows bright and dark again.** Put this into `blink.sml`, and leave `"LED"` in `blink.toml`:

```toml
[devices]
led = "LED"
```

```sml
fun fade (led, high, step) =
  ( ignore (Pwm.set (led, 1000000, high))
  ; Process.sleep (Time.fromMilliseconds 20)
  ; if high + step < 0 orelse high + step > 1000000
    then fade (led, high, ~step)
    else fade (led, high + step, step) )

fun main {led : Pwm.output} = fade (led, 0, 20000)
```

[Waves](language/every-device.md#waves) says what the numbers are.

**A knob makes an LED as bright as it is turned.** In SML/M's directory:

```sh
cp -R examples/dimmer ~/my_dimmer
cd ~/my_dimmer
```

Its `dimmer.toml` says what to wire, to `GP26` and `GP15`. [Reading a voltage](language/analog.md) has more about knobs.

**A rainbow runs along a strip of color LEDs.** In SML/M's directory:

```sh
cp -R examples/rainbow ~/my_rainbow
cd ~/my_rainbow
```

In `rainbow.toml` write `"GP15"` for `"D5"`, and how many LEDs your strip has:

```toml
libraries = ["strip"]

[devices]
strip = { at = "GP15", pixels = 30 }
```

Read first [what a strip takes for its supply](language/color-leds.md#power).

**The chip's own temperature** needs no wire either: [that page](language/temperature.md) has the program. The number can
be many degrees off, so it shows whether the chip gets warmer, and not how warm your room is.

## What a wave can be

- **Eight waves go on at once**, each on a pin of another group of the tables. So the light on the board cannot be dimmed
  while `GP8` or `GP9` has a wave.
- **The longest period is 111409500 nanoseconds**, 111 thousandths of a second. A servo wants 20.
- **A few pulses that a Pico makes are too short here.** `Pwm.set (lamp, 500000, 5)`, five nanoseconds
  of every half thousandth of a second, is `Ok ()` on a Pico and `Err Pwm.Set.Range` on a Pico 2, and a
  pause as short as that likewise. No eye sees such a pulse. A `high` of `0` and one of the whole
  period are always fine. If you compute the one between them, keep it at least 10 nanoseconds and a
  thirty-thousandth of the period away from both, and either board takes it.

## What the pins do while the board starts again

- **`smlm run` and `smlm stop` start the chip again.** From then until your program sets it, each pin is
  low, with no more than a weak pull inside the chip, also where the line says `end = "hold"`. So an
  LED on a pin goes out for the seconds that a load takes. A strip keeps its last picture as long as it has
  its supply, since each of its LEDs remembers its color.
- **If SML/M itself hangs, each pin stays as it was for up to about eight seconds.** A motor that runs
  goes on running. Then the chip's watchdog starts it again, and the pins are low. Your program does not
  go on: the board waits, as it does for a file. Unplug it and plug it in, and the program starts
  again. This should never happen. It was made to happen for a test, on one Pico 2 whose chip is of
  revision A2. So give a motor or a heater that could hurt somebody
  [a protection of its own](language/when-your-app-ends.md).

## What the chip has and SML/M does not use

| The chip has | A program gets |
|---|---|
| Two I2C buses | One, on a pair of your choice |
| Two SPI buses, on several pins | One, on `GP16`, `GP18` and `GP19` |
| Two waves for each counter, with one period | One for each counter: up to eight at once |
| State machines that you can program (PIO) | None for programs of your own. SML/M makes the signals of a strip and the pulses of a sensor with them |
| A fast sender for pictures (HSTX), at `GP12` to `GP19` | Nothing |
| A second core | Nothing: it sleeps |

**The file with `-riscv` in its name.** The chip has two kinds of processor cores and starts one of them. SML/M runs on
either, with the same programs and project files. Take the file without `-riscv`. The other is for whoever wants to see
RISC-V at work.

## When it does not work

| What you see | What to look at |
|---|---|
| `No board found.` | Another cable. Then hold BOOTSEL while you plug the board in, and type `smlm run`: this works whatever your program does |
| `This board does not run SML/M yet.` | Put SML/M on it, with the file for this board. The chip passes over a file for another chip without a word |
| A button seems pressed for ever | Its line says `pull = "down"`, and the chip is of revision A2. Take `"up"`, with the button between the pin and `GND` |
| `smlm run` refuses a second servo or buzzer | The two share a wave. Take a pin of another row of the table |
| The board goes dead when a part is joined | Pin 37 taken for pin 36, or a wire from a supply to ground |
| Still nothing | Put SML/M on the board again. It then has no program; your files on the computer are not touched |

The other messages are in [When it does not work](guide/when-it-does-not-work.md), and so is
[more than one board](guide/when-it-does-not-work.md#more-than-one-board) on the computer.

## If the button no longer wakes the board

Chips of revision A2 have a fault in the part of the chip that
starts it (Raspberry Pi calls it erratum RP2350-E22). If the board's memory holds a certain
broken chain of firmware markers, the chip stops before it can show itself to the computer,
even with the button held. Raspberry Pi says that revision A3 fixed this.

Putting SML/M on a board is not expected to leave such a chain, wherever the cable comes out
between two writes, if the board's memory was empty before, held SML/M, or held a firmware
made with Raspberry Pi's tools for C programs (MicroPython's is one). This was checked in a
model of the chip's start on a computer, not by pulling cables out of boards.

It is not ruled out for a board whose memory held before:

- a firmware of another or unknown make;
- a firmware that `picotool` sealed, if the cable comes out in the middle of one write or
  erase;
- a second copy of a whole firmware far up in the memory, or a program that holds the same
  bytes, again if the cable comes out in the middle of one write or erase;
- a partition table, which the model does not cover.

The model does not cover a chip whose one-time memory was written either. And what an older
firmware leaves behind it, below a newer one, cannot be ruled out by counting: none of the
orders that we tried stops the chip.

**If it happens:** first try another cable and another port, with the button held while you
plug the board in. If the board still does not show itself, its memory can only be erased with
a debug probe, a second small device wired to the board's debug contacts. We have not tried
this and give no steps for it; please report it.
