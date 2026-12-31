# Programs with libraries

A library is a ready-made part of a program: it knows a sensor, a motor or a speaker, so that your program need not.
This page begins with a program for one part, goes on to two parts, and ends with work that goes on beside the rest.
[Libraries](libraries.md) has the list of them all.

You need a board that runs your first program, as on [the first page of the guide](../guide/1-first-blink.md). The
pins here are those of a Raspberry Pi Pico, but for the last program, which is for a micro:bit. Each program is a
project of its own: the first block goes into its `.toml` file and the second into its `.sml` file.

**These programs were run beside made-up parts, not on a board.** Join a part only while the USB cable is unplugged,
and as the page about it shows.

## One part

### A tune that plays to its end

The buzzer is a passive piezo one, between `GP18` and `GND`. [Playing a tune](tones.md#what-to-wire) says which buzzer
that is, and why no other may be joined to a pin.

```toml
libraries = ["tone"]

[devices]
speaker = { at = "GP18", end = "low" }
```

```sml
(* Each note is a pitch in hertz and a length in thousandths of a second. *)
val tune = [(262, 400), (330, 400), (392, 400), (523, 800)]

fun main {speaker : Pwm.output} =
  ( Log.line "it begins"
  ; Tone.melody (speaker, tune)
  ; Log.line "it is over" )
```

`smlm run` shows `main: it begins`, and `main: it is over` two seconds later.

- `libraries = ["tone"]` stands above every table. It gives the program the functions that begin with `Tone.`: the
  library's name, with a capital.
- The line `speaker = ...` says which pin is meant. The library names no pin. It gets what is joined there from you,
  as the first thing in the brackets: `Tone.melody (speaker, tune)`.
- `Tone.melody` comes back when the last note is over. Until then this program does nothing else.

### A servo that turns

A servo has three wires. The one for the signal goes to `GP16`, and it needs [a supply of its own](motors.md#a-servo).

```toml
libraries = ["servo"]

[devices]
servo = { at = "GP16", end = "low" }
```

```sml
(* The servo turns to one side and to the other, again and again. *)
fun wave servo =
  ( Servo.set (servo, 45)
  ; Process.sleep (Time.fromSeconds 1)
  ; Servo.set (servo, 135)
  ; Process.sleep (Time.fromSeconds 1)
  ; wave servo )

fun main {servo : Pwm.output} = wave servo
```

`Servo.set` is not like `Tone.melody`: it comes back at once, while the servo still turns. So the program gives the
servo a second. Without the two lines with `sleep` it would be sent back before it had got anywhere.

`servo` is the name of the library in the first line, and in the second place a name of yours for what is on `GP16`. A
second servo is a second line, such as `arm = { at = "GP18", end = "low" }`, and `Servo.set (arm, 90)`.

**Ask of every call what has happened when it comes back, and how long that can take.** The page of each library says
it, and [a table](writing-a-library.md#what-a-call-has-done-when-it-comes-back) has them side by side.

## Two parts

### A pointer that follows a sensor

The servo again, and an MPU6050, a sensor that tells how it is tilted. It is wired [by four wires](i2c.md#wiring).

```toml
libraries = ["mpu6050", "servo"]

[devices]
imu = { at = "I2C", address = 0x68 }
servo = { at = "GP16", end = "low" }
```

```sml
(* The angle for a pull along the sensor: 90, the middle, when it lies flat. *)
fun angle pull = 90 + pull * 45 div Mpu6050.g

fun follow (imu, servo) =
  let
    val {x, ...} = Mpu6050.acceleration imu
  in
    Servo.set (servo, angle x);
    follow (imu, servo)
  end

fun main {imu : Mpu6050.sensor, servo : Pwm.output} = follow (imu, servo)
```

Tilt the sensor and the servo leans with it.

- **Two parts are two lines in the project file, two names in `libraries`, and two calls**: read the one, set the
  other, and again. Nothing else joins them.
- `Mpu6050.acceleration` gives three numbers, and `{x, ...}` takes the first. They are whole numbers, in thousandths
  of the earth's pull, and `Mpu6050.g` is the earth's pull itself, 1000. Which unit goes with which library stands in
  [a table](writing-a-library.md#numbers-and-their-units).
- The arithmetic is a function of its own, `angle`. So you can change it without a look at the rest. It goes from 45
  degrees, with the sensor on one side, to 135 on the other. A servo that is sent [past its own
  stop](motors.md#at-the-ends-of-its-travel) gets warm and wears out, and many stop before 0 and 180.
- There is no `sleep`, since each `acceleration` takes a fifth of a second.
- If a wire of the sensor comes loose, the program says a line such as `main: no motion sensor answers: look at its
  four wires, then at its address`, and the servo stays where it is. `acceleration` asks again each second, and the
  program goes on when the sensor is back. Unplug the USB cable and the servo's supply before you touch a wire.

Sometimes a program must do something about a sensor that is away. Then use the two calls `Mpu6050.start` and
`Mpu6050.read`. Each tries once, and gives `Err` where that fails. [`examples/tilt`](../../examples/tilt/tilt.sml)
colors a strip of LEDs in this way, and makes it red while the sensor is away.

### A robot that turns at a wall

This one drives ahead, and turns while something is nearer than 30 cm. It has two motors, on a DRV8833, and an HC-SR04
in front, a sensor of distance. [Servos, motors and a robot](motors.md#a-robot) and [Measuring a
distance](distance.md#the-wiring) show how each is joined. **Read both before you join a battery.**

```toml
libraries = ["hcsr04", "robot"]

[devices]
sonar = { at = "PULSES", line = "GP14", trigger = "GP15" }
left_forward = { at = "GP2", end = "low" }
left_back = { at = "GP4", end = "low" }
right_forward = { at = "GP6", end = "low" }
right_back = { at = "GP8", end = "low" }
```

```sml
fun run (sonar, robot) =
  ( case Hcsr04.millimeters sonar of
      SOME distance =>
        if distance < 300 then Robot.drive (robot, 50, ~50)
        else Robot.drive (robot, 50, 50)
    | NONE => Robot.stop robot
  ; run (sonar, robot) )

fun main {sonar : Hcsr04.sensor,
          left_forward : Pwm.output, left_back : Pwm.output,
          right_forward : Pwm.output, right_back : Pwm.output} =
  run (sonar, {left = {forward = left_forward, back = left_back},
               right = {forward = right_forward, back = right_back}})
```

- `Robot.drive (robot, 50, ~50)` gives the left motor half its power ahead and the right one half back, so the robot
  turns on the spot. `~50` is minus 50.
- `Hcsr04.millimeters` gives `SOME distance` or `NONE`. **`NONE` stops the robot.** It can mean that nothing is within
  4 m, but a wire that came off looks the same. In a large room the robot may stand still for that reason.
- `end = "low"` stops the motors when the program ends or makes a mistake. **It does nothing while a program hangs**,
  so put a switch into the battery's wire, and try the robot first with its wheels off the ground. [What a pin does
  when your app ends](when-your-app-ends.md) has the rest.

More with two parts:

| Example | What it joins |
|---|---|
| [`examples/tilt`](../../examples/tilt/tilt.sml) | An MPU6050 and a strip of LEDs |
| [`examples/robot`](../../examples/robot/robot.sml) | A sensor that sees something move, and two motors |
| [`examples/color_lamp`](../../examples/color_lamp/color_lamp.sml) | A phone and a strip of LEDs on an nRF54L15-PDK. **Any phone nearby can set the color:** there is no password. Not tried: the board's firmware offers no strip yet |

## Work that goes on apart

Let the pointer follow the sensor while a tune plays. In one line of work that cannot be: `Tone.melody` comes back
after the last note, and until then nobody reads the sensor. So the tune gets a **process** of its own. [Two things at
once](../guide/5-two-things-at-once.md) shows what that is.

```toml
libraries = ["mpu6050", "servo", "tone"]

[devices]
imu = { at = "I2C", address = 0x68 }
servo = { at = "GP16", end = "low" }
speaker = { at = "GP18", end = "low" }

[[process]]
entry = "main"

[[process]]
entry = "music"
```

```sml
fun angle pull = 90 + pull * 45 div Mpu6050.g

fun follow (imu, servo) =
  let
    val {x, ...} = Mpu6050.acceleration imu
  in
    Servo.set (servo, angle x);
    follow (imu, servo)
  end

fun main {imu : Mpu6050.sensor, servo : Pwm.output} = follow (imu, servo)

val tune = [(262, 400), (330, 400), (392, 400), (523, 800)]

fun play speaker =
  ( Tone.melody (speaker, tune)
  ; Process.sleep (Time.fromSeconds 2)
  ; play speaker )

fun music {speaker : Pwm.output} = play speaker
```

- `main` is the program from above, and nothing in it has changed.
- Each `[[process]]` names a function to begin with, and each of the two takes the parts that it uses. A part belongs
  to one process.
- Write both tables. Without any, `main` runs by itself. With one for `music` alone, there would be no `main`.
- A process takes memory, so give one only to work that must go on by itself. Two parts in turn need none, as the
  pointer shows.

In [`examples/melody`](../../examples/melody/melody.sml) a tune plays beside a button that switches a lamp.

### A library that has the process

The 25 LEDs of a micro:bit have to be lit row by row, hundreds of times a second, whatever else the program does. The
library `grid` has the function for that, `Grid.scan`. Your project file makes a process of it:

```toml
libraries = ["grid"]

[devices]
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml
(* HELLO! moves over the micro:bit's LEDs.  Then a heart stays on them, while this
   process counts primes and never waits. *)
val heart = Grid.picture ["01010",
                          "11111",
                          "11111",
                          "01110",
                          "00100"]

fun prime (n, d) = d * d > n orelse (n mod d <> 0 andalso prime (n, d + 1))

(* Counts the primes below a million, again and again. *)
fun count (n, found) =
  count (if n = 1000000 then (2, 0) else (n + 1, if prime (n, 2) then found + 1 else found))

fun main () =
  ( ignore (Grid.scroll (Services.screen, "HELLO!"))
  ; case Grid.show (Services.screen, heart) of
      Ok () => count (2, 0)
    | Err _ => () )       (* the picture was not taken *)
```

- `name = "screen"` gives the process a name, and `Services.screen` is where the program sends to it. `Grid.show`
  sends a picture there.
- The ten pins and the process stand in your project file. A library never brings any of its own, so this one file
  shows all that a program uses. To begin, copy the project [`examples/heart`](../../examples/heart/heart.toml).

## Next

- [Libraries](libraries.md): all that there are, each with its page.
- [Writing a library](writing-a-library.md): your own, for a part that none of them knows.
