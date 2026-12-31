# Measuring a distance

An HC-SR04 is the small board with two round metal eyes that many kits have. One eye sends
a sound too high to hear and the other listens for its echo. The library `hcsr04` turns the
time between the two into millimeters.

**Buy one that runs from 3.3 V.** Its shop page or data sheet says "3.3V~5V" (one sheet calls
it HC-SR04-33). Whichever you have, wire it to 3.3 V only, as [the wiring](#the-wiring) shows.

**These boards run this:** every board with an RP2040 or an RP2350, such as the Pico and the
Pico 2, and the micro:bit V2, the nRF52840 Dongle and the nRF54L15-PDK. It has
been tried with a real part on a Raspberry Pi Pico W: a kit's sensor on 3.3 V followed a hand
from 11 to 35 cm, and at 3 cm half of its readings were `NONE`, so keep things well beyond that.

## The program

```sml
fun main {sonar : Hcsr04.sensor} =
  case Hcsr04.millimeters sonar of
    SOME distance => Log.line (Int.toString distance ^ " mm")
  | NONE => Log.line "no echo"
```

The project file names the library, the pin for `Echo` (`line`) and the one for `Trig`:

```toml
libraries = ["hcsr04"]

[devices]
sonar = { at = "PULSES", line = "GP14", trigger = "GP15" }
```

`smlm run` puts it on the board and shows what it says, such as `main: 200 mm` or
`main: no echo`.

* `Hcsr04.millimeters sonar` measures once. It gives `SOME distance`, from 19 to 4001
  millimeters (the part's 2 cm to 4 m, give or take one), or `NONE`.
* A call takes from 60 to about 130 thousandths of a second. The first 60 are a pause that
  lets the last sound die away, so you need none of your own. Other processes run meanwhile.
* `NONE` does not say why. Nothing within 4 m, a thing closer than 2 cm, a soft or slanted
  thing and a loose wire all look the same. So the call does not wait for a sensor that is not
  there: it gives `NONE`, and the program goes on.

To go on measuring, let a function call itself. This is
[`examples/sonar`](../../examples/sonar/sonar.sml):

```sml
(* Says how far away the nearest thing is, about twice a second. *)
fun run sonar =
  ( case Hcsr04.millimeters sonar of
      SOME distance => Log.line (Int.toString distance ^ " mm")
    | NONE => Log.line "nothing in range"
  ; Process.sleep (Time.fromMilliseconds 500)
  ; run sonar )

fun main {sonar : Hcsr04.sensor} = run sonar
```

## The wiring

**Never join any of these parts to `VBUS` or another 5 V pin.** Its `Echo` can then send 5 V
into the board's pin, and that can destroy the board. A part at 5 V needs a level shifter or
two resistors, which this page does not teach.

A Raspberry Pi Pico or Pico 2, seen from above, with its USB socket up:

```text
                          USB
                    +----[___]----+
                    | 1        40 |   VBUS, 5 V: nothing here
                    |          39 |   VSYS, 5 V: nothing here
                    |          38 |------- GND --------> Gnd  of the part
                    |          37 |   3V3_EN: nothing here
                    |          36 |------- 3V3 --------> Vcc  of the part
Echo <------ GP14 --| 19          |
Trig <------ GP15 --| 20       21 |
                    +-------------+
```

| Leg of the part | Pin of the board | Where it is |
|---|---|---|
| `Vcc` | `3V3`, pin 36 | right side, fifth from the top |
| `Gnd` | `GND`, pin 38 (or 18) | right side, third from the top |
| `Echo` | `GP14`, pin 19 | left side, second from the bottom |
| `Trig` | `GP15`, pin 20 | left side, the bottom one |

`GP14` is a name, not a count: pin 14 is `GP10`. The names are printed under the board, so
count. `3V3` (`3V3(OUT)` in drawings of the Pico) is not its neighbor `3V3_EN`. Other boards
have these pins in other places.

On a micro:bit V2 the four wires go to the four large holes at its edge, and the project file
says `line = "P1", trigger = "P2"`:

| Leg of the part | Hole of the micro:bit |
|---|---|
| `Vcc` | `3V` |
| `Gnd` | `GND` |
| `Echo` | `1`, which the project file calls `P1` |
| `Trig` | `2`, which the project file calls `P2` |

On an nRF54L15-PDK `line` and `trigger` are `P1.11` and `P1.12`: the chip times pulses on no
other free pins, and `smlm run` says so of any that it refuses. As delivered that board's pins
work at 1.8 V, and a part at 3.3 V would send its pins more than they bear: set the board to
3.3 V first, with Nordic's program Board Configurator.

On a breadboard, the five holes beside one number on one side of the gap are joined to each
other and to nothing across the gap. A row that has a pin of the board in it belongs to that
pin, so a wire in another hole of the row is joined to the pin. Put each leg of the part into
a row of its own, one with no pin of the board in it.

Change wires only with the USB cable unplugged. A board starts whatever program it already
holds, which may drive these pins. So load this program with `smlm run` while no part is
joined, unplug, join the four wires, count the pins once more, and plug in.

A US-100 is another part for the same job. Wire its `Vcc` to `3V3` too, and pull off the
jumper on its back: by [Adafruit's description](https://learn.adafruit.com/ultrasonic-sonar-distance-sensors),
it then answers as an HC-SR04 does.

No data sheet that was read gives the voltage at `Echo`: that it is no higher than `Vcc` is
inferred from `Vcc` being the only supply. On a Pico W a kit's sensor has run so.

## When it finds nothing

1. Unplug and check the four wires against the table. `Trig` and `Echo` exchanged give the
   same `no echo`.
2. Plug in, `smlm run` the second program, and hold a book flat 30 cm in front of the part: about 300 mm.
3. Only then, if it still finds nothing or is far off: the part is probably the older sort
   that needs 5 V. Do not try it at 5 V; buy one that runs from 3.3 V.
