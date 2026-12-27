# 37 Libraries and frameworks: the layers above the base

## Decisions every reader needs

- **Four layers, and each names only those below it.** A *kind* of device with its driver gives raw access to hardware: operations that return at once (section 13). The *Basis* is the language's own structures. A *library* knows a part or a behavior and is written in the language. A *framework* calls the program. A new thing finds its layer by what it must know ("The layers").
- **A library is functions over what its caller hands it.** It is handed devices and names no pin; it holds no mailbox; and it waits in one way, by sleeping. So a call of a library takes none of its caller's messages and reorders none, and two libraries are combined by calling one and then the other.
- **A process is for a pace of its own, and for nothing else.** What must go on while the program does something else, the scan of a matrix or a tune, runs in a process. The library provides the function that the process runs, and a project file declares the process: the library's own, or the program's. Nothing else makes a library a process, since each one takes memory of its own.
- **A program tells a process, reads a part, and is told by a message it chose.** Commands go down as messages of the library's type. Readings come up as the values of calls. A device that has something to say sends the message that the program gave `Process.watch`, as section 13 has it, and the program then reads. No library registers a callback.
- **One vocabulary over every library.** The first argument is what the call acts on. `start` wakes a part that needs it, a quantity's name reads it, `set` states an output. A reading is an `int` in thousandths of the unit that people say. A part on a wire fails with one of three values of one datatype that every library shares. No library has a `stop`: the end of a holder is the base's (section 13, "Ends").
- **What changes over time is a pure function, beside one function that applies it and sleeps.** A test runs the first with no device at all.
- **A library is a directory, named in one line of the project file.** The build looks in the project's own directory and then among the libraries that ship with the compiler, and nowhere else. It elaborates the library's source before the program's, and takes the library's project file as defaults under the program's. There is no registry, no download and no version.
- **A library costs what the program uses of it.** Code that no entry reaches adds no byte to the image, a library of functions reserves no memory, and a library's process states its heap.

## Context and requirements

The owner's direction of 26 December 2026 is that the base gives raw access to hardware and that what makes a screen of ten pads, a servo of a PWM output or a tune of a pitch is a library in the language (tracker `microbit_leds`). The base is the other sections': kinds for pins, PWM, analog inputs, color strips, the chip's temperature, I2C, byte streams and Bluetooth (sections 13, 29 and 31), devices handed to a process in the record of its entry, processes with typed mailboxes, timers and declared slots (section 12), and the ready-made firmware with `smlm new` and `smlm run` (section 28). Without this section a program is one source file and one project file, and two programs share nothing but the Basis.

The readers this section is judged by are three. A person who has never seen Standard ML wants a servo, a motion sensor, a lamp on Bluetooth or a small robot to work in the first hour and never writes C. The same person a month later opens a library to see how it works, and writes one. A product's engineer wants to see every cost. The catalog of what people build (records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a) names the first 25 libraries, each of them a part or a behavior.

What the section must give:

1. A program for each of the six cases of "The programs" that reads no worse than the best rival's.
2. A library that a person can open, copy and change, in the language alone.
3. Every cost of a library visible before the program runs: its bytes, its processes and their memory, its pins.
4. Nothing new in the language, and nothing weaker in section 12's isolation or section 13's rule that policy has the last word on a device.
5. Builds that need no network and give the same image twice.

The survey behind it read Arduino, CircuitPython, MicroPython, gpiozero, Johnny-Five, MakeCode, Espruino, TinyGo, embedded-hal and Embassy, Zephyr, ESPHome, Elixir Circuits with OTP, Toit, the Ada Drivers Library and Juniper (appendix C, [F1] to [F17]); appendix B says what is taken from each. Two findings carry the design. Every one of them reads a part by a call that may block, and people find that obvious. And each breaks at the same place, two things that each have a pace: where a program is one loop, the person rewrites both as steps that the loop keeps calling, as CircuitPython's animations and its debouncer are written [F2]; gpiozero puts a thread behind a line and MakeCode repeats each `forever` in the background [F4] [F6]; and Erlang gives each a process [F12]. Processes are what this runtime has, and they are not free: a class that states nothing takes 16,072 bytes at the least heap (section 16), on boards whose arenas hold 80 to 264 KB.

## Overview

### The layers

| Layer | What it is | What it may know | What it offers | Written in |
|---|---|---|---|---|
| Kind | One kind of device and its driver (section 13) | One unit of a chip, and nothing of what is wired to it | Operations that return at once, a watch, an end | C in a port, and a declaration |
| Basis | The language's own structures (section 4) | Numbers, text, data, processes and time; of devices, each kind's structure and the values it takes | What every program needs | The language, inside the compiler |
| Library | A part, or a behavior | A part's data sheet and the kinds it is wired to; or time and values alone | Functions over what the caller hands it; where it has a pace of its own, the function that a process runs | The language |
| Framework | The shape of a whole program | The libraries, and the program's functions that it is handed | A function that calls the program's | The language |

A layer names only layers below it, and libraries may name each other. Nothing names a framework but a program.

**Where a new thing goes** is decided by what it must know, in this order:

1. It needs an interrupt, a deadline shorter than a process's turn, a register of the chip or a stack beside the engine: a **kind**, in C, with a declaration. The waveform of a color strip, an echo timed in microseconds and a radio are kinds. Section 13 says what a kind is; this section adds none.
2. It knows the data sheet of a part that is wired to kinds: a **library of a part**. A servo, a motor bridge, an MPU6050, a button.
3. It knows time and values and no part: a **library of a behavior**. A blink, a fade, a tune, the debouncing of a contact, an effect on a strip.
4. It decides when the program's own functions run: a **framework**.
5. Otherwise, where every program needs it and it knows neither a part nor a pace: the **Basis**.

Whatever can be written in the language over the kinds is not a kind, and whatever knows a part, a pace or what a color looks like to a person is not the Basis.

**What the rule moves, and what it leaves.** `Color` is arithmetic that a person could write over the `u32` that `ColorLed.set` takes, and `Color.wheel` is an effect: the structure belongs to a library, `color`, and leaves the Basis (owner's question, below). `ColorLed` is a kind, since no process can make a strip's waveform, and stays. `Bluetooth.read`, `write` and `advertise` are the surface of their kind, bytes out and bytes in, written in the Basis because the forms below them lend memory (section 13, "A library over a kind"); they know no part and no pace, and stay. The candle is an example and stays one; its flicker is an effect for the library of strips.

**Displays.** A panel and its bus are kinds, drawing is a library, and a user interface on a small screen is a framework. Nothing of the three is designed here.

### A library is functions

A library's functions take the device, or the devices, that the caller holds: `Servo.set (servo, 90)` on a `Pwm.output`, `Mpu6050.acceleration imu` on an `I2c.device`. The device came to the caller in its entry's record, from a line of the project file (section 13), so the library opens nothing and names no pin, as a module of Espruino is handed its bus and a driver of TinyGo its bus value [F7] [F8]. Two parts of one sort are two devices and two calls: a function library has no instance to declare.

**It waits by sleeping, and holds no mailbox.** A mailbox reaches code only from the entry that was handed it (section 12), and no function of a library that ships takes one as an argument; one that did would show it at each of its calls. Where a part needs time, a conversion, a delay that its data sheet asks for, an exchange on I2C whose outcome comes later, the function starts the operation, sleeps a thousandth of a second and asks for the outcome, a bounded number of times. `Process.sleep` looks at no mailbox and loses no message (section 12), so whatever was sent to the caller meanwhile waits in its ring, in its order, and the caller meets it at its own next `receive`. The watch of the device is not used by the library: it is the program's, for a message of the program's choosing.

This is what makes a call of a library safe to write anywhere. A function that waited on the caller's mailbox for the device's message would take every other message in its turn, and each caller would have to hand it a function for those (the sequence of the [note on waiting](../language/waiting.md)). That pattern stays for a program's own sequences; no library asks it of its caller.

### When a library has a process

**A library has a process where something must go on while the program does something else, and only there.** The scan of the micro:bit's 25 LEDs must light a row every three thousandths of a second while the program computes. A tune must go on while buttons are read. Each is a process: it has its own memory, its own turn, and it faults and restarts alone (section 12).

A function that only serializes calls to a part is no reason for a process: a device has one holder already (section 13), and a process around it adds a mailbox, a copy of each request and a failure of its own for nothing. Nor is a part that is slow: its function sleeps.

The process is an ordinary one of section 12. The library provides the function that it runs, and that function's type is an entry's: a record of devices or `unit`, and a mailbox.

- **A process that is only told** needs nothing of the program's types. The library's own project file declares its class, with its entry, its name and its heap, and the lines of its devices ("How a library enters a program"). The program reaches it by the service that the class's name gives, `Services.screen`, and the library wraps the send: `Grid.show (Services.screen, heart)`.
- **A process that tells** sends a message of the program's own type, which a library cannot know. The program writes the entry, one line that hands the library's function a constructor of its message type and the service to send to, and declares the class in its own project file. `fun presses (devices, inbox) = Presses.serve (Button, Services.main) (devices, inbox)` is such a line, and the message that arrives is `Button Presses.Pressed`. It is the watch's rule again: the program chose the message.
- **A second process of one library** is declared by the program, with an entry of its own of one line whose record names its own fields, since two classes of one entry cannot each have a line for one field (section 13, "Choosing a device").

A function that tells a library's process takes the process's service as its first argument, as a function of a part takes the device, so a call reads the same whichever the library is.

### Combining two devices

There are three ways, and a program's shape says which.

1. **In turn, in one process.** Read one, set the other, sleep, again. A servo that follows a knob, a strip that follows a motion sensor and a robot that turns at a wall are this.
2. **By a message for each device that speaks.** The program sets the watch of each with a message of its own type and receives; on each message it calls that device's library. A lamp whose color a phone sets, with a button beside it, is this.
3. **A process for each pace.** Two entries in the project file; one tells the other by a message. A tune while buttons are read is this.

The first needs nothing but calls. The second is section 13's watch. The third is section 12's processes. No fourth mechanism joins devices: no value that follows another by itself, as gpiozero's `source` does with a thread for each pair [F4], and no callback that a library keeps.

### Behaviors

A behavior is what changes over time and knows no part. Its truth is a pure function: from a state, and where it needs it the time that has passed, to the next output and the next state. Beside it stands one function that applies it to a device and sleeps until the next step, and returns when the behavior has ended: `Tone.melody (speaker, tune)`. A program that wants the behavior beside other work in one process calls the pure function from its own loop; a program that wants it beside a second pace gives it a process. The pure function is what tests run, with no device and no fake, on the examples of a data sheet or of arithmetic ("Verification"). This is the project's rule that decisions are pure and effects stand at the edge, and what functional reactive languages for small boards do with signals [F15]; CircuitPython's animations and debouncer are the same step, driven by the program's loop [F2].

A contact that bounces needs no timer of its own in a loop that asks every hundredth of a second: `Button.pressed` compares the pin with what it was at the last call.

### Frameworks

A framework is a function that is handed the program's functions and decides when they run: the loop of a state machine, a menu, a robot's drive. It runs in a process whose entry the program writes. The language has no functors, so a framework takes its parts as arguments of a function and not of a structure. None ships in 0.1 and none is designed here; the six programs below need none. The modes of the [note on waiting](../language/waiting.md) are a state machine with no framework.

### The vocabulary

Every library that ships follows it, and the guide for a library's author states it with examples. Its words are the owner's to approve ("Risks and open questions").

| What | Form | Rule |
|---|---|---|
| What a call acts on | The first argument | A device, the value that `start` gave, or a process's service |
| Waking a part | `start part` | Only where the part must be asked or told something first. It answers a result, whose `Ok` holds what the other functions take where the part keeps something, such as a calibration. A process that is started again calls it again |
| A reading | The quantity's name: `acceleration`, `temperature`, `humidity`, `pressure`, `distance`, `light`; `read` where a part has one | Measures once, now, and may sleep. One name for one quantity in every library that has it, as Zephyr's channels and CircuitPython's drivers have [F10] [F2] |
| An output | `set (thing, value)` | States what the output is to be, as `Pin.set` and `Pwm.set` do |
| Being told | `Process.watch (device, inbox, message)` and then the reading | The base's one function. A part's interrupt line is a pin of the entry's record |
| A behavior | A name for what it does, `melody`, `sweep` | Returns when the behavior has ended |
| A number with a unit | `int`, in thousandths of the unit that people say | Thousandths of a degree Celsius, of g, of a meter, of a percent of humidity; degrees for an angle; a percent, signed where a direction matters, for a share; 0 to 255 for a part of a color. `Temperature.read` answers thousandths of a degree already, and a Cortex-M0+ has no FPU. TinyGo and Zephyr use integers in millionths [F8] [F10] |
| An argument out of range | Held to the range | As `Color.rgb` holds its parts: a servo told 200 degrees goes to 180. Never a fault |
| A failure of a part on a wire | `Part.error`: `NoAnswer`, `Bus`, `Unexpected` | One datatype, declared once and given a further name in each library by datatype replication (section 4), so two libraries' readings pass their errors on in one `let` of `val*`. embedded-hal has one `ErrorKind` for every I2C controller [F9] |
| The end | Nothing | The end policy of the device's line (section 13). No library has `stop`, `close` or `deinit` |

`NoAnswer` says that nothing answers at the address: the wiring, or the address. `Bus` says that the bus failed or stayed busy past the library's bound. `Unexpected` says that something answers, and not as this part does. A reading stands inside a result, and the match that takes it out names the failure too, since a match that leaves a case out does not build (section 4): the line that says what the program does with a part that is unplugged is in the program, where TinyGo's reading of an acceleration returns no error and CircuitPython's raises [F8] [F2].

### How a library enters a program

**A library is a directory** that holds a source file of its name and, where it brings devices or a process, a project file of its name: `servo/servo.sml`, `grid/grid.sml` and `grid/grid.toml`. It is the shape of a program's project, so whoever has written a program knows it.

**The project file names it**, in one line before its tables:

```toml
libraries = ["servo"]
```

**A name is no path.** It is lower-case letters, digits and `_`, begins with a letter and has a bounded length; `spec/budget`, which has the project file's keys, states the form, the most names of one file and the most libraries of one build. No name can spell a separator or a parent, so the line of a project file that somebody else wrote reaches no file outside the two places below.

**Two places, in one order.** The build looks for `NAME/NAME.sml` in the project's own directory and then among the libraries that ship with the compiler, which it finds from its own place as it finds the verifier; a product's build may state that second place on the command line. There is no other place, no variable of the environment and no network. A directory of the project therefore stands in for a shipped library of its name: that is how a person changes one, by copying it into the project, and how a friend's library is used, by copying its directory. The build says so wherever it shows figures: the listing gives each library's directory, and `smlm run` says in one line that a library of the project is used in the place of a shipped one. Arduino finds a library by the header it satisfies over several folders and settles two candidates by a priority and a warning [F1]; two places and a stated choice are what is left when that failure is taken out.

**The order is the meaning**, as in a basis file of MLton [F17]. A library's project file may name libraries of its own. The build elaborates each library once, those that a library names before it, in the order written, and the program last, each file under its own path, in one environment that the Basis opens. A library that names itself through others is refused with the chain.

**A library's top level is structures and signatures**, and a `local` around them, as `basis/color.sml` is written. A `val`, `fun`, `datatype` or `type` at its top level is refused with its place: it would put a name into every program that names the library. A structure or signature whose name the Basis or an earlier library has is refused with both places, since in the language the second would shadow the first without a word, for every library after it and for the program. A program may still declare a structure of a library's name, as it may one of the Basis's (section 4).

**A library's project file is defaults under the program's.** It may hold `libraries`, a `[devices]` table and `[[process]]` tables, and nothing else; another table or key is refused with its place.

- A line of its `[devices]` binds a field of the entry of one of its own classes, and one that binds no such field is refused: a library chooses no pin for the program's own entries. The program's line for the same key takes its place whole, as policy's binding takes the place of a request (section 13): a matrix on other pads, or on another board, is ten lines of the program's file. A key that two libraries state is refused with both places.
- Its `[[process]]` tables are added to the program's. Each states its `heap_space_bytes`: a class that left its heap out would take a share of the program's memory, 8 KB at the least, behind one word of a list. A name that the program or another library has is refused with both places. The rule that a file with no table has one empty table (section 12) is the program's file's alone.
- Everything after that is the rule of sections 12 and 13 over the tables so joined, and the image holds no trace of where a line came from.

**What a library brings is said.** The listing gives each class and each device line with the library it came from, and `smlm run` says in one line for each library that brings a process or a device: the process, its memory, and the names of the board that it asks for.

**What a library cannot do.** It is elaborated as a program is, so it names no primitive and has no form that a program lacks. A device reaches its code only as an argument or through a class of the joined project file, which the firmware's policy judges as any (section 13). It holds no mailbox but its own process's. It brings no kind of device and no table of Bluetooth in 0.1.

**Unused code is never emitted.** The roots of an image are its entries (section 8), so a function, a value or a datatype of a library that no entry reaches has no instance. A program that names a library of functions and uses nothing of it builds the image that it builds without the line, byte for byte. A library that brings a class brings that class's entry, which is a root, and what the entry reaches.

**Diagnostics.** Each source is read under its own path, so an error in the program names the program's line, and where it shows a declaration of a library, that file and line. An error inside a library names the library's file.

**The evaluator** is given the same sources in the same order, so every differential test covers a library's code as it covers the Basis's.

**What ships.** The repository's `libraries/` directory, each library with its tests, is part of the release's archive beside the compiler. A compiler that is told no other place uses the libraries of its own archive, so the two are of one release.

### The programs

Each program below is written in the language of section 4 with nothing added to it: with its libraries written out before it in one file, it is typed, compiled and passed by the verifier. What a program needs of another section is said with it.

**A servo that follows a knob.**

```toml
libraries = ["servo"]

[devices]
knob = "A0"
servo = { at = "D9", end = "low" }
```

```sml
(* A servo that turns as far as the knob is turned. *)
fun follow (knob, servo) =
  (Servo.set (servo, Analog.read knob * 180 div 65535);
   Process.sleep (Time.fromMilliseconds 20);
   follow (knob, servo))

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

The two are of one length. Here the pins stand in the project file and are refused at load when another app has them, the servo goes slack when the program ends, and the same image runs on a board that prints the same names. CircuitPython's program makes a `PWMOut` at 50 Hz and hands it to `servo.Servo` before its loop [F2].

**A robot that turns at a wall.**

```toml
libraries = ["motor", "sharp"]

[devices]
eye = "A0"
left_forward = "D2"
left_back = "D3"
right_forward = "D4"
right_back = "D5"
```

```sml
(* A robot on two wheels that drives ahead, and turns where it sees a wall. *)
fun go (left, right, a, b) = (Motor.set (left, a); Motor.set (right, b))

fun drive (eye, left, right) =
  ( if Sharp.read eye < 250
    then (go (left, right, ~60, 60); Process.sleep (Time.fromMilliseconds 400))
    else go (left, right, 60, 60)
  ; Process.sleep (Time.fromMilliseconds 50)
  ; drive (eye, left, right) )

fun main ({eye : Analog.input, left_forward : Pwm.output, left_back : Pwm.output,
           right_forward : Pwm.output, right_back : Pwm.output}, _) =
  drive (eye, {forward = left_forward, back = left_back},
              {forward = right_forward, back = right_back})
```

gpiozero's robot [F4]:

```text
from gpiozero import Robot, Motor, MotionSensor
from signal import pause
robot = Robot(left=Motor(4, 14), right=Motor(17, 18))
pir = MotionSensor(5)
pir.when_motion = robot.forward
pir.when_no_motion = robot.stop
pause()
```

gpiozero's is shorter by its callbacks, each of which a thread of a computer runs. Ours is a loop that a person reads from top to bottom, and its five pins are five lines that move to another board without the program. The eye is an infrared one on an analog input; an ultrasonic one needs a kind for timed pulses, which section 13 does not have.

**A tilt sensor that colors a strip.** It needs a board whose port has an I2C controller.

```toml
libraries = ["mpu6050", "strip"]

[devices]
imu = { at = "I2C0", address = 0x68 }
strip = { at = "D5", pixels = 8 }
```

```sml
(* Tilt the sensor and the strip changes color: red to the sides, blue to the
   front and back. *)
fun shade tilt = Int.min (255, abs tilt * 255 div 1000)

fun run (imu, strip) =
  ( case Mpu6050.acceleration imu of
      Ok {x, y, z = _} => Strip.fill (strip, Color.rgb (shade x, 0, shade y))
    | Err _ => Strip.fill (strip, Color.rgb (0, 0, 0))    (* no answer: dark *)
  ; Process.sleep (Time.fromMilliseconds 20)
  ; run (imu, strip) )

fun main ({imu : I2c.device, strip : ColorLed.strip}, _) =
  ( ignore (Mpu6050.start imu)
  ; run (imu, strip) )
```

**A library's source in full**: `mpu6050`, and `registers`, on which every library of a part on I2C stands, as CircuitPython's stand on `adafruit_register` [F2]. `mpu6050/mpu6050.toml` is the one line `libraries = ["registers"]`.

```sml
(* Mpu6050: a motion sensor.  Acceleration is in thousandths of g on each of its
   three axes: a board that lies flat reads about 0, 0 and 1000. *)
structure Mpu6050 = struct
  datatype error = datatype Registers.error

  (* Asks the part who it is, and wakes it: it sleeps when power comes on. *)
  fun start part =
    let
      val* id = Registers.read (part, 0wx75, 1,
                  fn reply => case reply of <<id:u8>> => id | _ => 0w0)
      val* () = if id = 0wx68 then Ok () else Err Unexpected
    in
      Registers.write (part, 0wx6B, 0w0)
    end

  fun thousandths raw = I16.toInt raw * 1000 div 16384

  fun acceleration part =
    let
      val* reading = Registers.read (part, 0wx3B, 6,
        fn reply =>
          case reply of
            <<x:i16be, y:i16be, z:i16be>> =>
              SOME {x = thousandths x, y = thousandths y, z = thousandths z}
          | _ => NONE)
    in
      Result.fromOption Unexpected reading
    end
end
```

```sml
(* Registers: the numbered bytes of a part on an I2C bus.  Every function here
   waits for the bus by sleeping, so the messages of the process that calls stay
   in its mailbox, in their order. *)
structure Registers = struct
  datatype error = NoAnswer | Bus | Unexpected

  (* Takes what came of the exchange that was started, looking every thousandth
     of a second, `tries` times. *)
  fun outcome (part, take, tries) =
    case I2c.answer (part, take) of
      Ok value => Ok value
    | Err I2c.Answer.Empty =>
        if tries = 0 then Err Bus
        else (Process.sleep (Time.fromMilliseconds 1); outcome (part, take, tries - 1))
    | Err I2c.Answer.NoAnswer => Err NoAnswer
    | Err I2c.Answer.Timeout => Err Bus
    | Err I2c.Answer.Unavailable => Err Bus

  (* Reads `count` bytes from the register `first` on and gives them to `take`. *)
  fun read (part, first : u8, count, take) =
    region r limit 32 in
      case I2c.exchange (part, count, (fn room => Buffer.buildInto (room, <<first:u8>>)) at r) of
        Ok () => outcome (part, take, 50)
      | Err _ => Err Bus
    end

  (* Writes one byte into a register. *)
  fun write (part, register : u8, value : u8) =
    region r limit 32 in
      case I2c.exchange (part, 0, (fn room => Buffer.buildInto (room, <<register:u8, value:u8>>)) at r) of
        Ok () => outcome (part, fn _ => (), 50)
      | Err _ => Err Bus
    end
end
```

The reply is parsed where the driver lends it, by a bit pattern, and nothing of it is copied. In the libraries that ship, the three errors are `Part.error`, in a library of that datatype alone, so that a part on a serial line shares them.

**A heart on the micro:bit's 25 LEDs beside a computing process.** The project file is the one line, since `grid/grid.toml` declares the class `screen`, with its heap, and the ten pads under the names that the board's table gives its rows and columns.

```toml
libraries = ["grid"]
```

```sml
(* A heart on the LEDs, while this process counts primes and never waits. *)
val heart = Grid.picture ["01010",
                          "11111",
                          "11111",
                          "01110",
                          "00100"]

fun prime (n, d) = d * d > n orelse (n mod d <> 0 andalso prime (n, d + 1))

fun count (n, found) =
  count (if n = 1000000 then (2, 0) else (n + 1, if prime (n, 2) then found + 1 else found))

fun main ((), _) =
  ( Grid.show (Services.screen, heart)
  ; count (2, 0) )
```

The picture is computed when the program is built, and a row of another length stops the build with its line (section 4). `Grid.scan`, the entry of `screen`, lights a row, waits three thousandths of a second for a new picture with `Process.receiveBy`, and lights the next. MakeCode's program is one call that shows an icon, and each of its `forever` blocks repeats in the background [F6]. Whether a process keeps a steady picture beside one that computes is what the board decides (tracker `microbit_leds`); where it flickers, the scan becomes a kind and `Grid.show` keeps its name.

**A melody that plays while buttons are read.**

```toml
libraries = ["tone", "button"]

[devices]
a = { at = "A", pull = "up" }
b = { at = "B", pull = "up" }
led = "P1"
speaker = "P0"

[[process]]
entry = "main"

[[process]]
entry = "music"
```

```sml
(* Button A plays a tune.  Button B switches a light, also while the tune plays:
   the tune has a process of its own. *)
val tune = [(262, 200), (294, 200), (330, 200), (349, 200), (392, 400), (0, 100), (392, 400)]

datatype request = Play

fun music ({speaker : Pwm.output}, inbox) =
  case Process.receive inbox of
    Play => (Tone.melody (speaker, tune); music ({speaker = speaker}, inbox))

fun watch (a, b, led, lit) =
  let
    val lit = if Button.pressed b then not lit else lit
  in
    if Button.pressed a then ignore (Service.send (Services.music, Play)) else ();
    Pin.set (led, lit);
    Process.sleep (Time.fromMilliseconds 10);
    watch (a, b, led, lit)
  end

fun main ({a : Pin.input, b : Pin.input, led : Pin.output}, _) =
  watch (Button.start a, Button.start b, led, false)
```

In a program that is one loop, as Arduino's and CircuitPython's without `asyncio` are, the tune has to be rewritten as a step that the loop calls between two looks at the buttons, as CircuitPython's animations are [F2]. Here `Tone.melody` stays the function that sleeps between notes, and the project file shows the second process.

**A lamp over Bluetooth that keeps its color.**

```toml
libraries = ["strip"]

[devices]
strip = { at = "D5", pixels = 8 }

[bluetooth]
name = "My lamp"

[bluetooth.service.lamp]
color = { bytes = 3, phone = ["read", "write"] }
```

```sml
(* A lamp whose color a phone sets: three bytes, red, green and blue. *)
datatype message = Written

fun shine (strip, color, inbox) =
  case Process.receive inbox of
    Written =>
      ( case Bluetooth.read color of
          <<red:u8, green:u8, blue:u8>> =>
            Strip.fill (strip, Color.rgb (U8.toInt red, U8.toInt green, U8.toInt blue))
        | _ => ()                 (* not three bytes: the lamp stays as it is *)
      ; shine (strip, color, inbox) )

fun main ({strip : ColorLed.strip, color : Bluetooth.characteristic}, inbox) =
  ( Process.watch (color, inbox, Written)
  ; shine (strip, color, inbox) )
```

The lamp keeps its color while the phone is away. Keeping it without power needs the store of section 14 on a board, and 0.1 has that store on hosts alone. With it, a library `settings` of two functions, one that keeps a few bytes under a name and one that gives them back, adds two lines to `main` and one to `shine`.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A call of a library's function takes no message of its caller and reorders none | No expression makes a mailbox and only an entry is handed one (section 12); a library's function is handed devices | A library function that takes a mailbox as an argument | The libraries that ship take none, which their signatures show; a test sends messages during a reading and receives them after it, in order |
| A library gains no device that the joined project file does not show | A device is a field of an entry's record, bound by a line (section 13) | A line of a library's file that the listing leaves out | The listing and the image's requests agree, line for line, in a test |
| A name of a project file reaches no file outside the two places | The form of a name admits no separator and no parent | A looser form | Names that climb are refused; a decoy outside the project is never opened |
| One library is elaborated once | The build keeps the libraries it has elaborated by name | Elaborating one for each library that names it, which would make each of its datatypes twice | Two libraries that share `Part.error` chain in one `let` of `val*` |
| No library silently replaces a structure of another or of the Basis | The build refuses the second declaration of a top-level name among libraries | The check removed | Two libraries of one structure are refused with both places |
| A library of functions that is not used costs no byte | The roots of an image are its entries (section 8), and such a library has none | A function or a value of a library made a root | The image with an unused library is the image without it |
| A library's process takes the memory its file states | A class of a library that leaves its heap out is refused | A default for it | The refusal, and the listing of the heart's project |

## Interfaces

- **The project file** gains the key `libraries`. A library's project file is a project file held to the three things it may contain. The keys, the form of a name and the bounds are `spec/budget`'s.
- **`smlmc build`** reads the libraries it is led to, and gains one option, the place of the shipped libraries, for a product's build and for tests. Its listing gains each library's directory and the origin of each class and device line.
- **`smlm run`** builds as before and says what the libraries bring. `smlm new` is unchanged: a blink names no library.
- **A library's author** has the vocabulary above and the shape of a directory. The guide `docs/language/libraries.md` states both with a whole library and its tests.
- **The Basis** loses `Color` (owner's question) and gains nothing.

## Failure handling

- **A part that is unplugged, or answers wrongly**, is an `Err` of `Part.error` from the call that met it. The program's match says what follows, and the process lives.
- **A bus that never answers** ends the library's wait after its bound of sleeps, with `Err Bus`. No call of a library waits without a bound.
- **A fault inside a library's function** is a fault of the process that called it, reported with the library's file and line (section 17), and section 12's policy for that process applies. A fault in a library's own process ends that process alone; where its class restarts, it starts again with its devices and calls `start` again.
- **A message to a library's process that is not there**, between its end and its restart, answers `Closed` to the send (section 12). A library's sending function drops the answer where a later call repeats the state, as a picture, and returns it where the caller must know.
- **Refusals at the build**, each one line with the file, the line and what to write: a name that is no name; a library that neither place has, with the two places; a library that names itself through others, with the chain; a top-level declaration that is neither structure nor signature; a structure or signature declared twice among libraries and the Basis, with both places; a table or key that a library's project file may not hold; a device key that two libraries state; a class name that two files state; a device line of a library that no class of that library takes; a class of a library that leaves its heap out; more libraries than the bound.

## Security

A project file is untrusted input: its `libraries` line is held to the form of a name and to the bounds before any file is opened, and a path is composed by the build from a place and a name, never taken from the file. A library's source is code that the person chose to build, as their program is: it passes the same typing, its image the same verifier, and its processes have the same isolation and quotas. A library gains no authority. Its devices are requests of the image that the firmware's policy judges with the program's (section 13), and the listing shows each. It can spend what a function of the program could: the fuel and the heap of the process that calls it, within that process's sizes. Text of a library's file that a diagnostic shows passes the tool's escaping funnel as a program's does. The shipped place is read and never written. With no download there is no source of code that the person did not put on their disk.

## Verification

Each passing case stands beside the seeded fault that shows the code under test ran.

- **The six programs** build through their `libraries` lines and run on a host against the kinds' fakes, in the evaluator and compiled: the servo's pulse follows the analog fake's value; the robot's four outputs change when the eye's value crosses the threshold; the strip's colors follow a scripted exchange of the MPU6050; the rows and columns show the heart's bits in turn while the other process computes; the tune's pitches come in order while a pressed button switches the light; the lamp's strip takes the bytes that the phone's fake writes. Seeds: the servo's width made a constant; the threshold's comparison turned; a byte order of the reading swapped; a row's index held at zero; the tune played in the process that reads the buttons; the pattern's length changed. Each fails its program's test and no other.
- **Unused code.** A program with the line of a library it does not use builds the image of the program without the line. Seed: a library's function made a root; the images differ.
- **The two places.** A project's directory stands in for a shipped library, and the listing names it. Seed: the order of the places turned; the program shows the shipped library's constant.
- **Names.** A name with a separator, a parent, an upper-case letter, no characters or too many is refused, and a decoy beside the project is not opened. Seed: the form's check removed; the decoy is read.
- **The top level and clashes.** A library with a top-level `fun` is refused; two libraries with one structure are refused with both places. Seeds: each check removed; the program sees the loose name, or the second structure answers for the first.
- **Joined project files.** The program's device line replaces the library's in the image's request; a class of a library without a heap, a device line of a library for a field of the program's entry, a class name in two files, a key in two libraries and a table that a library may not hold are each refused. Seed: the precedence turned; the request names the library's pad.
- **Once.** Two libraries that name a third share its datatype. Seed: a library elaborated for each that names it; the `val*` over both is a type error. A chain that returns to its start is refused.
- **Diagnostics.** A wrong argument to a library's function is reported at the program's line with the library's file for the declaration; a mistake inside a library at the library's line. Seed: every source read under one name.
- **Waiting.** Messages sent to a process during `Registers.read` are received after it in the order sent. Seed: the wait written with `receiveBy` on the mailbox; the first message is gone.
- **A part that fails.** The I2C fake refuses its address, and the reading is `Err NoAnswer`; it never completes, and the reading is `Err Bus` after the bound. Seed: the bound removed; the test's own limit of fuel ends it.
- **A library's process alone.** A command that makes `Grid.scan` fault ends and restarts the screen, and the computing process misses no step of its count. Seed: the fault placed in a function that the program's process calls; the count stops.
- **Pure behaviors.** The tune's steps, the servo's width, the motion sensor's scaling and the picture's bits are checked on stated examples by the evaluator, with no device. Seed: one constant of each changed.
- **Costs**: the counting tests below.

## Costs

Figures of images are the sizes of the files that `smlmc build` writes on a host for the six programs, each with its libraries in one file and none of them run (record: tracker `library_survey_record_unfiled`); figures of memory are section 16's.

| What | Cost | Least it could be |
|---|---|---|
| A library of functions that is named and not used | No byte of the image, nothing at run time | The same |
| A call of a function library on a kind of calls (a servo, a motor, a strip) | The kind's calls and the arithmetic between them; no allocation, no message, no process | The same |
| A reading over I2C | One exchange; the reply parsed in the memory the driver lends, with no copy; a closure of the bytes to send in a region of 32 bytes; the result's own allocation; one or two sleeps of a thousandth of a second | The watch's message in the place of the sleeps would save up to that thousandth and needs the caller's mailbox |
| A command to a library's process | One message: encoded, copied into the ring and decoded once (section 12) | The same, for a process |
| A library's process | Its class's sizes and the runtime's records. The screen: 48 bytes of derived stack, 2,048 of stated heap, 1,024 of scratch and a ring of 512, so 3,632 bytes of sizes | A class that states nothing takes 16,072 bytes at the least heap (section 16) |
| The images | 340 bytes for the servo, 684 for the robot, 728 for the lamp, 880 for the melody, 976 for the heart, 2,512 for the tilt sensor with three libraries | |
| The build | Each named library is read and typed once in each build; nothing is kept between builds | A cache, where a build is reported slow |

**What the least heap rules out.** An app that states nothing has 88 KiB (section 16). Six processes that state nothing bring each heap down to 9,384 bytes, a seventh takes the app past that memory, and the micro:bit's firmware with Bluetooth has an arena of 80 KiB in all. So a process for every part, as a server around every device or a thread behind every joined pair, is not a design that these boards hold, and neither is a process for each of eight buttons. From that follow three rules above: functions first; a process only for a pace of its own; and a library's class states its heap, which brings one to under 4 KB of sizes. What has many small paces, buttons or lights that blink, is asked in turn by one loop.

Counting tests: the image of the unused library; no allocation and no message in a call of `Servo.set` and of `Motor.set`; the allocations of one `Mpu6050.acceleration` against the fake, held to the result's; one message for one `Grid.show`; the sizes of the screen's class.

## Alternatives considered

- *A process for every part*, a server that owns the device and answers requests. Rejected: 4 to 16 KB each; a mailbox has one type, so its answers would need the caller's type; and a device has one holder already, so the server serializes nothing.
- *Values that follow each other by themselves*, gpiozero's `source` [F4]. Rejected: a thread, here a process, for each pair.
- *Callbacks that a library keeps*, `when_pressed`. Rejected: a closure crosses no process, and inside one process something would have to own the mailbox and call them, which is a framework that every program would then run under.
- *A library's function that waits on its caller's mailbox for the device's message.* Rejected: it takes the caller's other messages, so every caller would hand it a function for them. The sleeps cost a reading at most a thousandth of a second or two.
- *A wait that only a device's signal or the clock ends and that looks at no mailbox*, beside `sleep`. Left out: a new step of the engine for what no program above is bad without. A measurement of a reading's delay on a board decides it (tracker `device_wait_without_mailbox`).
- *A library's process typed by the program's messages through a functor.* Later, with functors (section 2). The entry of one line that the program writes does it today.
- *Readings as `real` in SI units*, as CircuitPython has them [F2]. Rejected: a Cortex-M0+ computes them in software, the kinds answer integers already, and an integer in thousandths is exact.
- *An error type for each library*, as Rust's driver crates have. Rejected: two readings would not pass their errors on in one `let`.
- *No line: the build finds a library by the structure that the program names.* Rejected: a process and pins would arrive with no word in the project, and finding by a name in the source is Arduino's search with its two candidates [F1].
- *A path, an address or a version in the line; a registry.* Rejected for 0.1: no case above needs one, and each system that has them records a failure for them [F1] [F2] [F3].
- *The shipped libraries inside the compiler*, as the Basis is. Rejected: a person could not open one, nor copy one to change it.
- *A bare file beside the program as a second shape of a library.* Rejected: two shapes and two rules of search, to save one directory.
- *Instances of a library declared in the project file.* Rejected: a function library has none, since its instance is its device, and a second process of a library is one entry of one line.
- *A library's device lines refused where the program has the key.* Rejected: the program's line replacing the library's is what moves a library to other pads, and it is the order that section 13 has already between a request and policy.

## Risks and open questions

For the owner, each answerable alone (tracker `asks`):

1. **The line of the project file.** `libraries = ["servo", "grid"]`, one key before the tables, recommended: it is the least to write and to read. The alternative is a table for each library, `[library.servo]`, which has room for keys of a library later and costs two lines and a concept now. With either, the project of a servo is the line and two device lines, that of the 25 LEDs is the line alone, and that of a motion sensor on I2C is the line and the part's device line (tracker `library_project_line`).
2. **The words of the vocabulary**: `start`, the quantities' names and `read`, `set`; `Part.error` with `NoAnswer`, `Bus` and `Unexpected`; readings as `int` in thousandths. Recommended as written (tracker `library_vocabulary_names`).
3. **`Color` leaves the Basis** and becomes the library `color`, so that the Basis knows no effect and the base's color is the `u32` that the kind states. Recommended; it costs `libraries = ["color"]` in each program of colors, and section 29's sentences on the structure change with the move. The alternative keeps `rgb` and `rgbw` in the Basis, as the makers of the kind's value, and moves `dim` and `wheel` alone (tracker `color_moves_to_a_library`).
4. **A library may bring a process and pins that the program's file does not spell out**, and the listing and `smlm run` say what it brought. Recommended: without it the heart's project file is fifteen lines. The alternative is that every process and every device line stands in the program's own file, and a library's project file holds its `libraries` alone (tracker `library_process_seen`).
5. **What 0.1 holds.** Recommended: the mechanism; the move of `Color`; `servo`, `motor`, `tone`, `button` and `strip`, which need nothing new; `part`, `registers` and `mpu6050` with the first I2C controller; `grid` with the micro:bit. After 0.1: the rest of the catalog's 25, a `settings` library with a store on flash, frameworks, and whatever fetches a library (tracker `library_scope_of_first_release`).

Open, and not the owner's:

- Whether a process scans 25 LEDs without flicker beside one that computes is unmeasured (tracker `microbit_leds`).
- The delay and the fuel of a reading that sleeps for its answer are unmeasured on a board (tracker `device_wait_without_mailbox`).
- A person's own library is tested on its part, or against a kind's fake that a C test plays. A script of recorded exchanges that `smlm` plays on a desk, so that no C is written, is not designed (tracker `library_fake_scripts_for_users`).
- A second process of a library needs an entry and ten device lines in the program's file. Lines of devices beneath a `[[process]]` table would spare the entry (tracker `library_two_instances_with_devices`).
- The lamp keeps its color without power only with a store on a board (tracker `settings_library_needs_flash_store`).
