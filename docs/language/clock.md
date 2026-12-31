# The date and the time: a clock with a battery

A board forgets the time with its power. A DS3231 is a clock on a small board with a battery
of its own, which goes on for years while everything else is off. The library `ds3231` sets it
and reads it.

**It has not been tried with a real part.** The library follows its maker's data sheet, and was tested
against a part that a program plays. If you have one, tell us what it says.

**These boards run this:** every board with an [I2C bus](i2c.md#the-project-file) but a T-Deck, whose bus takes too few bytes at once.

## Reading it

```sml
fun two number = (if number < 10 then "0" else "") ^ Int.toString number

fun main {clock : Ds3231.clock} =
  let val {hour, minute, ...} = Ds3231.time clock in
    Log.line (two hour ^ ":" ^ two minute)
  end
```

```toml
libraries = ["ds3231"]

[devices]
clock = { at = "I2C", address = 0x68 }
```

`smlm run` puts it on the board and shows what it says, such as `main: 18:05`.

* `Ds3231.time clock` gives six whole numbers: `year`, `month`, `day`, `hour`, `minute` and `second`.
  The year has its century, 2027, and the hour goes from 0 to 23.
* **The call waits for the clock.** Where none answers, or it was never set, it says one line and
  asks again each second. A new clock says
  `main: the clock does not know the time: set it, and look at its battery`.

## Setting it

A clock is set once. This program does it: write into it the time at which it will start, run it once,
and then run your own program again.

```sml
fun main {clock : Ds3231.clock} =
  case Ds3231.set (clock, {year = 2027, month = 1, day = 1, hour = 12, minute = 0, second = 0}) of
    Ok () => Log.line "the clock is set"
  | Err error => Log.line (Ds3231.explain error)
```

* `Ds3231.set (clock, time)` gives `Ok ()` once the clock has the time, or an `Err`.
* A date that there is not, such as 29 February 2027, ends the program with a fault. A program that
  takes the date from a person checks it first.
* The clock knows no summer time and no place. It counts on from what it was given.
* The years are 2000 to 2099.

[`examples/clock`](../../examples/clock/clock.sml) does both: it sets a clock that does not know the time, says
so, and then says the date and the time each second. What it sets is the time that is written in it. So
a clock whose battery is empty is wrong again after each loss of power, and that line is the sign.

`Ds3231.read clock` asks once and never waits for a clock that is not there. It gives `Ok` with the
same six numbers, or an `Err`.

## The wiring

Use 3.3 V, never 5 V. The four wires are those of [every part on this bus](i2c.md#wiring): `VCC`,
`GND`, `SDA` and `SCL`. The address is always 0x68, which an MPU6050 has too, so the two do not go on
one bus unless the MPU6050 is set to 0x69.

Read the page of your clock's shop about its battery. Some small boards charge it, and a battery that
is not made for that can burst: such a board wants a rechargeable one, or none.

## When it does not work

| The plain call says | `read` gives | What to look at |
|---|---|---|
| `the clock does not know the time: ...` | `Err NotSet` | It was never set, or it stopped since: its battery is empty, missing or the wrong way round. Or another program set it in a form with an hour of 1 to 12. Set it |
| `no clock answers: ...` | `Err NoAnswer` | The four wires: one is loose, or `SDA` and `SCL` are exchanged |
| `the clock's wires fail: ...` | `Err Bus` | A wire touches another or is held low |
| `the part that answers is no DS3231: ...` | `Err Unexpected` | What answers does not hold a time. The clock may be another, or the part a motion sensor |

A DS1307 looks much the same and has the same address. It does not say that it stopped in the place
where a DS3231 does, so do not trust this library with one.
