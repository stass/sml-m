# Writing a library

For a part that [no library](libraries.md) knows, or for something that several programs of yours do, write a library.
It is a file like your program's. This page begins with a small one and shows two that come with SML/M whole.

You should have written a program or two that [use a library](programs-with-libraries.md). The pins here are those of
a Raspberry Pi Pico. The programs were run beside made-up parts, not on a board.

| Section | What it is about |
|---|---|
| [A first library](#a-first-library) | A sensor on an analog pin, in 30 lines |
| [Examples that the build tries](#examples-that-the-build-tries) | How to test it with no board |
| [Names](#names) | What to call your functions, so that others guess them |
| [Numbers and their units](#numbers-and-their-units) | What a number says, and from where to where it goes |
| [What a call has done when it comes back](#what-a-call-has-done-when-it-comes-back) | And how long it can take |
| [When a part does not answer](#when-a-part-does-not-answer) | Wait, answer, or stop |
| [A library of a sensor, whole](#a-library-of-a-sensor-whole) | `mpu6050` |
| [The directory](#the-directory) | Its files, changing a library of SML/M, taking somebody else's |
| [Bytes that are only lent, and regions](#bytes-that-are-only-lent-and-regions) | `registers`, whole |

## A first library

A sensor of moisture is stuck into the soil of a flower pot. It is joined to `3V3`, to `GND` and to an analog pin, and
the wetter the soil, the lower the voltage on that pin. Its library is to say how wet the soil is in percent.

Make a directory `soil` beside your project file, by hand and not by `smlm new`, which makes a program. In it goes the
file `soil.sml`:

```sml soil/soil.sml
(* Soil: a sensor that is stuck into the ground and says how wet that is, on an analog
   input.  The wetter the ground, the lower its voltage. *)
structure Soil :> sig
  (* The sensor on its pin, as main takes it. *)
  type sensor = Analog.input

  (* How wet the ground is now, in percent: 0 in dry air and 100 in water.  It waits for
     nothing, and cannot tell a sensor that is not there. *)
  val percent : sensor -> int

  (* The percent that a reading of the pin stands for. *)
  val wetness : int -> int
end = struct
  type sensor = Analog.input

  (* What the pin reads in dry air and in a glass of water.  Yours has other numbers. *)
  val dry = 52000
  val wet = 22000

  fun wetness reading =
    Int.max (0, Int.min (100, (dry - reading) * 100 div (dry - wet)))

  (* These hold, or no program with this library is built. *)
  val _ = if wetness dry = 0 andalso wetness wet = 100 andalso wetness 37000 = 50
             andalso wetness 65535 = 0 andalso wetness 0 = 100
          then () else General.unreachable ()

  fun percent sensor = wetness (Analog.read sensor)
end
```

And a program that uses it, with its project file:

```toml
libraries = ["soil"]

[devices]
pot = "GP26"
```

```sml
(* Says once a second how wet the flower pot is. *)
fun run pot =
  ( Log.line (Int.toString (Soil.percent pot) ^ " %")
  ; Process.sleep (Time.fromSeconds 1)
  ; run pot )

fun main {pot : Soil.sensor} = run pot
```

- **The library `soil` is the structure `Soil` in the file `soil/soil.sml`.** The name is lower-case letters and
  digits, and the structure has the same name with a capital.
- What stands between `sig` and `end` is what a program can use. Whatever else is in the file belongs to the library
  alone: a program that writes `Soil.dry` is told `` `Soil` has no `dry`; it has `percent` and `wetness` ``.
- The comments there are for whoever uses the library. Say what each function gives, in which unit, and what it cannot
  know.
- **A library names no pin.** Its functions take the part as the first thing. So two flower pots are two lines in the
  project file, and `Soil.percent` serves both.
- `type sensor = Analog.input` gives the pin's type a name that says what is joined there. For the compiler the two
  are the same type.

The two numbers of `dry` and `wet` are made up. To find yours, have a program say `Int.toString (Analog.read pot)`,
once with the sensor in the air and once with it in water up to its mark.

## Examples that the build tries

`wetness` is arithmetic and needs no sensor. `percent`, which does need one, only hands it the reading. Divide your
library in this way: **what it decides goes into functions of numbers, and those that talk to the part are short.**

Such a function can be tested when the program is built, on your computer. The last value of the library, a `val _`,
does it. If one of the examples is wrong, it comes to `General.unreachable ()`. Then there is no program, and the
build says where that stands. This comes of a 51 in the place of the 50:

```text
smlmc build: fault Unreachable at soil/soil.sml:26:24 (library of the project), in the declaration at soil/soil.sml:24:3 (library of the project)
```

- Take the two ends, the middle, and something beyond each end.
- The examples add nothing to what goes on the board.
- They run in each build of each program that names the library. A few examples cost nothing, and a loop over a
  million numbers is too much: all of a program's values outside functions have [ten million
  steps](standard-ml.md#values-outside-every-function) together.
- An example can test only a function that talks to no part. One that reads a pin or says a line is refused there.

## Names

The libraries of SML/M use the same words for the same things. Who knows one of them can guess the next, so use them
too:

| What you have | Its name | As in |
|---|---|---|
| The part, as `main` takes it | `type sensor`, or what it is, such as `clock` | `Mpu6050.sensor`, `Ds3231.clock` |
| Getting a part ready that has to be asked or told something first | `start`, which gives a value of the type `started` | `Mpu6050.start` |
| One try at a measurement, with all that it gives | `read`, which gives `Ok` or `Err`, or the numbers alone where nothing can fail | `Bme280.read`, `Joystick.read` |
| A plain number, for a program that has nothing else to do | Its unit if it is a whole number of it, else what is measured | `Dht22.celsius`, `Mpu6050.acceleration` |
| Telling a part what to be | `set (part, value)` | `Servo.set`, `Ds3231.set` |
| What goes on for a while, or is done to many things | What it does | `Tone.melody`, `Strip.fill` |
| Something to remember from one call to the next | A value that the program keeps: the first one, and `step`, which makes the next | `Button.released`, `Button.step` |
| What went wrong, for a person | `explain` | `Mpu6050.explain` |
| The end | Nothing. The line of the project file says it, by `end = "low"` | |

- **The part comes first**: `Servo.set (servo, 90)`.
- **`read` wants what `start` gave.** Then nobody can read a part that was not started: the program is not built.
- **A library remembers nothing by itself.** `Button.step` is given the old state and gives the new one, and the
  program keeps it. So one library serves two buttons.
- **Take no mailbox.** A library that waits does it with `Process.sleep`, which leaves the messages of the program
  where they are. One that received from the program's mailbox would take messages that are not for it.

## Numbers and their units

A number is an `int` in the unit that people say, or in thousandths of it where whole ones are too coarse. These are
the units of the libraries of SML/M that measure or move something:

| What | Unit | From, to | In |
|---|---|---|---|
| Acceleration | Thousandths of the earth's pull | `~2000`, `2000` | `Mpu6050`, `Lsm303agr` |
| Temperature, by `read` | Thousandths of a degree Celsius | `~40000`, `85000` | `Bme280` |
| | | `~40000`, `80000` | `Dht22` |
| | | `~20000`, `60000` | `Dht11` |
| Humidity, by `read` | Thousandths of a percent | `0`, `100000` | `Bme280`, `Dht22` |
| | | `5000`, `100000` | `Dht11` |
| Pressure of the air, by `read` | Thousandths of a hectopascal | `300000`, `1100000` | `Bme280` |
| The same by `celsius`, `fahrenheit`, `percent`, `hectopascals` | Whole ones | | The three |
| Light | Lux | `0`, `140000` | `Veml7700` |
| Distance | Millimeters | `19`, `4001` | `Hcsr04` |
| Angle | Degrees | `0`, `180` | `Servo.set` |
| | Below 0 for back | any | `Stepper.turn` |
| Drive of a motor | Percent, below 0 for back | `~100`, `100` | `Motor.set`, `Robot.drive` |
| Push of a stick | Percent, below 0 for the side of the lower voltage | `~100`, `100` | `Joystick.read` |
| Pitch | Hertz. 0 and less is silence | `20`, `20000` | `Tone.set`, `Tone.melody`, `Tone.next` |
| Length of a note | Thousandths of a second | | `Tone.melody` |
| Part of a color | None | `0`, `255` | `Color.rgb` |
| Year | With its century | `2000`, `2099` | `Ds3231` |

- **What a part measures** is between the two ends, or it is an `Err`. Never give a number that could be a measurement
  where there is none: not 0, and not -1.
- **What a part is told** may lie beyond the ends, and counts as the end that is nearer: a servo told 200 degrees goes
  to 180. A year is not: `Ds3231.set` stops the program at a date that there is not.
- **Round to the nearest**, with a half away from 0, so that `~21500` thousandths are `~22` as `21500` are `22`. `div`
  alone always goes down.
- If somebody could guess the unit wrong, put it into the name, as `Hcsr04.millimeters` does, or give the scale a
  name, as `Mpu6050.g` is 1000.

## What a call has done when it comes back

Often it is less than its name says. Write that sentence for each of your functions, and write how long the call can
take. For most of those of SML/M, but for [the screen](screens.md):

| Call | When it comes back | How long that takes |
|---|---|---|
| `Servo.set` | The pin sends the new pulse. The servo is not there yet, and nothing tells when it is | No time |
| `Motor.set`, `Robot.drive` | The pins are set, and stay so. Nothing tells whether the motor turns | No time |
| `Stepper.turn` | The move is over, and no coil is on. Nothing tells whether the shaft followed | 8 to 9 seconds for a whole turn |
| `Tone.set`, `Tone.next` | The pitch sounds, until the next call | No time |
| `Tone.melody` | All notes have sounded, and it is silent | All notes together |
| `Strip.fill`, `Strip.draw` | The colors are on their way. An LED does not say that it has them | Until the picture before is sent |
| `Grid.show` | The picture is with the process that lights the LEDs | No time |
| `Grid.scroll` | The text has gone by | 0.15 seconds for each column of LEDs |
| `Joystick.read` | This is where the stick stands | No time |
| `Registers.read`, `Registers.write` | The part has answered, or the call says why not | 1 to 4 thousandths of a second. Longer where the two wires are stuck, on some boards for as long as they are |
| `Mpu6050.start` | The sensor has said who it is, and measures | 0.2 seconds |
| `Lsm303agr.start` | The same | 0.02 seconds |
| `Mpu6050.read`, `Lsm303agr.read` | These are the numbers that it measured last | As `Registers.read`, once or twice |
| `Bme280.read` | It has measured, just now | 0.02 seconds |
| `Veml7700.read` | It has measured, just now | 0.25 seconds |
| `Lcd.print` | The display has the text | 0.1 seconds. **Without end** where no part answers |
| `Ds3231.read`, `Ds3231.set` | The clock has said the time, or has it | As `Registers.read` |
| `Hcsr04.millimeters` | The echo is back, or none came | 0.06 to 0.13 seconds |
| `Dht22.read`, `Dht11.read` | The sensor has said what it measured before the call | Up to 0.07 seconds |
| `Mpu6050.acceleration`, `Lsm303agr.acceleration`, `Bme280.celsius`, `Veml7700.lux`, `Ds3231.time` | There is a number | As `start` and `read`. **Without end** where no part answers |
| `Dht22.celsius`, `Dht11.celsius` | There is a number | 2 seconds and more. **Without end** where no part answers |
| `Keyboard.key` | Somebody has typed | **Without end** where nobody does |

These are the times of the parts and the pauses. Other processes run meanwhile and can make each a little longer.

"Without end" is right for a program with one part, which has nothing to do without it. Its author sees the line that
the call says, and joins the wire. For all others there is `read`. So give a sensor both.

## When a part does not answer

A part can be unplugged, and a pin can refuse. There are three things that a function can do about it, and dropping it
silently is none of them:

1. **Wait**, if waiting helps. A strip that still sends its last picture is free in a moment, so `Strip.fill` sleeps
   and tries again.
2. **Answer `Err`**, if the reason is outside the program and may pass, such as a loose wire. The program then has to
   say what it does about that, or it is not built.
3. **Stop the program** by `General.unreachable ()`, if it cannot come on any board. `Servo.set` does so if a pin
   cannot make a servo's pulse. The message names the line in the library.

A part on two wires fails in one of three ways, and `Registers.error` has a name for each. Use it for your own part:

| Error | What it says |
|---|---|
| `Registers.NoAnswer` | Nobody has that address: a loose wire, or another address |
| `Registers.Bus` | The two wires fail: one touches something, or a part held them too long |
| `Registers.Unexpected` | Something answers, and not as this part does |

After each of them, start the part again. `datatype error = datatype Registers.error` gives your library the same
three under its own name. Two libraries with the same errors can stand in one `let` with
[`val*`](waiting.md#a-sequence).

## A library of a sensor, whole

This is `mpu6050`, a sensor of motion on two wires, as it comes with SML/M. A part of that sort has numbered bytes,
its **registers**. The maker's data sheet says which number has what. This library stands on another one, `registers`,
which reads and writes them. So it has a project file of its own, `mpu6050/mpu6050.toml`, with one line:

```toml mpu6050/mpu6050.toml
libraries = ["registers"]
```

And `mpu6050/mpu6050.sml`:

```sml mpu6050/mpu6050.sml
(* Mpu6050: the motion sensor of that name, on an I2C bus.  Its address is 0x68, or 0x69
   where its pad AD0 is high.  A board that is sold under that name may bear a relative,
   and those that tell acceleration as it does serve as well. *)
structure Mpu6050 :> sig
  (* The sensor on its bus, as main takes it. *)
  type sensor = I2c.device

  (* A sensor that was started. *)
  type started

  datatype error = datatype Registers.error

  (* One g, as a reading counts it: 1000, so it counts in thousandths. *)
  val g : int

  (* Asks the part who it is, resets it, and wakes it, which takes a fifth of a second.
     A part that is another is Unexpected and is left as it was.  A sensor that failed
     is started again. *)
  val start : sensor -> (started, error) result

  (* How the sensor is pulled along each of its axes, in thousandths of g, from ~2000 to
     2000.  One that lies flat reads about 0, 0 and 1000.  A sensor that lost its power
     since it was started is Unexpected. *)
  val read : started -> ({x : int, y : int, z : int}, error) result

  (* The same for a program with nothing else to do: it starts the sensor and reads it, at
     every call.  A sensor that fails is started again each second, without end, and the
     call says the first failure with Log.line. *)
  val acceleration : sensor -> {x : int, y : int, z : int}

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = I2c.device
  datatype error = datatype Registers.error
  datatype started = Started of I2c.device

  val g = 1000

  (* A reset puts every register at its default, whatever an earlier program left there:
     the range is 2 g each way, and the sensor sleeps. *)
  val identity = 0wx75 : u8

  (* The MPU-6050 and its relatives with the same registers and scale of acceleration:
     MPU-6500, MPU-9250, MPU-9255, MPU-6515 and ICM-20689. *)
  fun known (who : u8) =
    case who of
      0wx68 => true | 0wx70 => true | 0wx71 => true | 0wx73 => true | 0wx74 => true
    | 0wx98 => true
    | _ => false

  val power = 0wx6B : u8
  val reset = 0wx80 : u8
  val awake = 0wx01 : u8         (* by the clock of a gyroscope, the steadier one *)
  val measured = 0wx3B : u8      (* six bytes, two for each axis *)
  val countsInOneG = 16384       (* in that range *)

  fun settle () = Process.sleep (Time.fromMilliseconds 100)

  fun start part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<who:u8>> => if known who then SOME () else NONE | _ => NONE)
      val* () = Registers.write (part, power, reset)
      val () = settle ()
      val* () = Registers.write (part, power, awake)
      val () = settle ()
    in
      Ok (Started part)
    end

  (* Counts as thousandths of g, to the nearest, a half away from 0. *)
  fun thousandths count =
    let val half = countsInOneG div 2
    in Int.quot (count * g + (if count < 0 then ~half else half), countsInOneG) end

  (* Whether the sensor still wakes, as its start told it to. *)
  fun wakes part =
    Registers.read (part, power, 1, fn reply =>
      case reply of <<byte:u8>> => if byte = awake then SOME () else NONE | _ => NONE)

  fun read (Started part) =
    let
      val* pull = Registers.read (part, measured, 6, fn reply =>
        case reply of
          <<x:i16be, y:i16be, z:i16be>> =>
            let fun axis count = thousandths (I16.toInt count)
            in SOME {x = axis x, y = axis y, z = axis z} end
        | _ => NONE)
      (* A sensor that lost its power sleeps, and what it answers is zeros. *)
      val* () = case pull of {x = 0, y = 0, z = 0} => wakes part | _ => Ok ()
    in
      Ok pull
    end

  fun explain NoAnswer = "no motion sensor answers: look at its four wires, then at its address"
    | explain Bus = "the motion sensor's wires fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no known motion sensor: look at the name on its chip, \
        \and at its VCC wire"

  fun acceleration sensor =
    Registers.wait
      (sensor, fn sensor => let val* started = start sensor in read started end, explain)
end
```

From its top:

- **`type started` has nothing behind it** in the part that programs see. Below, it is `Started of I2c.device`. Nobody
  outside can make one, so `read` can be called only with what `start` gave.
- **`start` asks who is there before it writes anything.** Two makers may have chosen the same address, and a byte
  that is harmless here can do something in another part.
- **Then it resets the part.** The board may have started again while the sensor went on, with the settings of the
  program before.
- **`val*` goes on where a step gives `Ok`.** Where one gives `Err`, that is what the whole function gives. So the
  steps stand below each other, and no failure is lost.
- `case reply of <<who:u8>> => ... | _ => NONE` takes the answer apart. [Bytes](bytes.md) shows how. `NONE` becomes
  `Err Unexpected`.
- **`read` doubts three zeros.** A sensor that lost its power for a moment answers again, but sleeps, and says 0 for
  everything. A falling one says that too. So the library asks whether it is awake. Look for this in your part's
  sheet: what does it say when it has not measured?
- **`acceleration` is `start` and `read` in one**, for a program with nothing else to do. `Registers.wait` calls the
  two until there is an `Ok`, and says the first failure in the words of `explain`.
- `explain` says what to look at, and not what the program thinks of it.

`thousandths` is arithmetic and touches no part. You could try it as `wetness` was above.

## The directory

| File | What it is |
|---|---|
| `soil/soil.sml` | The library. It must be there, with a structure `Soil` |
| `soil/soil.toml` | Only if the library uses others: the one line `libraries = [...]`, and nothing else |

- **Pins and processes stand in the project file of the program**, never in that of a library. A library that needs a
  process gives the function that it runs, as [`Grid.scan`](programs-with-libraries.md#a-library-that-has-the-process)
  is.
- **A library sees only the libraries that its own file names.** What the program names does not count. If `soil` uses
  `Registers` without the line, the build says what to write and where.
- A program sees only those that it names itself. One with `libraries = ["robot"]` that also calls `Motor.set` has to
  name `motor` too.
- A library that a program names and does not use adds nothing to what goes on the board.
- There is no list of libraries on the internet, and nothing is fetched when you build.

### Changing a library of SML/M

Your project's directory comes first. If it has a `servo/servo.sml`, that is the library `servo`, also for another
library that uses it. So copy the directory `libraries/servo` of SML/M beside your project file, and change the copy.
Copy the directory, not the file: a `servo.sml` beside your program is not looked at.

### Taking a library from somebody

Look at three things before you copy it:

- **Links.** A file in a directory can be a link, a name that leads to another file somewhere on your computer. If
  somebody sends you a directory, its links come with it. The build follows them and reads what is there, and copying
  the directory can put the text of a file of yours into your project. On a Mac or on Linux this shows the links of
  the directory that you got, and nothing if there are none:

  `find Downloads/soil -type l`

  A library needs none. Delete them, or ask why they are there.
- **Its name.** Copy only the directory of the library that you want. Another one beside it, with the name of a
  library of SML/M such as `registers`, takes that one's place in your program and in every library that uses it, and
  the build does not say so.
- **What it does.** A library is code that runs in your program. With the parts that you hand it, it can do what your
  program can, and it cannot reach the others. So read it.

Then copy the directory beside your project file, and name it in `libraries`.

## Bytes that are only lent, and regions

You can write a library for a part on two wires with `Registers.read` and `Registers.write` and never come here. This
is for those who want to know how `registers` works, or whose part is not on two wires.

### Bytes that are only lent

`Registers.read` does not give you the bytes that came. It gives them to **your function**, and gives you what that
makes of them:

```toml
libraries = ["registers"]

[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
(* The number that an MPU6050 has in its register 0x75, by which one knows it. *)
fun number sensor =
  Registers.read (sensor, 0x75, 1, fn reply =>
    case reply of
      <<who:u8>> => SOME (U8.toInt who)
    | _ => NONE)

fun main {sensor : I2c.device} =
  case number sensor of
    Ok who => Log.line ("it is number " ^ Int.toString who)
  | Err _ => Log.line "it does not answer"
```

The bytes lie in the memory of the driver, the part of SML/M that talks to the two wires. There they are not copied,
which saves time and memory. But the next answer goes to the same place. So they are lent to your function, until it
comes back, and two things follow:

- **Take out what you need**, a number or several. Whoever tries to give away the bytes themselves, `fn reply => SOME
  reply`, is told `copy the result to the heap before returning it`. That is `fn reply => SOME (Bytes.copyHeap
  reply)`.
- **Do not wait in it.** `Process.sleep` in this function is refused, since `the driver lends its memory until the
  callback returns`.

In a signature the word `local` says that something is lent. `local (local bytes -> 'a option)` has it twice. The
inner one: your function gets bytes that it must not keep. The outer one: `Registers.read` does not keep your function
either.

### `registers`, whole

```sml registers/registers.sml
(* Registers: a part on an I2C bus, and its numbered bytes.  A library that knows such a
   part stands on this one.

   All its functions wait by sleeping, so a message to the process that calls stays in its
   mailbox meanwhile.  They wait for the end of an exchange, which the bus bounds, and
   before it for a bus that still has another one, for as long as it has. *)
structure Registers :> sig
  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end the exchange in its time.
     Unexpected: something answers, and not as this part does.
     Of a write that failed the part may have taken the byte, so after each of the
     three the part is started again. *)
  datatype error = NoAnswer | Bus | Unexpected

  (* Reads so many bytes from a register on, in one exchange, and gives what the
     function makes of them.  Where it makes nothing of them, they are Unexpected.  More
     than the bus has room for end the process: that is 32, and 8 on a T-Deck. *)
  val read : I2c.device * u8 * int * local (local bytes -> 'a option) -> ('a, error) result

  (* Writes a byte into a register.  Once it returns Ok, the part has acknowledged it. *)
  val write : I2c.device * u8 * u8 -> (unit, error) result

  (* exchange (part, count, send, take) sends the bytes that send puts together and reads
     so many back, in one exchange, and gives what take makes of them, as read does: for
     a part that is not told a register and one byte.  The room is that of read, each way. *)
  val exchange :
    I2c.device * int * local (local Buffer.writer -> (unit, Buffer.buildError) result)
      * local (local bytes -> 'a option) -> ('a, error) result

  (* wait (part, read, explain) asks by read until there is a reading, without end, and
     gives that: a plain reading.  It asks again a second after each failure.  Of the
     first it says with Log.line what explain makes of it, and nothing of the later
     ones. *)
  val wait : I2c.device * local (I2c.device -> ('a, 'e) result) * local ('e -> string) -> 'a
end = struct
  datatype error = NoAnswer | Bus | Unexpected

  fun pause () = Process.sleep (Time.fromMilliseconds 1)

  (* Takes the outcome of the exchange that was begun.  To give it up instead would leave
     the bus busy for every later call. *)
  fun finish (part, take) =
    case I2c.answer (part, take) of
      Ok (SOME value) => Ok value
    | Ok NONE => Err Unexpected
    | Err I2c.Answer.Empty => (pause (); finish (part, take))
    | Err I2c.Answer.NoAnswer => Err NoAnswer
    | Err I2c.Answer.Timeout => Err Bus
    | Err I2c.Answer.Unavailable => Err Bus

  (* Starts an exchange.  A bus is busy until it has let go of the last one, and until
     the outcome of that is taken: one that the program left is dropped here. *)
  fun begin (part, count, send : local (local Buffer.writer -> (unit, Buffer.buildError) result)) =
    case I2c.exchange (part, count, send) of
      Ok () => Ok ()
    | Err I2c.Exchange.Busy =>
        ( ignore (I2c.answer (part, fn _ => ()))
        ; pause ()
        ; begin (part, count, send) )
    | Err I2c.Exchange.Unavailable => Err Bus
    | Err I2c.Exchange.TooLarge => General.unreachable ()
    | Err (I2c.Exchange.Callback _) => General.unreachable ()

  fun exchange (part, count, send, take) =
    case begin (part, count, send) of
      Ok () => finish (part, take)
    | Err error => Err error

  fun read (part, first, count, take) =
    region r limit 32 in
      case begin (part, count, (fn room => Buffer.buildInto (room, <<first:u8>>)) at r) of
        Ok () => finish (part, take)
      | Err error => Err error
    end

  fun write (part, register, value) =
    region r limit 32 in
      case begin (part, 0, (fn room => Buffer.buildInto (room, <<register:u8, value:u8>>)) at r) of
        Ok () => finish (part, fn _ => SOME ())
      | Err error => Err error
    end

  fun wait (part, read, explain) =
    let
      fun ask said =
        case read part of
          Ok reading => reading
        | Err error =>
            ( if said then () else Log.line (explain error)
            ; Process.sleep (Time.fromSeconds 1)
            ; ask true )
    in
      ask false
    end
end
```

- **`begin` and `finish` belong together.** `begin` sends the question and `finish` takes the answer. Between the two
  the wires work, and the process sleeps for a thousandth of a second and looks again.
- **An answer is always taken.** One that nobody takes keeps the part busy for every later question. So `finish` never
  gives up. It need not where the driver ends each exchange, also one that failed, as it does on a Pico. On a board
  whose two wires can hang for good, the call waits with them. And `begin` drops an answer that the program itself has
  left behind. It waits for as long as the wires are busy.
- `I2c.Exchange.TooLarge` says that more bytes were asked for than there is room for. That is a mistake in the program
  and no loose wire, so it stops the program.
- `wait` calls itself with `true` once it has said its line, so it says only one.

### Regions

What a program makes while it runs, such as a list, goes into its **heap**, and now and then the process stops for a
moment to clean that up. A sensor that is read fifty times a second should add nothing to it. So `registers` uses a
**region**: a piece of memory that is given back at its `end`. [Regions](standard-ml.md#regions) has all about them.
In `Registers.read` above, `(fn room => ...) at r` needs it.

The function `fn room => ...` puts together what is sent. It has to remember `first`, the number of the register, so
it is itself something that is made. `at r` puts it into the region `r`, and `limit 32` is how many bytes there may be
in it. Without the region the library would do the same, and leave a few bytes in the heap at each call.

To have the compiler check that a function adds nothing to the heap, write `@noheap` in front of its `fun`.

For a part on [SPI](spi.md), write the same two functions with `Spi.exchange` and `Spi.answer`.
