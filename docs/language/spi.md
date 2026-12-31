# Parts on an SPI bus

Many converters, card readers, sensors and small screens are wired to a board by SPI. It
takes four lines beside power and ground: a clock, data out of the board, data into the
board, and a **select** line. All parts share the first three. Each part has a select line
of its own, and it listens only while that line is low.

**Seven boards have an SPI bus on their pins**: the Raspberry Pi Pico (and Pico W), the
Raspberry Pi Pico 2, the Adafruit KB2040, the Adafruit Feather RP2040 DVI, the BBC
micro:bit V2, and Nordic's nRF52840 Dongle and nRF54L15 board. The LilyGO T-Deck has one
inside the board, for its own [screen](../t-deck.md#5-draw-on-the-screen), at which
nothing of this page can be wired. Any other board refuses a program of this page and says
that it has no SPI bus, and `smlm` cannot run one on your computer. The bus has been
tested on a Raspberry Pi Pico W and on a micro:bit V2, with nothing wired to it. On a
T-Deck Plus its screen shows what a program draws. Nobody has tried it on the other
boards, or with a part that a person wired.

[`examples/dial`](../../examples/dial/dial.sml) reads a knob through an MCP3008, a
converter that turns a voltage into a number, and makes an LED as bright as the knob is
turned up.

## Wiring

You need an MCP3008 (the 16-pin chip), a potentiometer of about 10 kohm as the knob, an LED
with a resistor of about 330 ohms, a resistor of about 10 kohm and a capacitor of 1 µF. The
pin numbers are those of Microchip's data sheet of the MCP3004/3008 (DS21295D).

| MCP3008 pin | Wire it to |
|---|---|
| 16 VDD (power) | 3V3 |
| 15 VREF (the voltage that reads as the most) | 3V3 |
| 14 AGND, 9 DGND (grounds) | GND |
| 13 CLK | the bus's clock |
| 12 DOUT (data out of the part) | the bus's data into the board |
| 11 DIN (data into the part) | the bus's data out of the board |
| 10 CS/SHDN (select) | `GP17`, and through the 10 kohm resistor to 3V3 |
| 1 CH0 (first input) | the middle leg of the knob |

Wire the two outer legs of the knob to 3V3 and GND. Put the capacitor between pins 16 and 9,
close to the chip. Wire the LED from `GP15` through its resistor to GND, with the LED's long
leg towards `GP15`. `GP15` and `GP17` are pin names of a Raspberry Pi Pico. On another
board, use the names that are printed on it.

The clock and the two data lines are three fixed pins of the board:

| Board | Clock | Data out of the board | Data into the board |
|---|---|---|---|
| Raspberry Pi Pico, Pico W and Pico 2 | `GP18` | `GP19` | `GP16` |
| Adafruit KB2040 | `SCK` | `MOSI` | `MISO` |
| Adafruit Feather RP2040 DVI | `SCK` | `MO` | `MI` |
| BBC micro:bit V2 | `P13` | `P15` | `P14` |
| Nordic nRF52840 Dongle | `0.13` | `0.15` | `0.17` |
| Nordic nRF54L15 board | `P2.06` | `P2.08` | `P2.09` |

Parts name their pins from their own side, so the part's "in" goes to the board's "out".

**Use 3.3 V, never 5 V.** The MCP3008 runs on either, but fed with 5 V it drives its data
line to 5 V, which a 3.3 V board does not bear.

**Put a resistor on each part's select line, up to 3V3.** While the board starts, and while
no program on it names the part, nothing holds that line. A part whose select line floats
may think that it is meant, and answer while another part is talking. The resistor keeps it
out. Do this for every select line that you wire.

## The project file

```toml
[devices]
knob = { at = "SPI", select = "GP17" }
led = "GP15"
```

| Key | What it says | Where you leave it out |
|---|---|---|
| `at` | The bus. It is called `SPI` | You must state it |
| `select` | The pin of the part's select line, by the name printed on the board | You must state it |
| `rate` | The fastest clock that the part and your wires bear, in hertz | 1000000 (1 MHz) |
| `mode` | The clock's mode, 0 to 3, as the part's data sheet numbers it | 0 |

`rate` is a ceiling: the board takes the fastest clock that it can make and that is not above
it. Use a lower one if long wires give wrong bytes. A board also has a slowest clock, and
refuses a line below it: 100 kHz on the Raspberry Pi and Adafruit boards (write
`rate = 100000`), 125 kHz on the micro:bit and the Dongle, and 127 kHz on the nRF54L15 board
(write `rate = 127000`). The fastest that they make is 15.6 MHz, 18.75 MHz on the Pico 2, and
8 MHz on the three boards with a Nordic chip, whatever a line states. An MCP3008 bears
1.35 MHz at 2.7 V and 3.6 MHz at 5 V, and it works in mode 0 and in mode 3, so the line above
needs neither key.

Two parts are two lines with `at = "SPI"` and two select pins. Each keeps its own `rate` and
`mode`. The two cannot share a select pin, and `smlmc` refuses a file where they do. A pin
that is a select is nothing else: your program cannot drive it, and a load that gives it to
an LED or a button too is refused. Only the board's SPI driver moves it.

Four pins cannot be a select: `P1.10` and `P1.14` of the nRF54L15 board, which are also `LED1`
and `LED3`, and the colors of the Dongle's `LD2`. The board dims the light on them, and by that
their level changes late. `smlm` refuses the program and names the pin.

## The program

```sml
datatype message = Tick | Answered

(* An MCP3008 that is sent 0x18 converts its first input and answers in ten bits. *)
fun ask knob = Spi.exchange (knob, 2, fn w => Buffer.buildInto (w, <<0x18:u8>>))

fun level (reply : bytes) =
  case reply of <<_:u1, 0:u1, value:u10, _:u4>> => SOME (U16.toInt value) | _ => NONE

fun follow (knob, led, inbox) =
  ( case Process.receive inbox of
      Tick => ignore (ask knob)
    | Answered =>
        ( case Spi.answer (knob, level) of
            Ok (SOME value) => ignore (Pwm.set (led, 1023000, value * 1000))
          | _ => () )
  ; follow (knob, led, inbox) )

fun main ({knob : Spi.device, led : Pwm.output}, inbox) =
  ( Process.watch (knob, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromMilliseconds 20, Tick)
  ; follow (knob, led, inbox) )
```

[Bytes](bytes.md) explains what stands between `<<` and `>>`.

`main` asks to be told of every answer, has a `Tick` sent to itself every 20 ms, and waits.
At a `Tick` it asks the converter. At `Answered` it reads the reply and sets the LED. The
number goes from 0 (the knob at GND) to 1023 (at 3V3).

`0x18` is the question, as the data sheet lays it out: three zeros, a start bit, a one for
"one input against ground", and the number of the input in three bits. So `0x19` asks the
second input, `0x1A` the third, up to `0x1F` for the eighth. The reply is two bytes: a bit
that means nothing, a zero, the ten bits of the answer, and four bits more. The pattern in
`level` takes the ten bits, and only where the second bit is a zero.

## Asking a part

A part takes its time, so a program asks, does something else, and is told when there is an
answer.

- `Spi.exchange (part, count, write)` sends the bytes that `write` puts together, then
  reads `count` bytes back. The board sends zeros while it reads. What the part sends while
  the board is still sending is thrown away. `Ok ()` says that the exchange is taken on, not
  that it is done.
- `Process.watch (part, inbox, Answered)` asks once, at the start, for a message at every
  answer. A first message comes at once, before any answer: `Spi.answer` is `Empty` then, and
  the program goes on waiting.
- `Spi.answer (part, read)` takes the answer, and `read` sees its bytes.

The part's select line is low for the whole of one exchange, and high the rest of the time.
So if a part wants a command and its data under one select, send them in one exchange. An
exchange that is on the wire when your program stops is finished, whole. One that was still
waiting never starts.

`count` may be 0, to only send, and `write` may send nothing, to only read.

One exchange carries at most as many bytes as the bus has **room** for, in each direction.
The room is a figure of the board. On these boards it is 256 bytes, and the bus takes three
parts. A part takes 320 bytes of your program's memory.
Only the parts that your program names take memory: a program without SPI gives none of its
memory to parts. What is longer than the room goes in several exchanges.

## A second line, such as a screen's data or command

Many small screens have one more line that says whether the bytes are a command or data.
That line is an ordinary pin, a `Pin.output` beside the screen. Tell the project file to keep
its level when the program ends, because the last exchange may still be on the wire:

```toml
[devices]
screen = { at = "SPI", select = "GP20" }
dc = { at = "GP21", end = "hold" }
```

Set the pin only inside the `write` function of the screen's own exchanges. The board calls
`write` only while nothing of the screen is on the wire or waiting, so the pin changes between
two exchanges and never in the middle of one:

```sml
(* dc is the screen's data or command line, low for a command. *)
fun command (screen, dc, byte : U8.word) =
  Spi.exchange (screen, 0, fn w =>
    ( Pin.set (dc, false)
    ; Buffer.buildInto (w, <<byte:u8>>) ))
```

Nothing stops you from setting the pin elsewhere. If you do, bytes that are still on the way
may go out with the wrong level, and only your screen is harmed. Each such exchange has an
answer too, so take it with `Spi.answer` before you send the next.

## When it does not work

SPI has no way for a part to say "I am here". A part that is missing, has no power or is
not selected gives you a reply of all ones, all zeros or anything else, with no error.

| What you see | What to look at |
|---|---|
| The LED stays dark | First the LED: its long leg towards `GP15`, on the pin that the project file names. Then the part: power and ground, `CS/SHDN` on the select pin, the clock, the two data lines (not swapped) and the knob's middle leg on `CH0`. A reply of all zeros reads as 0, and one of all ones is turned down by the pattern, which leaves the LED as it was |
| The LED keeps one brightness whatever you turn | The knob: its middle leg on `CH0`, its outer legs on 3V3 and GND. Then the part's wires, as above |
| The numbers jump or are wrong | Shorter wires, a lower `rate`, the capacitor |
| `Spi.Answer.Empty` | Nothing: there is no answer yet. The first message of a watch always meets it |
| `Spi.Answer.Unavailable` | The board's SPI hardware reported a failure. Nobody knows what reached the part, so send again only what may be sent twice |
| `Spi.Exchange.Busy` | The last exchange has no answer yet, or its answer was not taken |
| `Spi.Exchange.TooLarge` | `count` is above the room, or below 0 |
| `Spi.Exchange.Callback` | The `write` function failed, for one because its bytes did not fit the room. Nothing was sent |

If your own part is silent, look in its maker's data sheet for the mode, the fastest clock and
what it wants to be sent. A part that has no select line, such as an APA102 strip, cannot be
used on this bus.
