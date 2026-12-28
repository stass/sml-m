# A serial line

A GPS module, a second board and many older parts talk over a serial line: one wire for what
the board hears, one for what it says, and ground. Each direction is a device of its own. A
`Stream.reader` hears and a `Stream.writer` says, and a program that only listens names only
the reader.

[`examples/gps`](../../examples/gps/gps.sml) lights an LED while a GPS module knows its place.

## The project file

```toml
[devices]
gps = "P1"
led = "P0"
```

This is for a micro:bit V2: the module's TX goes to `P1`, its GND to GND, its supply to 3V, and
an LED with its resistor to `P0`. A line has 9600 bits a second, a **baud** of 9600, where
nothing else is said. A module that is faster or slower needs its speed there:

```toml
gps = { at = "P1", baud = 57600 }
```

For a line in both directions, name both halves, with the same speed:

```toml
module_in = { at = "P1", baud = 57600 }
module_out = { at = "P2", baud = 57600 }
```

The part's TX goes to the pin of the reader, and its RX to the pin of the writer. **Use 3.3 V,
never 5 V**: these boards do not bear a line that rises to 5 V.

## Which pins, and which speeds

| Board | Reader | Writer | Lines | Speeds |
|---|---|---|---|---|
| micro:bit V2 | any of `P0` to `P4`, `P6` to `P10`, `P12` to `P16`, `P19`, `P20` | the same | one | those of the list below |
| nRF52840 Dongle | any pin at its edge | the same | one | those of the list below |
| Raspberry Pi Pico | `GP5` and others | `GP4` and others | two | any from 300 on |

Another board with the Pico's chip or the Pico 2's has them under its own names. `smlm` says so
where a pin has no such half.

The chip of the micro:bit V2 and of the Dongle makes these speeds and none between: 1200, 2400,
4800, 9600, 14400, 19200, 28800, 31250, 38400, 56000, 57600, 76800, 115200, 230400, 250000,
460800, 921600 and 1000000. A project file with another one is refused before the program
starts. 921600 is really 941,176 there, 2 percent fast, which not every part follows.

## When bytes are lost

`Stream.take` answers `Err (Stream.Take.Lost n)` where about `n` bytes are missing: the program
was too slow to take them, or the wire was disturbed. What follows is whole again. On the
micro:bit V2 and the Dongle a disturbed byte takes up to about 40 good ones around it along, so
a program has to know a damaged message by a sum over it, as `examples/gps` does.

A line of the micro:bit V2 or the Dongle has been tested on a computer against a stand-in for
the chip. No real part has been tried on any board yet.
