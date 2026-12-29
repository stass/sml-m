# Measuring light

A VEML7700 is a small sensor that tells how bright it is, as an eye sees it, in lux. It is sold on
a board of its own by several shops. The library `veml7700` reads it.

**It has not been tried with a real part.** The library follows its maker's data sheet and note, and
was tested against a part that a program plays. If you have one, tell us what it says.

**These boards run this:** every board with an [I2C bus](i2c.md#the-project-file).

## The program

```sml
fun main {light : Veml7700.sensor} =
  Log.line (Int.toString (Veml7700.lux light) ^ " lx")
```

The project file names the library and the bus:

```toml
libraries = ["veml7700"]

[devices]
light = { at = "I2C", address = 0x10 }
```

`smlm run` puts it on the board and shows what it says, such as `main: 312 lx`.

* `Veml7700.lux light` is the light in whole lux, from 0 to 140000.
* **The call waits for the sensor**, a quarter of a second for a measurement. Where no sensor answers it
  says one line, such as `main: no light sensor answers: look at its four wires`, and asks again
  each second until one does. Then the program goes on by itself.

| Lux, about | Where |
|---|---|
| 0 | A dark room |
| 100 to 300 | A room in the evening, with its lamps on |
| 500 | A desk that is lit to work at |
| 10000 | Outside, in the shade |
| 100000 | In the sun |

[`examples/daylight`](../../examples/daylight/daylight.sml) switches a lamp on when it gets dark.

## A program with other work

`Veml7700.read light` measures once and never waits for a sensor that is not there: it gives
`Ok lux`, or an `Err` that the program can match or say:

```sml
fun main {light : Veml7700.sensor} =
  case Veml7700.read light of
    Ok lux => Log.line (Int.toString lux ^ " lx")
  | Err error => Log.line (Veml7700.explain error)
```

## The wiring

Use 3.3 V, never 5 V. The four wires are those of [every part on this bus](i2c.md#wiring): `VCC` or
`VIN`, `GND`, `SDA` and `SCL`. The address is always 0x10.

## When it does not work

| The plain call says | `read` gives | What to look at |
|---|---|---|
| `no light sensor answers: ...` | `Err NoAnswer` | The four wires: one is loose, or `SDA` and `SCL` are exchanged |
| `the light sensor's wires fail: ...` | `Err Bus` | A wire touches another or is held low |
| `the part that answers is no VEML7700, or loses its power: ...` | `Err Unexpected` | The name on the board. If it is the right one, its power wire; or there is more light than it can tell, as from a lamp held against it |

## What its maker says

* Above some 1000 lx the sensor counts too little, by a curve that is the same for all of them. The
  library corrects it, as the maker's note asks, which says that this is good to some 100000 lx.
* A step of the sensor is half a lux, so in the dark the number goes 0, 1, 1, 2.
* The word by which the sensor says who it is stands in the data sheet of 2024. Whether every older
  part has it is not known. One that has not is `Err Unexpected`.
