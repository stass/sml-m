# 37 Libraries and frameworks: the layers above the base

## Decisions every reader needs

- **Three layers, and none names one above it.** A *kind* of device with its driver gives raw access to hardware: operations that return at once (section 13). The *Basis* is the language's own structures. A *library* knows a part or a behavior, is written in the language, and may name other libraries. A new thing finds its layer by what it must know ("The layers"). A framework is a library whose function is handed the program's, and no layer of its own.
- **A library is functions over what its caller hands it.** It is handed devices and names no pin. The libraries that ship take no mailbox and wait in one way, by sleeping, so a call takes none of its caller's messages and reorders none, and two libraries are combined by calling one and then the other.
- **A library drops no refusal.** Its function does what its name says, waits until it can, answers why it could not, or ends the process at the library's own line. No wait has a count of the library's own: the driver bounds each.
- **A process is for what must go on, or fail, apart from the rest.** The scan of a matrix and a tune are such. The library supplies the function that the process runs, and the program's project file declares the process and every pin. A library's own file names other libraries and nothing else.
- **A program tells a process, reads a part, and is told by a message it chose.** Commands go down as messages of the library's type. Readings come up as the values of calls. A device that has something to say sends the message that the program gave `Process.watch` (section 13), and the program then reads. No library registers a callback.
- **One vocabulary over every library.** The first argument is what the call acts on. `start` gives a part that is ready, as the value that the other functions take. A quantity's name reads it, and `set` states an output. A reading is an `int` whose unit stands in one table, and in a name where a reader would guess it wrong. No library has a `stop`: the end of a holder is the base's (section 13, "Ends").
- **What a library decides is a pure function**, which a test runs with no device. The function that applies it and sleeps stands beside it.
- **A library is a directory, named in one line of the project file.** The build looks in the project's own directory and then among the libraries that ship with the compiler, and nowhere else. It elaborates each library once, against the Basis and the libraries that the library's own file names. There is no registry, no download and no version.
- **A library costs what the program uses of it.** Code that no entry reaches adds no byte to the image, and a library reserves no memory: a process's memory is stated where the process is declared.

## Context and requirements

The owner's direction of 26 December 2026 is that the base gives raw access to hardware and that what makes a screen of ten pads, a servo of a PWM output or a tune of a pitch is a library in the language (tracker `microbit_leds`). The base is the other sections': kinds for pins, PWM, analog inputs, color strips, the chip's temperature, I2C, byte streams and Bluetooth (sections 13, 29 and 31), devices handed to a process in the record of its entry, processes with typed mailboxes, timers and declared slots (section 12), and the ready-made firmware with `smlm new` and `smlm run` (section 28). Without this section a program is one source file and one project file, and two programs share nothing but the Basis.

The readers this section is judged by are three. A person who has never seen Standard ML wants a servo, a motion sensor, a lamp on Bluetooth or a small robot to work in the first hour and never writes C. The same person a month later opens a library to see how it works, and writes one. A product's engineer wants to see every cost. The catalog of what people build (records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a) names the first 25 libraries, each of them a part or a behavior.

What the section must give:

1. A program for each case of "The programs" that reads no worse than the best rival's program of the same behavior.
2. Programs that are right before they are short: no refusal dropped, no reading taken from a part that was not started, nothing lost that was asked for. Where that makes a program ugly, the library is changed.
3. A library that a person can open, copy and change, in the language alone.
4. Every process, its memory and every pin in the program's own project file, and every byte in the listing.
5. Nothing new in the language, and nothing weaker in section 12's isolation or section 13's rule that policy has the last word on a device.
6. Builds that need no network and give the same image twice, on any host.

The survey behind it read Arduino, CircuitPython, MicroPython, gpiozero, Johnny-Five, MakeCode, Espruino, TinyGo, embedded-hal and Embassy, Zephyr, ESPHome, Elixir Circuits with OTP, Toit, the Ada Drivers Library and Juniper (appendix C, [F1] to [F17]); appendix B says what is taken from each. Two findings carry the design. Every one of them reads a part by a call that may block, and people find that obvious. And each breaks where two things have a pace: in a program of one loop the person rewrites both as steps that the loop keeps calling, as CircuitPython's animations are written [F2]; gpiozero puts a thread behind a line and MakeCode repeats each `forever` in the background [F4] [F6]; Erlang gives each a process [F12]. Processes are what this runtime has, and they are not free: a class at the least heap takes 16,072 bytes (section 16), on boards whose arenas hold 80 to 264 KB.

## Overview

### The layers

| Layer | What it is | What it may know | What it offers | Written in |
|---|---|---|---|---|
| Kind | One kind of device and its driver (section 13) | One unit of a chip, and nothing of what is wired to it | Operations that return at once, a watch, an end | C in a port, and a declaration |
| Basis | The language's own structures (section 4) | Numbers, text, data, processes and time; of devices, each kind's structure and the values it takes | What every program needs | The language, inside the compiler |
| Library | A part, or a behavior | A part's data sheet and the kinds it is wired to; or time and values alone; other libraries | Functions over what the caller hands it; where something must go on apart, the function that a process runs | The language |

**Where a new thing goes** is decided by what it must know, in this order:

1. It needs an interrupt, a deadline shorter than a process's turn, a register of the chip or a stack beside the engine: a **kind**, in C, with a declaration. The waveform of a color strip, an echo timed in microseconds and a radio are kinds. Section 13 says what a kind is; this section adds none.
2. It knows the data sheet of a part that is wired to kinds: a **library of a part**. A servo, a motor bridge, an MPU6050, a button.
3. It knows time and values and no part: a **library of a behavior**. A blink, a fade, a tune, the debouncing of a contact, an effect on a strip.
4. Otherwise, where every program needs it and it knows neither a part nor a pace: the **Basis**.

Whatever can be written in the language over the kinds is not a kind, and whatever knows a part, a pace or what a color looks like to a person is not the Basis.

**What the rule moves, and what it leaves.** `Color.rgb` and `Color.rgbw` make the `u32` that `ColorLed.set` takes: they are the makers of a kind's value and stay in the Basis, so a program of plain colors names no library. `Color.dim` and `Color.wheel` know what a color looks like to a person: they move to the library `strip`, beside its effects (owner's question, below). `ColorLed` is a kind, since no process can make a strip's waveform, and stays. `Bluetooth.read`, `write` and `advertise` are the surface of their kind, written in the Basis because the forms below them lend memory (section 13, "A library over a kind"), and stay. The candle is an example and stays one; its flicker is an effect for the library of strips.

**Frameworks.** A framework is a library whose function is handed the program's functions and decides when they run: the loop of a state machine, a menu, a robot's drive. It runs in a process that the program declares and is a library by every rule of this section. The language has no functors, so it takes its parts as arguments of a function. None ships in 0.1, none is designed here, and no program below needs one.

**Displays.** A panel and its bus are kinds, and drawing is a library. Neither is designed here.

### A library is functions

A library's functions take the device, or the devices, that the caller holds: `Servo.set (servo, 90)` on a `Pwm.output`, `Mpu6050.start imu` on an `I2c.device`. The device came to the caller in its entry's record, from a line of the project file (section 13), so the library opens nothing and names no pin, as a module of Espruino is handed its bus and a driver of TinyGo its bus value [F7] [F8]. Two parts of one sort are two devices and two calls: a library has no instance to declare.

**It waits by sleeping, and holds no mailbox.** Where something needs time, a delay that a data sheet asks for, an exchange on I2C whose outcome comes later, a strip that still sends its last frame, the function sleeps a thousandth of a second and asks again. `Process.sleep` looks at no mailbox and loses no message (section 12), so whatever was sent to the caller meanwhile waits in its ring, in its order. The watch of the device is not used by the library: it is the program's, for a message of the program's choosing. A function that waited on the caller's mailbox would take every other message in its turn (the sequence of the [note on waiting](../language/waiting.md)). This is a rule of the libraries that ship, which their signatures show and review keeps; the language does not give it to every library, since a function that is handed a mailbox can receive from it. The functions that a library of registers is handed run while a driver lends its memory, where no wait can be written (section 5).

**The driver owns every bound.** A library's wait has no count of its own. An exchange that I2C accepted has one outcome within the bus's bound, which the driver keeps until it is taken (section 13): the library asks until it has taken it, since an outcome that nobody takes leaves the device busy for every later call. A start that the bus refuses as busy is asked again until the bus lets go or says that it is of no use, and a strip until its frame is off the wire. So each wait ends by a bound of section 13 or 29. Until a driver bounds a bus that never lets go, such a wait does not end (tracker `bus_that_never_reports`).

**How long a call may wait is part of its contract**, and the guide states it for each function that sleeps: a reading over I2C, the bus's bound for an answer; `Strip.fill`, a frame's time on the wire; `Tone.melody`, the length of the tune. Meanwhile the caller's mailbox is a ring as ever: a sender may be answered `Full`, the signals of one watch merge, and a message that asks for a stop is met after the call (section 12). A program that must answer sooner calls the library's pure function from its own loop, or gives the wait a process.

**It drops no refusal.** What a kind refuses, a library's function meets in one of three ways, and `ignore` of a kind's answer is none of them.

- *It waits*, where waiting ends the refusal: the busy strip, the busy bus.
- *It answers*, where the cause lies outside the program and may pass: a part that is unplugged, a bus that failed. The program's match says what follows.
- *It ends the process*, by `General.unreachable` at the library's own line (section 4), where no board that ships gives the refusal: a PWM output that cannot make a servo's pulse, a reply longer than a board has room for. The process's outputs then go to the ends that their lines state (section 13), which stops a motor whose lines say `end = "low"`, as the examples' do; the report names the library's file and line (section 17); and section 12's policy says what follows. A program in the language that asks for the ends of every shipped library's range runs at each board's checkpoint, so a board that refuses one fails there and not in a person's program.

### When a library has a process

**A process is for what must go on, or fail, apart from the rest, and for nothing else.** The scan of the micro:bit's 25 LEDs must light a row every three thousandths of a second while the program computes. A tune must go on while buttons are read. A wait on a slow or failing part must not hold up a duty beside it. Each is a process, with its own memory and its own turn (section 12). A device that two processes need has one holder (section 13), and the other sends to it: the holder is a process whether or not it has a pace. A function that only serializes one caller's calls is no reason for a process, nor is a slow part where nothing waits beside it: its function sleeps.

**The library supplies the entry, and the program declares the process.** The function has an entry's type: a record of devices or `unit`, and a mailbox. The program's project file has the `[[process]]` table that names it, `entry = "Grid.scan"`, with the class's name, its memory and what happens at a fault, and the `[devices]` lines of its record. So the reader of one project file sees every process, its memory and every pad, and nothing of a program's lifetime is chosen by a file that the program did not write. Each library that has an entry ships an example that is a whole project, to be copied.

- **A process that is only told** needs nothing of the program's types. The program reaches it by the service that the class's name gives, and the library wraps the send: `Grid.show (Services.screen, heart)`. The function takes the service as its first argument, as a function of a part takes the device, and answers what the send answered. A library names no service itself, since it is elaborated without the program.
- **A process that tells** sends a message of the program's own type, which a library cannot know. The program writes the entry, one line that hands the library's function a constructor of its message type and the service to send to: `fun presses (devices, inbox) = Presses.serve (Button, Services.main) (devices, inbox)`, and the message that arrives is `Button Presses.Pressed`. It is the watch's rule again: the program chose the message.
- **A second process of one library** has an entry of its own of one line, whose record names its own fields, since two classes of one entry cannot each have a line for one field (section 13, "Choosing a device").

### Combining two devices

There are three ways, and a program's shape says which.

1. **In turn, in one process.** Read one, set the other, sleep, again. A servo that follows a knob, a strip that follows a motion sensor and a robot that drives while something moves are this.
2. **By a message for each device that speaks.** The program sets the watch of each with a message of its own type and receives; on each message it calls that device's library. A lamp whose color a phone sets, with a button beside it, is this.
3. **A process for each pace.** Two entries in the project file; one tells the other by a message. A tune while buttons are read is this.

The first needs nothing but calls. The second is section 13's watch. The third is section 12's processes. No fourth mechanism joins devices: no value that follows another by itself, as gpiozero's `source` does with a thread for each pair [F4], and no callback that a library keeps.

### Behaviors

A behavior is what changes over time and knows no part. What it decides is a pure function: from a state, and what was just seen, to the next output and the next state. Tests run it with no device and no fake ("Verification"). Where a program wants the behavior as one call, a second function applies the pure one to a device and sleeps between its steps: `Tone.melody (speaker, tune)`. A program that wants it beside other work in one process calls the pure function from its own loop. This is the project's rule that decisions are pure and effects stand at the edge, and what functional reactive languages for small boards do with signals [F15].

A button is the first case. Its contacts bounce when they close, so a press is not a change of the pin: `Button.pressed` is true once when the button has been found down at two looks in a row, by a pure step over the count of such looks, and a program asks it every hundredth of a second or so. `Button.down` is the pin as it is. CircuitPython's debouncer keeps an interval of stability to the same end [F2].

### The vocabulary

Every library that ships follows it, and the guide for a library's author states it with examples. Its words are the owner's to approve ("Risks and open questions").

| What | Form | Rule |
|---|---|---|
| What a call acts on | The first argument | A device, the value that `start` gave, or a process's service |
| A part made ready | `start part` | Where a part must be asked or told something first. It asks the part who it is, wakes it and sets what the library's arithmetic assumes, and gives the value that the other functions take, of a type of the library's own that holds the device: no reading can be asked of a part that was not started. It answers a result where the part can fail to answer, and the value alone where nothing can fail. A part that fails later is started again |
| A reading | The quantity's name, `acceleration`, `temperature`; `read` where a part has one | Measures once, now, and may sleep. One name for one quantity in every library that has it, as Zephyr's channels and CircuitPython's drivers have [F10] [F2]. What the part cannot give is an `Err` or `NONE`, never a number that could be a reading |
| An output | `set (thing, value)` | States what the output is to be, as `Pin.set` and `Pwm.set` do. A value outside the range is held to it, as `Color.rgb` holds its parts: a servo told 200 degrees goes to 180 |
| Being told | `Process.watch (device, inbox, message)` and then the reading | The base's one function. A part's interrupt line is a pin of the entry's record |
| A behavior | A name for what it does, `melody`, `fill` | Returns when it is done |
| A number with a unit | `int`, by the table below | Rounded to the nearest, a half away from zero, so that a reading and its opposite differ by the sign alone. A library whose own arithmetic needs fractions computes in `f32` and answers whole numbers |
| A failure of a part read through registers | `Registers.error`: `NoAnswer`, `Bus`, `Unexpected` | One datatype for the libraries of such parts, given a further name in each by datatype replication (section 4), so two libraries' readings pass their errors on in one `let` of `val*` |
| The end | Nothing | The end policy of the device's line (section 13). No library has `stop`, `close` or `deinit` |

**Units.** The unit is the one that people say, in thousandths where whole ones are too coarse: thousandths of g, of a degree Celsius and of a percent of humidity; millimeters; degrees for an angle; a percent, signed where a direction matters, for a motor's power; hertz; 0 to 255 for a part of a color. The guide has the table with each function's range. Where a reader would guess the unit wrong, a name carries it: a function, `millimeters`; a constant for the scale, `Mpu6050.g`, which is one g as `acceleration` counts it; or the type, a `Time.duration` that `Time.fromMilliseconds` makes.

**Errors.** `NoAnswer` says that the part did not acknowledge: the wiring, or the address. `Bus` says that the bus failed, or did not end the exchange in its time. `Unexpected` says that something answers, and not as this part does. Of a write that failed the part may have taken some bytes, so the three have one answer, to start the part again, and are shared only by libraries whose `start` may be repeated. A library whose part must not be told a thing twice declares its own errors; the kind's cases stay for a program that uses `I2c` itself; and `Result.mapErr` joins two types where a program chains them (section 4). A reading stands inside a result, and a match that leaves a case out does not build: the line that says what the program does with a part that is unplugged is in the program, where TinyGo's reading of an acceleration returns no error and CircuitPython's raises [F8] [F2].

### How a library enters a program

**A library is a directory** that holds a source file of its name and, where it names other libraries, a project file of its name: `servo/servo.sml`, `mpu6050/mpu6050.sml` and `mpu6050/mpu6050.toml`. **The project file names it**, in one line before its tables:

```toml
libraries = ["servo"]
```

**A name is no path.** It is lower-case letters, digits and `_`, begins with a letter and has a bounded length; `spec/budget`, which has the project file's keys, states the form and the bounds: the names of one file, the libraries of one build, and the bytes of their sources together. No name can spell a separator or a parent, so no text of a project file names a file outside the two places below. That, and no more, is what the build promises of the file system ("Security").

**Two places, in one order.** The build looks for the directory `NAME` in the project's own directory and then among the libraries that ship with the compiler, which it finds from its own place as it finds the verifier; a product's build may state that second place on the command line. There is no other place, no variable of the environment and no network. A library is taken whole from one place, its source and its project file together, and a directory of the project that has the name and no readable source of the name is refused: the shipped library is not taken in its stead. A directory of the project therefore stands in for a shipped library of its name: that is how a person changes one, by copying it into the project, and how a friend's library is used. The listing gives each library's place, and `smlm run` names each library of the project that is used in the place of a shipped one, also where only another library names it. Arduino finds a library by the header it satisfies over several folders and settles two candidates by a priority and a warning [F1]; two places and a stated choice are what is left when that failure is taken out.

**Each library is elaborated once, against the Basis and what its own file names**, as a basis file of MLton is, which the basis of whoever names it does not affect [F17]. A library sees the Basis, with the structures of the kinds, and the structures and signatures of the libraries in its own `libraries` line, and nothing else: not a library that the program or another library names before it, not the program's `Services`. So a library that builds in one project builds in every project. The program sees the Basis and the libraries of its own line in the same way. A datatype of a library is one type for everybody who sees it, so two libraries that name `registers` share its errors. A library that names itself through others is refused with the chain.

**A library gives structures and signatures, and nothing else.** A declaration of its top level that would put another name into whoever names it, a `val`, `fun`, `datatype`, `type` or `open`, is refused with its place; inside a `local` it may stand. Among the Basis, the structures that the build makes for the kinds and for `Services`, and all libraries of one build, no two declare a structure or a signature of one name: the second is refused with both places, since it would shadow the first without a word for whoever names both. A program may still declare a structure of a library's name, as it may one of the Basis's (section 4); an entry that its project file names means what the name means at the end of the program, as it does without libraries.

**A library's project file holds the key `libraries` and nothing else.** Another key or a table is refused with its place and with what to do: a process and a pin are declared in the program's project file.

**A source has a name that no host changes.** A library's file is known as `NAME/NAME.sml` with its place, the project or the shipped libraries, in diagnostics, in the listing and in the image's debug locations (section 17). No path of an installation or of a person's directories enters the image, so two hosts build the same bytes. An error in the program names the program's line, and where it shows a declaration of a library, that file and line. The build writes over no file that it read, a library's included, as it refuses to write over the program's source.

**Unused code is never emitted.** The roots of an image are its entries (section 8), so a function, a value or a datatype of a library that no entry reaches has no instance: a program that names a library and uses nothing of it builds the image that it builds without the line, byte for byte. Its top-level values are evaluated at the build all the same, within the build's bound (section 8), so a library that is wrong can stop a build that does not use it.

**The evaluator** is given the same sources in the same order and environments, so every differential test covers a library's code as it covers the Basis's. **What ships** is the repository's `libraries/` directory, each library with its tests and its example, in the release's archive beside the compiler; a compiler that is told no other place uses the libraries of its own archive.

### The programs

Each program below is written in the language of section 4 with nothing added to it: with the sources of its libraries before it in one file, in the order above, it is typed, compiled and passed by the verifier ("Costs"). Each names the board whose pads its project file has. Four are here, each for a rule; the guide has these and the others, in the order of a beginner's path: one part, two parts, work that goes on apart.

**One part: a servo that follows a knob**, on the KB2040.

```toml
libraries = ["servo"]

[devices]
knob = "A0"
servo = { at = "D9", end = "low" }
```

```sml
(* A servo that turns as far as the knob is turned. *)

(* The knob's reading, 0 to 65535, as an angle from 0 to 180 degrees. *)
fun angle reading = reading * 180 div 65535

fun follow (knob, servo) =
  ( Servo.set (servo, angle (Analog.read knob))
  ; Process.sleep (Time.fromMilliseconds 20)
  ; follow (knob, servo) )

fun main ({knob : Analog.input, servo : Pwm.output}, _) = follow (knob, servo)
```

Arduino's own example [F1], without its comments:

```text
#include <Servo.h>
Servo myservo;
int potpin = A0;
int val;
void setup() { myservo.attach(9); }
void loop() {
  val = analogRead(potpin);
  val = map(val, 0, 1023, 0, 180);
  myservo.write(val);
  delay(15);
}
```

The two do the same and are of one length: a reading, an angle, a pause. Here the pins stand in the project file and are refused at load when another app has them, and the servo goes slack when the program ends. A servo whose travel has other limits than the library's is the library copied into the project, with two numbers changed.

**Named operations: a robot that drives while something moves**, on the KB2040, whose pads D2, D4, D6 and D8 have a counter each (section 29).

```toml
libraries = ["robot"]

[devices]
eye = { at = "D10", pull = "down" }
left_forward = { at = "D2", end = "low" }
left_back = { at = "D4", end = "low" }
right_forward = { at = "D6", end = "low" }
right_back = { at = "D8", end = "low" }
```

```sml
(* A robot that drives ahead while its sensor sees something move. *)
fun run (eye, robot) =
  ( if Pin.read eye then Robot.forward robot else Robot.stop robot
  ; Process.sleep (Time.fromMilliseconds 50)
  ; run (eye, robot) )

fun main ({eye : Pin.input, left_forward : Pwm.output, left_back : Pwm.output,
           right_forward : Pwm.output, right_back : Pwm.output}, _) =
  run (eye, {left = {forward = left_forward, back = left_back},
             right = {forward = right_forward, back = right_back}})
```

gpiozero's robot of the same behavior [F4]:

```text
from gpiozero import Robot, Motor, MotionSensor
from signal import pause
robot = Robot(left=Motor(4, 14), right=Motor(17, 18))
pir = MotionSensor(5)
pir.when_motion = robot.forward
pir.when_no_motion = robot.stop
pause()
```

Both say `forward` and `stop` and no number. gpiozero's two callbacks are our one line of `if`, with no thread behind it. Its four pin numbers are our four lines of the project file, which also say that the motors stop when the program ends or faults; a sensor that came off its wire reads as no motion. `robot` names `motor`, and the program names `robot` alone.

**A part that can fail: a tilt sensor that colors a strip**, by the names of the KB2040, where it runs once that port has an I2C controller (plan M9b.8c).

```toml
libraries = ["mpu6050", "strip"]

[devices]
imu = { at = "I2C", address = 0x68 }
strip = { at = "D5", pixels = 8 }
```

```sml
(* Tilt the sensor and the strip changes color: green to the sides, blue to the
   front and back.  A strip that is red says that the sensor does not answer. *)
fun shade tilt = Int.min (255, abs tilt * 255 div Mpu6050.g)

fun main ({imu : I2c.device, strip : ColorLed.strip}, _) =
  let
    (* Asks for the sensor once a second until it is there. *)
    fun find () =
      case Mpu6050.start imu of
        Ok sensor => follow sensor
      | Err _ =>
          ( Strip.fill (strip, Color.rgb (255, 0, 0))
          ; Process.sleep (Time.fromSeconds 1)
          ; find () )

    (* Colors the strip 50 times a second, and looks for the sensor again once a
       reading fails. *)
    and follow sensor =
      case Mpu6050.acceleration sensor of
        Ok {x, y, z = _} =>
          ( Strip.fill (strip, Color.rgb (0, shade x, shade y))
          ; Process.sleep (Time.fromMilliseconds 20)
          ; follow sensor )
      | Err _ => find ()
  in
    find ()
  end
```

The program has two states and a function for each. No reading is asked of a sensor that did not start: `acceleration` takes what `start` gave, and handing it the device does not build. A sensor that is unplugged shows as a red strip, and plugged in again it is started again. `Strip.fill` waits for a busy strip, cannot fail and needs no match.

**The library behind it**, `mpu6050`, is forty lines that the guide shows whole. Its signature gives a program the type `sensor`, the errors, `g`, `start` and `acceleration`, and hides how a sensor is made. The reply is parsed where the driver lends it, by a bit pattern, with no copy, and errors pass on by `val*`. Its project file is the one line `libraries = ["registers"]`: `registers`, on which every library of a part on I2C stands, as CircuitPython's stand on `adafruit_register` [F2], has `read` and `write` of numbered bytes, the three errors, and the waits of "The driver owns every bound", written once. The numbers of the part's registers and the pause after its start are those of CircuitPython's driver [F2], not yet checked against the maker's register map or a part (plan L1.9).

**Work that goes on apart: a heart on the micro:bit's 25 LEDs beside a computing process.** The project file is whole: it is the example that ships with `grid`.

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
(* A heart on the micro:bit's LEDs, while this process counts primes and never
   waits. *)
val heart = Grid.picture ["01010",
                          "11111",
                          "11111",
                          "01110",
                          "00100"]

fun prime (n, d) = d * d > n orelse (n mod d <> 0 andalso prime (n, d + 1))

(* Counts the primes below a million, again and again. *)
fun count (n, found) =
  count (if n = 1000000 then (2, 0) else (n + 1, if prime (n, 2) then found + 1 else found))

fun main ((), _) =
  case Grid.show (Services.screen, heart) of
    Ok () => count (2, 0)
  | Err _ => ()           (* no screen: nothing to count for *)
```

The picture is computed when the program is built, and a row of another length, a sixth row or a character that is neither `0` nor `1` stops the build at the picture's line (section 4). **Time alone moves the scan**: `Grid.scan` lights a row for three thousandths of a second and then the next, whatever arrives. A picture that arrives waits for the first row of the next round, so no round shows parts of two pictures, and a stream of pictures changes no row's time by more than the taking of one message. A screen that begins again after a fault is dark until the next `Grid.show`; here its class stops, as the project file leaves it. MakeCode's program is one call that shows an icon [F6]; the eighteen lines of the project file are what the process costs here, and they buy that it, its memory and the ten pads are read where the program's own are. Beside the micro:bit's radio, `main` states its heap too, until a board shares out what a program leaves unstated (tracker `microbit_default_memory`). Whether the picture is steady beside a process that computes is what the board decides (tracker `microbit_leds`); where it flickers, the scan becomes a kind and `Grid.show` keeps its name.

**In the guide and not here**: a melody that plays while buttons are read, with the tune in a process of its own; a robot that turns at a wall, whose infrared eye is a function of the example that answers `NONE` outside the range it measures, at which the robot stops; and the lamp over Bluetooth, which is `examples/color_lamp` with `Strip.fill`, so that a color which the phone writes while the strip sends is not lost. Keeping the lamp's color without power needs the store of section 14 on a board, which 0.1 has on hosts alone.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A call of a shipped library's function takes no message of its caller and reorders none | Only an entry is handed a mailbox (section 12); a shipped function is handed devices, and the functions it is handed run under a loan, where nothing waits (section 5) | A shipped function that takes a mailbox, or a function that may wait | Review of each signature; messages sent during a reading are received after it, in order |
| An exchange that was accepted is taken | The library asks until the driver gives the outcome, with no count of its own | A wait that gives up | A reply that comes late is taken, and the next exchange is accepted |
| No refusal of a kind is dropped | Each is waited for, answered or made a fault | `ignore` of a kind's answer in a library | Review; a fake that refuses each call once, with the outcome that the rule names |
| A reading is asked only of a part that was started | Its argument has a type that `start` alone makes | A reading that takes the device | A program that hands it the device does not build |
| Every process, its memory and every pin of an app are in the program's project file | A library's project file holds `libraries` alone | A table or another key admitted there | The refusal of each |
| No text of a project file names a file outside the two places | The form of a name admits no separator and no parent | A looser form | Names that climb are refused, and a decoy beside the project is not opened |
| A library builds the same in every project | It is elaborated against the Basis and the libraries of its own line alone | One environment for all libraries of a build | A library that uses a structure which only the program names is refused, whatever stands before it |
| One library is elaborated once | The build keeps what it has elaborated, by name | One elaboration for each library that names it, which would make its datatypes twice | Two libraries that name `registers` chain their errors in one `let` of `val*` |
| No structure has two meanings among libraries, kinds and the Basis | The second declaration of a name is refused | The check removed | Two libraries of one structure are refused with both places |
| A library that is not used costs no byte | The roots of an image are its entries (section 8) | A function or a value of a library made a root | The image with unused libraries is the image without them |
| The image is the same on every host | A source is named by its library and its place, never by a path of the host | A host's path in a debug location | Builds in two directories are compared |

## Interfaces

- **The project file** gains the key `libraries`. A library's project file is that key alone. The key, the form of a name and the bounds are `spec/budget`'s.
- **`smlmc build`** reads the libraries it is led to, and gains one option, the place of the shipped libraries, for a product's build and for tests. Its listing gains each library's name and place.
- **`smlm run`** builds as before and names each library of the project that stands in for a shipped one. `smlm new` is unchanged: a blink names no library.
- **A library's author** has the vocabulary above and the shape of a directory. The guide `docs/language/libraries.md` states both, in the order of a beginner's path, and then for whoever writes a library: regions and replies that a driver lends come last.
- **The Basis** keeps `Color.rgb` and `Color.rgbw`, loses `Color.dim` and `Color.wheel` to `strip` (owner's question), and gains nothing.
- **Each board's checkpoint** runs the libraries' sweep, a program in the language that asks the board's PWM outputs and I2C devices for the ends of every shipped library's range. The libraries' own sources are the one place of those figures.

## Failure handling

- **A part that is unplugged, or answers wrongly**, is an `Err` of `Registers.error` from the call that met it. The program's match says what follows, and the process lives. A part that answers again is started again.
- **A bus that does not end an exchange** ends it by the driver's bound, and the library answers `Err Bus` once it has taken that outcome. The next call waits until the bus has let go.
- **A strip that is busy** is waited for: nothing is answered and nothing is lost.
- **A refusal that no shipped board gives, and a picture that is none**, are the fault `Unreachable` of the process that called, reported with the library's file and line (section 17). Its devices go to their ends, and section 12's policy for the process applies. For a value at the top of a program the same fault stops the build.
- **A fault in a process whose entry a library supplies** ends that process, and what follows is what the program's project file says for its class. A message sent to it between its end and its restart answers `Closed` (section 12), which the library's function passes on.
- **Refusals at the build**, each one line with the file, the line and what to write: a name that is no name; a library that neither place has, with the two places; a directory of the project with the name and no readable source; a library that names itself through others, with the chain; a top-level declaration of a library that gives a name which is neither structure nor signature; a structure or signature declared twice among libraries, kinds, `Services` and the Basis, with both places; a structure that a library uses without naming its library; a key or table that a library's project file may not hold; more names, libraries or bytes than the bounds.

## Security

**What the name promises, and what it does not.** A project file may be somebody else's. Its `libraries` line is held to the form of a name and to the bounds before any file is opened, and the build composes each path from a place and a name, so no text of a project file names a file outside the two places. The build promises nothing more of the file system. It opens a library's two files as the operating system resolves them, links included, exactly as it opens the program's own source: whoever can write into the project's directory or into the shipped place decides what the build reads, and is trusted as the author of the program is, as with the sources of every compiler. A person who takes a directory from somebody takes its links with it.

**What a build does with what it reads.** It reads regular files of bounded size through the compiler's one reader, writes nothing into either place and starts no program but the compiler's own verifier. Top-level values of a library are evaluated by the language's own evaluator within the build's bound of steps (section 8), which reaches no file, no clock and no device. The names of one file, the libraries of one build and the bytes of all sources are bounded, each library is read once however many name it, and a chain that returns to its start is refused when it is found.

**What a library can do in a program.** It is code that the person chose to build, as their program is: it is elaborated as a program is and not as the Basis is, so it names no primitive; the image passes the same verifier; its code runs in the processes that the program declared, with their isolation and quotas. It has what the program hands it and nothing else: each device that it is handed, which it may use as the program could, and the fuel and the heap of the process that calls it. It asks for no device, no process and no restart: the image's requests are those of the program's project file, which the firmware's policy judges (section 13). So a library that came from elsewhere is read for what it does with the devices it is handed, and the project file for which those are.

**What a part or a person can send.** A reading that a part cannot have given, a picture that is none and a reply of another length have defined outcomes: an `Err` or a fault, never a number that passes for a reading. A library's text, name and place reach a diagnostic through the tool's escaping funnel, as a program's do. The lamp's characteristic is written by any phone nearby (section 31), and the guide says so with the example. With no download there is no source of code that the person did not put on their disk.

## Verification

Each passing case stands beside the seeded fault that shows the code under test ran.

- **The programs** of the guide build through their `libraries` lines and run against the kinds' fakes, in the evaluator and compiled, and each on the board it names at that board's checkpoint. The servo's pulse follows the analog fake's value, the robot's four outputs the eye's level and the strip's colors a scripted exchange of the MPU6050; the rows and columns show the heart's bits in turn while the other process computes; the tune's pitches come in order while a pressed button switches the light. Seeds, each failing its program's test and no other: the servo's width made a constant; the eye's level turned; a byte order of the reading swapped; a row's index held at zero; the tune played in the process that reads the buttons.
- **A part that fails and comes back.** The I2C fake refuses its address: the reading is `Err NoAnswer` and the strip turns red; it answers again: the sensor is started again and the colors follow. A part of another identity is `Err Unexpected` from `start`. Seed: the check of the identity removed; the strip shows colors of the wrong part.
- **An accepted exchange is taken.** A reply that the fake gives late, within the bus's bound, is the reading's value. An exchange that the bus gives up is `Err Bus`; the next reading waits while the bus is not yet quiet and then succeeds. Seed: a count on the wait; the late reply is left, and the next reading never starts.
- **A color is not lost.** The phone's fake writes a color while the strip's fake holds a frame on the wire, and nothing after: the strip shows that color. Seed: a `fill` that passes over a refused pixel; the color before stays.
- **Time alone moves the scan.** Under pictures sent as fast as the ring takes them, each row is lit for its time within the taking of one message, and each round shows one picture. Seed: the row advanced at each message; the rows' times shrink.
- **A press is one press.** The pure step, run by the evaluator over a recorded bounce, tells one press, and a button held down tells one. Seed: the step made an edge of the level; the bounce tells three.
- **A refusal that ends the process.** A PWM fake that refuses a wave ends the calling process with `Unreachable` at the library's line, and its outputs go to their ends. Seed: the answer ignored; the process runs on.
- **Unused code.** A program with the lines of libraries it does not use builds the image of the program without them. Seed: a library's function made a root; the images differ.
- **The two places.** A project's directory stands in for a shipped library, the listing names it, and `smlm run` says so, also for a library that only a library names. A directory of the project without its source is refused, and a source of the project is never joined with the shipped project file of its name. Seeds: the order of the places turned; the refusal made a fall to the shipped place.
- **Names.** A name with a separator, a parent, an upper-case letter, no characters or too many is refused, and a decoy beside the project is not opened. Seed: the form's check removed; the decoy is read. A link in the project's directory is followed, which a test states as the behavior.
- **Each library alone, and once.** A library that uses a structure of a library it does not name is refused, whether or not the program names that library first. Two libraries that name a third share its datatype, and a chain that returns to its start is refused. Seeds: one environment for all, so that the build passes in one order and fails in the other; a library elaborated for each that names it, so that the `val*` over both is a type error.
- **The top level, clashes and a library's project file.** A library with a top-level `fun` or `open` is refused; two libraries with one structure, and a library with a structure of a kind's name, are refused with both places; a `[devices]` table, a `[[process]]` table and another key in a library's project file are each refused with what to write in the program's. Seeds: each check removed; the program sees the loose name, the second structure answers for the first, or the image gains a request.
- **Diagnostics and the same bytes.** A wrong argument to a library's function is reported at the program's line with the library's file for the declaration, and a mistake inside a library under the library's name and place. The image built in two directories is the same. Seeds: every source read under one name; a host's path in a debug location.
- **Waiting.** Messages sent to a process during `Registers.read` are received after it in the order sent; a ring that fills meanwhile answers `Full` to the sender and loses nothing that it accepted; two signals of one watch arrive as one. Seed: the wait written with `receiveBy` on the mailbox; the first message is gone.
- **Pure functions with no device.** The tune's steps, the servo's width, the motion sensor's scaling at both signs and at a half, the button's step and the picture's bits are checked on stated examples by the evaluator. A person's own library does the same with no C: a program of top-level values that compare its pure functions with examples, where a wrong one stops the build at its line (section 4). Seed: one constant of each changed.
- **Costs**: the counting tests below.

## Costs

Figures of images are the sizes of the files that `smlmc build` writes on a host for the programs, each with its libraries before it in one file, by a compiler of commit `fad3f21d1`; none was run (record: tracker `library_survey_record_unfiled`). Figures of a listing are read from that build's listing and are no count of a run. Figures of memory are section 16's. What is neither is a target, which its counting test holds.

| What | Cost | Least it could be |
|---|---|---|
| A library that is named and not used | No byte of the image, nothing at run time. Built: the servo's program with five libraries more is the same 364 bytes | The same |
| A call of a library on a kind of calls (a servo, a motor) | The kind's calls and the arithmetic between them; no allocation, no message, no process (target) | The same |
| A reading over I2C | One exchange; the reply parsed in the memory that the driver lends, with no copy; by the listing, a closure of 8 or 12 bytes in a region of 32 for the bytes to send, and where it succeeds two heap objects of 20 bytes, the kind's answer and the library's; a sleep of a thousandth of a second for each look that finds no outcome yet, whose count on a board is unmeasured | One heap object; the watch's message in the place of the sleeps, which needs the caller's mailbox |
| `Strip.fill` | A call for each pixel and one for the frame; no allocation (target); a sleep of a thousandth for each look that finds the strip busy | The same |
| A command to a process | One message: encoded, copied into the ring and decoded once (section 12) | The same, for a process |
| The screen's process | 3,644 bytes of sizes: 60 of derived stack, 2,048 of stated heap, and by default 1,024 of scratch and a ring of 512; with them the process's own records and the collector's maps for that heap (section 16). The whole reservation is measured on the micro:bit with the library | A class at the least heap takes 16,072 bytes, those records included (section 16) |
| The images | 364 bytes for the servo, 680 for the robot, 2,872 for the tilt sensor with three libraries, 1,052 for the heart; in the guide, 776 for the lamp, 1,052 for the melody, 780 for the robot at a wall | |
| The build | Each named library is read and typed once in each build; nothing is kept between builds | A cache, where a build is reported slow |

**What a process's memory rules out.** A class at the least heap takes 16,072 bytes, the micro:bit's firmware with Bluetooth has an arena of 80 KiB in all, and from seven processes that state nothing on, each has the least heap (section 16). So a process for every part, as a server around every device or a thread behind every joined pair, is not a design that these boards hold, and neither is a process for each of eight buttons. Hence the rules above: functions first; a process only for what must go on apart; and its memory stated in the project file, which brings a screen to under 4 KB of sizes. What has many small paces, buttons or lights that blink, is asked in turn by one loop.

Counting tests: the image of the unused libraries; no allocation and no message in a call of `Servo.set`, of `Motor.set` and of `Strip.fill` on a strip that is free; the heap objects of one `Mpu6050.acceleration` against the fake, where it succeeds, where it fails and where its reply comes late; one message for one `Grid.show`; the sizes of the screen's class.

## Alternatives considered

- *A library's project file that brings processes and pins*, so that the heart's project file is the one line `libraries = ["grid"]` and the program's own lines take the place of the library's. It would add seventeen lines saved in each project of the 25 LEDs, and with them: a class whose restart policy, slots and memory a file other than the program's chooses, up to a restart of the whole app; processes and pins that arrive because a library names a library; a rule that a library's entry is that library's function and not a later structure of the same name, kept from the name to the emitted class; the place of a library's classes among the program's, by whose numbers policy knows a device's owner (section 13); the origin of each class and line in the listing, in `smlm run` and in the diagnostics that name a project file's line; and most of one plan row. Not taken for 0.1: an example that is copied gives the beginner the same first minute, and the reader of a project file sees all of it. The owner is asked (question 4).
- *A process for every part*, a server that owns the device and answers requests. Rejected: 4 to 16 KB each; a mailbox has one type, so its answers would need the caller's type; and a device has one holder already.
- *Values that follow each other by themselves*, gpiozero's `source` [F4]. Rejected: a thread, here a process, for each pair.
- *Callbacks that a library keeps*, `when_pressed`. Rejected: a closure crosses no process, and inside one process something would have to own the mailbox and call them, which is a framework that every program would then run under.
- *A library's function that waits on its caller's mailbox for the device's message.* Rejected: it takes the caller's other messages, so every caller would hand it a function for them.
- *A wait that only a device's signal or the clock ends and that looks at no mailbox*, beside `sleep`. Left out: a new step of the engine for what no program above is bad without. A measurement on a board decides it (tracker `device_wait_without_mailbox`).
- *A count of sleeps after which a library gives an exchange up.* Rejected: the outcome stays with the driver and the device is busy for every call after it, and a second bound beside the driver's is a second figure to get wrong.
- *Every refusal of a kind answered as a result*, a PWM output's too. Rejected: the first program would match, at every call, an error that no shipped board gives. *Dropped.* Rejected: a motor that was told to stop and did not. *`Strip.fill` that answers `Busy`.* Rejected: every program would write the same wait, or lose a color.
- *Readings as `real` in SI units*, as CircuitPython has them [F2]. Rejected: a Cortex-M0+ computes them in software, and the kinds answer integers already.
- *One error type for every part on every wire.* Rejected: what a program may do after a failure differs between a sensor that is read and a part that must not be told twice. *One for each library*, as Rust's driver crates have. Rejected for the parts read through registers: two readings would not pass their errors on in one `let`.
- *One environment for all libraries of a build, in the order written.* Rejected: a library would build or not by what stands before it, and a copy of it would be found incomplete in another project.
- *No line: the build finds a library by the structure that the program names.* Rejected: finding by a name in the source is Arduino's search with its two candidates [F1].
- *A path, an address or a version in the line; a registry.* Rejected for 0.1: no case above needs one, and each system that has them records a failure for them [F1] [F2] [F3].
- *The file system held to the two places*, with no link followed, as section 21 holds a program's files. Rejected: it would guard the person's files against the person's own directory, which no compiler does for its sources, by opens that the compiler's language does not offer.
- *The shipped libraries inside the compiler*, as the Basis is. Rejected: a person could not open one, nor copy one to change it. *A bare file beside the program as a second shape of a library.* Rejected: two shapes and two rules of search, to save one directory.
- *A framework as a fourth layer*, and *a library's process typed by the program's messages through a functor.* Neither is needed: a framework is a library that is handed functions, and the entry of one line that the program writes does today what a functor would (section 2).

## Risks and open questions

For the owner, each answerable alone (tracker `asks`):

1. **The line of the project file.** `libraries = ["servo", "grid"]`, one key before the tables, recommended: it is the least to write and to read. The alternative is a table for each library, `[library.servo]`, which has room for keys of a library later and costs two lines and a concept now (tracker `library_project_line`).
2. **The words of the vocabulary**: `start`, the quantities' names and `read`, `set`; `Registers.error` with `NoAnswer`, `Bus` and `Unexpected`; readings as whole numbers in the stated units. Recommended as written (tracker `library_vocabulary_names`).
3. **`Color.dim` and `Color.wheel` leave the Basis** for the library `strip`, and `Color.rgb` and `Color.rgbw` stay. Recommended: a program of plain colors names no library, and the Basis knows no effect. The alternative moves all four, at the price of a line in each program of colors (tracker `color_moves_to_a_library`).
4. **Every process and pin stands in the program's own project file**, and a library that needs a process supplies its entry and an example to copy. Recommended. The alternative lets a library's project file bring them, which makes the heart's project one line and costs what "Alternatives considered" lists (tracker `library_process_seen`).
5. **What 0.1 holds.** Recommended: the mechanism; the move of `dim` and `wheel`; `servo`, `motor`, `robot`, `tone`, `button` and `strip`, which need nothing new; `registers` and `mpu6050` with the first I2C controller and a part that was checked; `grid` with the micro:bit, once its scan has been measured. After 0.1: the rest of the catalog's 25, a `settings` library with a store on flash, frameworks, and whatever fetches a library (tracker `library_scope_of_first_release`).

Open, and not the owner's:

- Whether a process scans 25 LEDs without flicker, beside one that computes and under a stream of pictures, is unmeasured (tracker `microbit_leds`).
- The delay and the fuel of a reading that sleeps for its answer are unmeasured on a board (tracker `device_wait_without_mailbox`).
- A wait behind a bus that never lets go has no end until a driver bounds it (tracker `bus_that_never_reports`).
- The MPU6050's registers and its start are unchecked against the maker's register map, and a motor bridge's behavior in a change of direction against its data sheet (plan L1.9 and L1.5).
- A person's own library is tested on its part, by pure examples at the build, or against a kind's fake that a C test plays. A script of expected exchanges with their replies and failures, which `smlm` plays on a desk, is not designed (tracker `library_fake_scripts_for_users`).
- A second process of a library needs an entry and its own device lines in the program's file. Lines of devices beneath a `[[process]]` table would spare the entry (tracker `library_two_instances_with_devices`).
- The lamp keeps its color without power only with a store on a board (tracker `settings_library_needs_flash_store`).
