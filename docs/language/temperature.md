# Reading the chip's temperature

Most chips have a temperature sensor inside. `Temperature.read` measures once and
answers thousandths of a degree Celsius: 23500 is 23.5 °C, and ~250 a quarter of a
degree below zero.

| Board | Entry | Step | Off by up to |
|---|---|---|---|
| nRF54L15-PDK, firmware built with Zephyr | `TEMPERATURE` | 0.25 °C | 5 °C, or 7 °C below -20 °C and above 70 °C |
| nRF52840 Dongle | `TEMPERATURE` | 0.25 °C | not known: read on the board, and compared with no thermometer |

It is the temperature of the chip and not of the room. The chip's own work warms it,
so it reads warmer than the air beside it, and warmer the more it has to do. Use it to
see a change, or to notice that a board gets hot.

A program names the sensor in what its entry takes, `{sensor : Temperature.sensor}`,
and the project file says which it is. Nothing is wired to the board:

```toml
[devices]
sensor = "TEMPERATURE"
```

## A broken sensor reads as no temperature

If the sensor does not answer in its time, `Temperature.read` answers ~2147483648,
the least number that an `int` can have, and no chip is that cold. There is no error
to handle. A program for which it matters asks before it uses the number:

```sml
val now = Temperature.read sensor
val known = now > ~100000
```
