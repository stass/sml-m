# Reading the chip's temperature

Most chips have a temperature sensor inside. `Temperature.read` measures once and
answers thousandths of a degree Celsius: 23500 is 23.5 °C, and ~250 a quarter of a
degree below zero.

| Board | Entry | Step | Off by up to |
|---|---|---|---|
| nRF54L15-PDK, firmware built with Zephyr | `TEMPERATURE` | 0.25 °C | 5 °C, or 7 °C below -20 °C and above 70 °C |
| nRF52840 Dongle | `TEMPERATURE` | 0.25 °C | not known: read on the board, and compared with no thermometer |
| BBC micro:bit V2 | `TEMPERATURE` | 0.25 °C | not known: compared with no thermometer |
| Raspberry Pi Pico and Pico W | `TEMPERATURE` | 0.5 °C | many degrees: see [below](#on-a-pico-it-shows-a-change) |
| Raspberry Pi Pico 2 | `TEMPERATURE` | 0.5 °C | many degrees, in the same way |

It is the temperature of the chip and not of the room. The chip's own work warms it,
so it reads warmer than the air beside it, and warmer the more it has to do. Use it to
see a change, or to notice that a board gets hot.

A program names the sensor in what its entry takes, `{sensor : Temperature.sensor}`,
and the project file says which it is. Nothing is wired to the board:

```toml
[devices]
sensor = "TEMPERATURE"
```

## On a Pico it shows a change

The chip of a Pico, a Pico W or a Pico 2 measures a small voltage inside itself, and takes the
board's 3.3 V as its measure. Where that supply is a hundredth off, the answer is off by more
than 4 °C, and each chip's sensor differs from the next one's. So the number is **no room
thermometer**, and two boards on one table can be many degrees apart. What it shows well is a
change: whether the chip is warmer than it was a minute ago.

Single readings also jump from one to the next: on the one Pico W that was measured by some three
degrees either way, and on the one Pico 2 by half a degree, and now and then by six. This program
takes the mean of sixteen, a millisecond apart, and says it once a second, in thousandths of a
degree. `22345` is 22.3 °C:

```sml
fun sum (chip, 0) = 0
  | sum (chip, left) =
      ( Process.sleep (Time.fromMilliseconds 1)
      ; Temperature.read chip + sum (chip, left - 1) )

fun watch chip =
  ( Log.line (Int.toString (sum (chip, 16) div 16))
  ; Process.sleep (Time.fromSeconds 1)
  ; watch chip )

fun main {sensor : Temperature.sensor} = watch sensor
```

It does not ask whether the sensor answered; [the next section](#a-broken-sensor-reads-as-no-temperature)
says how.

For the temperature of a room, wire a [DHT22 or a BME280](climate.md).

## A broken sensor reads as no temperature

If the sensor does not answer in its time, `Temperature.read` answers ~2147483648,
the least number that an `int` can have, and no chip is that cold. There is no error
to handle. A program for which it matters asks before it uses the number:

```sml
val now = Temperature.read sensor
val known = now > ~100000
```
