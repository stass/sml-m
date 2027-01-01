# Sensors on two wires: I2C

Many small sensors and displays are wired to a board by two wires, one for data and one
for a clock, beside power and ground. The two wires are a bus: several parts share them,
and each has a number, its address, that its maker gave it.

## A sensor of motion

This program reads an MPU6050, a sensor of motion, by the library `mpu6050`:

```sml
fun main {imu : Mpu6050.sensor} =
  let val {x, y, z} = Mpu6050.acceleration imu in
    Log.line (Int.toString x ^ " " ^ Int.toString y ^ " " ^ Int.toString z)
  end
```

```toml
libraries = ["mpu6050"]

[devices]
imu = { at = "I2C", address = 0x68 }
```

`smlm run` puts it on the board and shows how the sensor is pulled along each of its three axes, in
thousandths of the earth's pull. One that lies flat on the table says something near
`main: 0 0 1000`. A minus sign is written `~`.

- **The call waits for the sensor**, and the next line of the program does not run before there are
  numbers. Where the sensor does not answer it says one line, such as
  `main: no motion sensor answers: look at its four wires, then at its address`, and tries again
  each second until it does. Then the program goes on by itself.
- Each call finds and wakes the sensor anew, which takes a fifth of a second.
- That is right for a program that does nothing but this. One that has other work or reads faster
  uses two calls. `Mpu6050.start imu` finds and wakes the sensor once and gives `Ok started`, and
  `Mpu6050.read started` then gives `Ok {x, y, z}` at once. Each makes one try and gives an `Err`
  where the sensor does not answer. [`examples/tilt`](../../examples/tilt/tilt.sml) colors a strip
  of LEDs so, up to 50 times a second, by how the sensor is tilted, and makes the strip red while
  the sensor is away.

The other libraries for parts on this bus: an
[LSM303AGR](../microbit.md#a-marble-that-rolls), the motion sensor inside a micro:bit V2, a
[BME280](climate.md#a-bme280-the-pressure-of-the-air-too) for the air, a [VEML7700](light.md) for light, a
[DS3231](clock.md) for the date and the time, a [character display](lcd.md). A part that no library knows takes
[a few lines more](#a-parts-registers-in-one-call).

Read so far: the motion sensor inside a micro:bit V2, the keyboard of a
[T-Deck Plus](../t-deck.md), and on a Raspberry Pi Pico W a board from a kit, sold as an MPU6050. Its chip was a relative, an MPU-6515. Many such boards bear one, and the
library takes those that tell acceleration as an MPU6050 does. No part has been tried on the
micro:bit's bus at the edge.

A small screen is wired in the same way, and the library `screen` draws on it:
[text and pictures on a small screen](screens.md).

## Wiring

With an MPU6050 on a small board of its own:

| Sensor | KB2040 | Raspberry Pi Pico |
|---|---|---|
| VCC | 3V | 3V3 |
| GND | GND | GND |
| SDA | SDA | GP4 |
| SCL | SCL | GP5 |

Use 3.3 V, never 5 V: a sensor's board that is fed 5 V may pull the wires up to 5 V, which
the chip does not bear.

The two wires need resistors that pull them up. Almost every sensor sold on a board of its
own has them. A KB2040 and a Pico turn on weak ones inside the chip as well, which do for short wires
at the usual speed, and not for [the fast one](#a-faster-bus).

## The project file

```toml
[devices]
sensor = { at = "I2C", address = 0x68 }
```

`I2C` is the bus on the pads where the board expects it. The name is the same on every
board that has a bus, so the file need not change with the board:

| Board | Data | Clock |
|---|---|---|
| Raspberry Pi Pico, Pico W | GP4 | GP5 |
| KB2040 | SDA | SCL |
| Feather RP2040 DVI | SDA | SCL |
| micro:bit V2 | P20 | P19 |

The micro:bit V2 has a second bus, `INTERNAL`, inside the board. Its motion sensor is there:
`{ at = "INTERNAL", address = 0x19 }`, and nothing has to be wired.
[`examples/marble`](../../examples/marble/marble.sml) reads it, by the library `lsm303agr`.

On a Pico, a KB2040 or a Feather, name other pads by the two, the data pad first:
`at = "GP0/GP1"`. Not every two pads make
a bus. A name that the board does not have is refused, with the list of those it has.

Two parts on one bus are two lines with the same `at` and two addresses. A bus has
up to four parts, and runs at 100 kHz unless [all of them ask for more](#a-faster-bus). A program can have one bus, and on the micro:bit V2 two.

## A faster bus

A bus runs at 100,000 bits a second, which every part bears. A display wants more: a picture for one
of 128 by 64 dots takes about 95 ms at that speed and 25 ms at four times it. A part whose data
sheet says 400 kHz, or "fast mode", may say so in its line:

```toml
screen = { at = "I2C", address = 0x3C, speed = 400000 }
```

- `speed` is the fastest that the part bears: `400000`, or `100000`, which is also what a line
  without it means. There is nothing between the two.
- All parts of a bus run at one speed, the slowest that any of them states. A screen with
  `speed = 400000` beside a sensor without it runs at 100000. For the fast speed write it on every
  part of the bus.
- A part that is wired to the bus and has no line in the file hears it too. So all that is wired
  has to bear the speed.
- The two wires need resistors for it, of 4.7 kilohms or less from each to 3.3 V. Most parts on a
  board of their own have them, and so has the micro:bit's edge. A bare chip on a Pico or a KB2040
  has none: put two in, or stay at the usual speed. Keep the wires short, a hand's width.
- The micro:bit's own `INTERNAL` bus runs at 100000 alone, and so does `I2C` on a Feather RP2040
  DVI: other parts of the board hear them. The Feather's other pairs of pads take both.

If a part answers at 100000 and fails with `NoAnswer` or wrong values at 400000, the wires or the
resistors are the first thing to look at. On a Raspberry Pi Pico W a motion sensor and a
screen have run at 400000 together; no part has on another board.

## Asking a part

A part takes its time, so a program asks, does something else, and is told when there is an
answer:

- `I2c.exchange (sensor, count, write)` sends the bytes that `write` puts together and asks
  for `count` bytes back, up to 32 each way, and 8 on a [T-Deck](../t-deck.md). `Ok ()`
  says that the question is on its way.
- `Process.watch (sensor, inbox, Answered)` asks once, at the start, for a message at every
  answer. A first message comes at once, before any answer: `I2c.answer` is `Empty` then, and
  the program goes on waiting.
- `I2c.answer (sensor, read)` takes the answer, and `read` sees its bytes.

What a part wants to be sent, and what its answer means, is in its maker's data sheet.
[Bytes](bytes.md) shows how to write both down, between `<<` and `>>`. This asks an MPU6050 who it is once a second,
by the number 0x75 of a register that holds 0x68, and
is free for any other message meanwhile:

```toml
[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
datatype message = Tick | Answered

fun ask sensor =
  I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>))

fun answer sensor =
  I2c.answer (sensor, fn reply => case reply of <<who:u8>> => SOME (U8.toInt who) | _ => NONE)

fun run (sensor, inbox) =
  ( case Process.receive inbox of
      Tick => ignore (ask sensor)          (* one that is refused is asked again *)
    | Answered =>
        (case answer sensor of
           Ok (SOME who) => Log.line (Int.toString who)
         | Ok NONE => ()
         | Err I2c.Answer.Empty => ()
         | Err _ => Log.line "no answer")
  ; run (sensor, inbox) )

fun main ({sensor : I2c.device}, inbox) =
  ( Process.watch (sensor, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromSeconds 1, Tick)
  ; run (sensor, inbox) )
```

It says `main: 104`, which is 0x68. A board with a relative of the MPU6050 says another number,
such as `main: 112`.

## A part's registers in one call

Most parts are read and set by numbered bytes, their registers. The library `registers` does
it in one call that comes back with the answer, so a program needs no message and no state for
it. This reads the temperature inside an MPU6050, the two bytes from its register 0x41:

```toml
libraries = ["registers"]

[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
(* It starts asleep, and measures once register 0x6B is told to.  Until its first
   measurement it answers zeros, so it is given a tenth of a second. *)
fun wake sensor =
  let val* () = Registers.write (sensor, 0wx6B, 0wx01)
  in Ok (Process.sleep (Time.fromMilliseconds 100)) end

(* Thousandths of a degree Celsius, or what went wrong. *)
fun temperature sensor =
  Registers.read (sensor, 0wx41, 2, fn reply =>
    case reply of
      <<count:i16be>> => SOME (I16.toInt count * 1000 div 340 + 36530)
    | _ => NONE)
```

- `Registers.read (part, register, count, make)` reads `count` bytes, up to 32, from a
  register on. `make` sees them and gives `SOME` value, or `NONE` where they cannot be this
  part's.
- `Registers.write (part, register, value)` sets one register. `Ok ()` says that the part has
  acknowledged it.
- Both answer `Err Registers.NoAnswer` where the part did not acknowledge, `Err Registers.Bus`
  where the bus failed or did not end in time, and `read` answers `Err Registers.Unexpected`
  where `make` gave `NONE`. After any of them set the part up again from its start.
- A part that answers is not yet a part that measures. From the moment it has power
  until its first measurement, this one answers zeros, which here would be 36.53 degrees. So wait as its data sheet says, and wake it again
  if it may have lost its power.
- All wait by sleeping. A message that comes meanwhile is there afterwards, and other
  processes run on. An answer of `I2c.exchange` that the program itself did not take is lost.

Ask with `I2c.exchange`, as above, where the process has something else to do until the answer
comes.

## When it does not work

| Answer | What to look at |
|---|---|
| `I2c.Answer.Empty` | Nothing: there is no answer yet. The first message of a watch always meets it |
| `I2c.Answer.NoAnswer` | Nobody has this address: the part has no power, the two wires are the wrong way round, or the address is another (an MPU6050 whose AD0 is high is 0x69) |
| `I2c.Answer.Timeout` | A part held the clock for longer than 50 ms |
| `I2c.Answer.Unavailable` | A wire is held low: it touches ground, or a part does not let go of it. A part that a restart of the board cut off in the middle of a byte is not told as this: the board frees it by itself, and the question then goes out |
| `I2c.Exchange.Busy` | The last question has no answer yet, or its answer was not taken |

The library says `NoAnswer` for the second row, and `Bus` for the third and the fourth.

`Mpu6050.acceleration` says these in words:

| Line | What to look at |
|---|---|
| `no motion sensor answers: ...` | The second row |
| `the motion sensor's wires fail: ...` | The third and the fourth |
| `the part that answers is no known motion sensor: ...` | The name on the chip: it is no MPU6050 nor one of its relatives. If the line comes now and then, the sensor loses its power: look at `VCC` |

After `Timeout`, `NoAnswer` or `Unavailable` nobody knows what the part did, and it may have
done all that it was asked. So send again only what may be done twice: asking for a register, or
setting one to a value. A write that steps a motor would step it twice, and a second read of a
part's queue would lose what the first one took out.
