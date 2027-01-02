# Libraries

A library is a ready-made part of a program: it knows a sensor, a motor or a screen, so that your program need not.
These come with SML/M, and there is nothing to download. This page has all of them, and what is said of them on no other
page. It is for looking things up. Two others are for reading:

- [Programs with libraries](programs-with-libraries.md) begins with a program for one part, and goes on to two and to work
  that goes on beside the rest.
- [Writing a library](writing-a-library.md) is for a part that none of these knows.

[What was tried](../tried.md) says which of them a real board has run, and with which part.

| Library | For | Its page |
|---|---|---|
| `bme280` | A sensor of temperature, humidity and the pressure of the air | [Temperature and humidity](climate.md#a-bme280-the-pressure-of-the-air-too) |
| `button` | A button, each press once | [Reading a button](buttons.md) |
| `compass` | Where north is, by a micro:bit | [Where north is](compass.md) |
| `dht11`, `dht22` | Two sensors of temperature and humidity | [Temperature and humidity](climate.md), and [below](#a-dht22) |
| `ds3231` | A clock with a battery | [The date and the time](clock.md) |
| `grid` | The 25 LEDs of a micro:bit | [LEDs in rows and columns](every-device.md#leds-in-rows-and-columns) |
| `hcsr04` | A sensor of distance | [Measuring a distance](distance.md) |
| `joystick` | A thumb joystick, how far it is pushed | [Reading a voltage](analog.md#a-thumb-joystick) |
| `keyboard` | The keyboard of a T-Deck | [Reading a keyboard](keyboard.md) |
| `lcd` | Letters on a display of two or four lines | [Letters on a character display](lcd.md) |
| `lsm303agr` | The motion sensor in a micro:bit | [A marble that rolls](../microbit.md#a-marble-that-rolls), and [below](#two-sensors-of-motion) |
| `microphone` | How loud it is, and recorded speech | [How loud it is](microphone.md), [Record what you say](recording.md) |
| `motor`, `robot`, `servo` | Things that move | [Servos, motors and a robot](motors.md), and [below](#the-pulse-of-a-servo) |
| `mpu6050` | A sensor of motion | [Sensors on two wires](i2c.md#a-sensor-of-motion), and [below](#two-sensors-of-motion) |
| `radio` | Texts and numbers from board to board | [Messages from board to board](radio.md) |
| `stepper` | A stepper motor, by degrees | [Servos, motors and a robot](motors.md#a-stepper-motor) |
| `screen` | Text and pictures on a small screen | [Small screens](screens.md), and [below](#the-dots-of-a-picture) |
| `sound` | Effects on a T-Deck's or a micro:bit's own speaker | [Sounds from a board's own speaker](sounds.md) |
| `strip` | A strip or a panel of color LEDs | [A strip of color LEDs](color-leds.md) |
| `tone` | A tune on a small speaker | [Playing a tune](tones.md) |
| `veml7700` | A sensor of light | [Measuring light](light.md) |
| `voice` | What was recorded, from board to board | [Your voice on the other board](voice.md) |
| `registers` | A part on two wires that no library knows | [A part's registers](i2c.md#a-parts-registers-in-one-call), and [below](#a-part-that-no-library-knows) |
| `dht` | What `dht11` and `dht22` share | [Below](#what-dht11-and-dht22-stand-on) |
| `spleen` | The letters of `screen` | [Below](#the-letters-of-a-screen) |

## Take one

Name the library in the first line of the project file. The program then has a group of functions with the library's name,
its first letter a capital: `Dht22` for `dht22`. To try the examples of this page, make a project:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`. Put the project file that stands in front of the example there, and the example into
`try.sml`, in the place of all that is there:

```toml
libraries = ["dht22"]

[devices]
climate = { at = "PULSES", line = "GP17" }
```

```sml
fun main {climate : Dht22.sensor} =
  ( Process.sleep (Time.fromSeconds 2)
  ; case Dht22.read climate of
      Ok {temperature, humidity} =>
        ( Log.line (Int.toString temperature ^ " thousandths of a degree")
        ; Log.line (Int.toString humidity ^ " thousandths of a percent") )
    | Err error => Log.line (Dht22.explain error) )
```

```text
35100 thousandths of a degree
65200 thousandths of a percent
```

`smlm run` puts it on the board and shows each line behind `main:`, which this page leaves out.

**The examples were run beside made-up parts, not on a board.** So their numbers are those of the made-up parts.
The rows of the tables name these devices:

| In the rows | Its line in the project file | Its type |
|---|---|---|
| `climate` | `climate = { at = "PULSES", line = "GP17" }` | `Dht22.sensor` |
| `imu` | `imu = { at = "I2C", address = 0x68 }` | `Mpu6050.sensor` |
| `inside` | `inside = { at = "INTERNAL", address = 0x19 }` | `Lsm303agr.sensor` |

## A DHT22

The functions are those of the DHT11, whose [page](climate.md) says how each waits and how the sensor is wired.

| You write | It gives | What it does |
|---|---|---|
| `Dht22.celsius climate` | `35` | The temperature in whole degrees Celsius. Waits until there is one |
| `Dht22.fahrenheit climate` | `95` | In degrees Fahrenheit |
| `Dht22.percent climate` | `65` | The humidity in percent |
| `Dht22.read climate` | `Ok {temperature = 35100, humidity = 65200}` | Both of one measurement, in thousandths. Asks once, and gives an `Err` where that fails. Wait two seconds before it |
| `Dht22.explain Dht22.NoAnswer` | `"no DHT22 answers: look at its three wires, and whether it is a DHT11"` | What to look at, for a person |

## Two sensors of motion

`mpu6050` and `lsm303agr` have the same functions. Each number says how the sensor is pulled along one of its three axes, in
thousandths of the earth's pull.

| You write | It gives | What it does |
|---|---|---|
| `Mpu6050.acceleration imu` | `{x = 0, y = 0, z = 1000}` | Starts the sensor and reads it. Waits until it answers |
| `Lsm303agr.acceleration inside` | `{x = 500, y = 0, z = 866}` | The same for the sensor in a micro:bit |
| `Mpu6050.g` | `1000` | The earth's pull, as the numbers count it |
| `Lsm303agr.g` | `1000` | The same |

A program that reads often starts the sensor once, with `start`, and hands `read` what that gave:

```toml
libraries = ["lsm303agr"]

[devices]
inside = { at = "INTERNAL", address = 0x19 }
```

```sml
fun once inside =
  let
    val* started = Lsm303agr.start inside
    val* {z, ...} = Lsm303agr.read started
  in
    Ok (if z > Lsm303agr.g div 2 then "it lies on its face" else "it does not")
  end

fun main {inside : Lsm303agr.sensor} =
  case once inside of
    Ok text => Log.line text
  | Err error => Log.line (Lsm303agr.explain error)
```

```text
it lies on its face
```

`Lsm303agr.start` and `Lsm303agr.read` each make one try. After an `Err` start the sensor again.

## What went wrong, in words

Where `read` of a library gives an `Err`, its `explain` makes a line for a person of the error:

| You write | It gives | What it is |
|---|---|---|
| `Bme280.explain Bme280.Unexpected` | `"the part that answers is no BME280, or loses its power: a BMP280 looks the same"` | A sensor of the air |
| `Ds3231.explain Ds3231.NotSet` | `"the clock does not know the time: set it, and look at its battery"` | A clock |
| `Lsm303agr.explain Lsm303agr.Bus` | `"the wires of the LSM303AGR fail: one is loose or touches another"` | The motion sensor in a micro:bit |
| `Mpu6050.explain Mpu6050.NoAnswer` | `"no motion sensor answers: look at its four wires, then at its address"` | Another motion sensor |
| `Veml7700.explain Veml7700.NoAnswer` | `"no light sensor answers: look at its four wires"` | A sensor of light |

## When a program stops in a library

A message that names a line of a library, such as one of `ds3231/ds3231.sml`, and says `Unreachable` means that the library
was told something that nobody can do. So look at your call. These are some that end so:

- `Ds3231.set` with a date that there is not, such as 30 February.
- `Grid.picture` with a picture that has not five rows of five, each a 0 or a 1. Outside a function it stops the build.
- `Registers.read` of more than 32 bytes at once, or of more than 8 on a T-Deck.
- `Servo.set`, `Motor.set` and `Tone.set` on a pin that cannot make their pulses. The boards that SML/M ships for have none.

## The pulse of a servo

| You write | It gives | What it does |
|---|---|---|
| `Servo.width 90` | `1500000` | How long the pulse is by which `Servo.set` turns a servo to 90 degrees, in millionths of a thousandth of a second |
| `Servo.width 200` | `2500000` | Above 180 it is that of 180, and below 0 that of 0 |

## The dots of a picture

These look at a picture of the library `screen`, and need no screen:

| You write | It gives | What it does |
|---|---|---|
| `Screen.size (Screen.text (Screen.medium, "22 C"))` | `(32, 16)` | How many dots a picture is wide, and how many high |
| `Screen.dot (Screen.box (4, 8, 0xFF8000), 3, 0)` | `0xFF8000` | The color of one dot: 3 from the left and 0 from the top |
| `Screen.dot (Screen.box (4, 8, 0xFF8000), 4, 0)` | `0` | Outside the picture all is black |

## A part that no library knows

[`Registers.read` and `Registers.write`](i2c.md#a-parts-registers-in-one-call) are enough for most parts. The library has two
functions more. This sets two registers in one go, and asks the part for its name until there is one:

```toml
libraries = ["registers"]

[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
(* 7 goes into the register 0x19, and 0 into the next one. *)
fun set sensor =
  Registers.exchange
    (sensor, 0, fn room => Buffer.buildInto (room, <<0x19:u8, 7:u8, 0:u8>>), fn _ => SOME ())

fun name sensor =
  let val* () = set sensor in
    Registers.read (sensor, 0x75, 1, fn reply =>
      case reply of <<number:u8>> => SOME number | _ => NONE)
  end

fun explain error = "no part answers: look at its wires"

fun main {sensor : I2c.device} =
  Log.line ("it is " ^ U8.toString (Registers.wait (sensor, name, explain)))
```

```text
it is 68
```

- `Registers.exchange (part, count, send, take)` sends the bytes that `send` writes, reads `count` bytes back, and gives what
  `take` makes of them. It is for a part that wants more than one byte, or none, before it answers. Its answers are those
  of `Registers.read`. Each way there is room for 32 bytes, and on a T-Deck for 8. More stop the program.
- `Registers.wait (part, read, explain)` asks with `read` until that gives `Ok`, and gives what stood in it. After each
  failure it waits a second. Of the first it says the line that `explain` makes, and of the later ones nothing. A part
  that never answers holds the process that asks for ever.

## What `dht11` and `dht22` stand on

A program needs `dht` only for another sensor that answers in the same way, by 40 bits on one wire.

| You write | It gives | What it does |
|---|---|---|
| `Dht.whole 21500` | `22` | The nearest whole number to so many thousandths |
| `Dht.whole ~21500` | `~22` | A half goes away from 0 |
| `Dht.fahrenheit 21400` | `71` | Whole degrees Fahrenheit of thousandths of a degree Celsius |
| `Dht.decode (2000, Bytes.buildHeap <<2000:u16le>>)` | `Err Dht.NoAnswer` | What a sensor said behind a pulse of so many microseconds, as two numbers: here nothing |

- `Dht.read (line, pulse, take)` sends a pulse of so many microseconds and hands the two numbers of the answer, the
  humidity and the temperature, to `take`. That gives `SOME` reading, or `NONE` where they cannot be right.
- `Dht.wait (line, read, explain)` is as `Registers.wait`, with two seconds before each time.

## The letters of a screen

`Screen.small`, `Screen.medium`, `Screen.large` and `Screen.digits` are the fonts of the library `spleen`. A program that
draws letters by itself, without `screen`, finds their dots there:

| You write | It gives | What it is |
|---|---|---|
| `case Spleen.small of Spleen.Font {width, height, ...} => (width, height)` | `(5, 8)` | Letters of 5 by 8 dots |
| `case Spleen.medium of Spleen.Font {width, height, ...} => (width, height)` | `(8, 16)` | Of 8 by 16 |
| `case Spleen.large of Spleen.Font {width, height, ...} => (width, height)` | `(16, 32)` | Of 16 by 32 |
| `case Spleen.digits of Spleen.Font {width, height, ...} => (width, height)` | `(32, 64)` | Of 32 by 64: the digits and a few signs |

The source of the library, `libraries/spleen/spleen.sml` in the download, says how the dots lie in their `dots`.
