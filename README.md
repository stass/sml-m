# SML/M

SML/M is a small, statically typed language for microcontrollers, in the
Standard ML family. Programs are compiled on a workstation to compact
bytecode, checked by a verifier, and run by an interpreter written in C23.
One runtime runs many applications side by side, and each application is a
set of isolated processes that send each other messages, as in Erlang.

## A first program

This program blinks an LED:

```sml
(* On, wait, off, wait, and again: a loop is a function that calls itself. *)
fun blink led =
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
   blink led)

fun main {led : Pin.output} = blink led
```

`main` is where a program begins. In the braces it asks for a device, an output pin, and
calls it `led`. A second file, the project file, says which pin of the board that is:

```toml
[devices]
led = "D7"
```

With SML/M's firmware on a KB2040, and with another name of a pin on a
[Raspberry Pi Pico](docs/guide/README.md), the [Dongle](docs/dongle.md), the [nRF54L15-PDK](docs/nrf54l15.md) or the
[micro:bit](docs/microbit.md):

```sh
smlm new blink    # makes a directory blink with this program and project file
cd blink
smlm run          # builds the program and puts it on the board over USB
smlm stop         # takes it off again
```

The program stays on the board and starts again whenever the board has power.

## Status

Under construction, with nothing released yet. The language, the image format
and the interfaces still change without notice.

A page to try it in the browser, with no board, made before the first release:
<https://sml-m.org/>.

What works today:

- the language, its compiler and a reference evaluator;
- memory management, and reading and building binary data;
- applications of several processes that send each other messages and wait for
  answers, with timers and deadlines;
- `Process.sleep`, which pauses one process while the others go on;
- starting a process again after it stopped at a mistake;
- saying a line of text, which `smlm run` shows ([`Log.line`](docs/language/log.md));
- Bluetooth on Nordic's boards and the micro:bit V2: a program offers values that
  a phone reads and writes, or tells everybody nearby a reading (not tried with a phone);
- pins, and on some boards parts on [I2C](docs/language/i2c.md),
  [SPI](docs/language/spi.md) and [serial lines](docs/language/serial.md), sensors
  of [distance](docs/language/distance.md) and of
  [temperature and humidity](docs/language/climate.md), and small screens.

On macOS, Linux and FreeBSD `smlm` runs programs that use no pin, and QEMU's `mps3-an547` runs the
tests. On a board you load your own programs with `smlm run`. The table says what each board's firmware
offers them and, in its last column, what was tried on a real board ([the whole list](docs/tried.md)).
**The rest is not tried.**

| Board | What its firmware offers | Tried on a board |
|---|---|---|
| Raspberry Pi Pico and Pico W (RP2040, Cortex-M0+) | input and output pins, the Pico's LED among them, a strip of up to 512 color LEDs on any pin, PWM, analog inputs, the chip's temperature, I2C, SPI, serial lines, sensors of distance, temperature and humidity; one firmware for both, which finds out which it is on. A program cannot light the LED of the Pico W, and has no radio yet | Programs run on a Pico W, and a kit's small screen, distance sensor, motion sensor, DHT11, knob, joystick, servo and ring of color LEDs work with it. A plain Pico was not tried |
| Raspberry Pi Pico 2 (RP2350) | input and output pins, its LED among them, a strip of up to 512 color LEDs on any pin, PWM, analog inputs, the chip's temperature, I2C, SPI, serial lines, sensors of distance, temperature and humidity; a firmware file for each of the chip's two kinds of processor | `blink` runs with either of the board's two files. With nothing wired, tests measured its waves, its analog inputs and the signal for a strip of LEDs. Nobody has watched a light on it yet |
| BBC micro:bit V2 (nRF52833, Cortex-M4) | input and output pins, its two buttons among them, the 25 LEDs through [a library in the heart example](docs/microbit.md#a-heart-on-the-leds), I2C to its motion sensor and at its edge, SPI, serial lines, voltages at six contacts (a knob), waves at three (a servo, a dimmed light), notes from its own speaker, how loud it is by its own microphone, sensors of distance, temperature and humidity, the chip's temperature; Bluetooth | Programs run, its motion sensor works, and its speaker was heard with notes and with a spoken sentence. Over Bluetooth a laptop read `battery`, another board connected to `thermometer`, and messages went to a nRF52840 Dongle and back. Its microphone recorded a person's voice, which came back quiet and noisy. Nobody has watched its lights yet |
| LilyGO T-Deck (ESP32-S3) | [its keyboard, trackball, color screen, speaker and microphone](docs/t-deck.md); no radio or battery yet | `smlm install` works on a T-Deck Plus, its keyboard, trackball and screen work, the game `wall` was played on it, and it recorded a person's voice and played it back |
| Nordic nRF54L15-PDK (Cortex-M33) | input and output pins, its four buttons among them, two LEDs as PWM, SPI, an analog input, sensors of distance, temperature and humidity, the chip's temperature, Bluetooth | Programs run. `lamp` says that it sends over Bluetooth, but no other device has received it yet |
| Nordic nRF52840 Dongle (Cortex-M4) | input and output pins, the light LD1 among them, the color light as PWM, SPI, serial lines, sensors of distance, temperature and humidity, the chip's temperature, Bluetooth | `blink` runs. Over Bluetooth a laptop read `battery` and set the color of `rgb_lamp`, whose light nobody has watched yet |
| Adafruit KB2040 (RP2040, Cortex-M0+) | what the Pico has, with a color LED in place of the Pico's LED | Programs that switch four of its pins run, with a firmware made for measuring |
| Adafruit Feather RP2040 DVI (RP2040) | what the KB2040 has, with the red LED too; nothing on its DVI connector | Its color LED burns as a candle, shows colored sparks and goes through the rainbow, by eye. A program for its red LED runs; what that LED showed was not written down |
| Pimoroni Interstate 75 W (RP2350, Cortex-M33) | input and output pins, strips of color LEDs; drawing on a panel of 64 by 32 color LEDs, with a test firmware only | `flames` burns on a panel of 64 by 32 LEDs, and an earlier form of the tutorial's Asteroids-style game ran on it, so far with a test firmware and not with a file of the download |
| Alif DevKit (Cortex-M55) | input and output pins, in test firmware only | SML/M's own tests, with test firmwares |

What is not there yet:

- a release or a download: you build `smlm` and the firmware from this
  repository;
- some devices on some boards: I2C on the Dongle and the nRF54L15-PDK, a serial
  line on the nRF54L15-PDK, I2C and SPI on the Interstate 75 W, and any of I2C,
  SPI, serial lines and timed pulses for parts of your own on the T-Deck and the
  Alif board;
- files, storage and networks for programs, and printing beyond a line of text;
- a command that loads your own program onto the Alif board;
- low-power sleep modes;
- a ready way to embed the runtime in a C program: the header
  [`smlmicro.h`](runtime/include/smlmicro.h) exists, but there is no example
  or package.

Version 0.1, the first release, is for people who load their own programs
onto a board and write no C. It will fully support the Raspberry Pi Pico and
Pico W, the Pico 2, the BBC micro:bit V2, the ESP32-S3 on the LilyGO T-Deck,
and Nordic's nRF54L15-PDK and nRF52840 Dongle. Every other board of the table
above, the Alif board among them, is experimental: it may work, and nothing is
promised of it. What a page of the release lists for a board will have been
tried on that board, and the rest left out or marked.

Somebody who builds the runtime into a firmware of their own gets no promise
from version 0.1. These are planned for after it:

- several applications in one firmware, and messages between two applications
  and between an application and the C code of the firmware around it. The
  processes of one application send each other messages. Two applications on
  one board run side by side and send each other nothing, and the firmware's C
  can neither send an application a message nor take one from it. Until then
  the firmware's C and a program meet through a device: you write a kind and
  its driver in C, and the program calls it and is told by it;
- a guide, an example and a package for embedding the runtime in a C program;
- health reports for a watchdog, a crash record that survives a reset, and
  low-power sleep;
- a run recorded on a board and replayed on a computer, the memory planner,
  debug builds and snapshots;
- checksums and math computed by the runtime's own C, and files for a program
  on a computer;
- a board that is a USB keyboard, a knob, a remote control and the DS18B20
  thermometer, recorded sound, the Bangle.js 2 watch, and the T-Deck's radio,
  GPS and card;
- the Alif board as a supported board.

The [design](docs/design/README.md#release-scope) says what is planned, and
the [plan](docs/implementation-plan.md#the-first-release) what is left before
the release.

To see an LED blink on a board, start at [the guide](docs/guide/README.md) with a
Raspberry Pi Pico, and with another board at [its own page](#documents).

## Features

- **Types without annotations.** Algebraic data, pattern matching, modules and
  type inference from Standard ML, with integers of fixed sizes. There is no
  null, and a signed overflow is a fault, never a wrong number.
- **Isolated processes.** Each has its own heap, which no other process can
  reach, so a fault in one cannot damage another.
- **Fair scheduling.** Every step costs fuel, so no application can keep the
  processor to itself.
- **Bounded memory.** An application's image states all its memory, and all
  of it is reserved when it loads. Regions free memory without a collection,
  and the compiler checks that no reference outlives its region.
- **Binary data by pattern.** Wire formats are matched and built directly:

  ```sml
  (* A frame: a marker, a kind, a length, and that many bytes of data. *)
  fun decode (frame : bytes) =
    case frame of
      <<0xA5:u8, kind:u8, n:u16, data:bytes(n), _:bytes>> => kind + total (data, 0w0)
    | _ => 0w0

  and total (data : bytes, sum) =
    case data of
      <<x:u8, rest:bytes>> => total (rest, sum + x)
    | _ => sum
  ```

- **Checked images.** A verifier checks every image when it is built and again
  when it is loaded, so the runtime trusts no compiler.

## Processes and messages

A process is a small program of its own, with its own memory. Processes share
nothing: they work together by sending each other messages. This one keeps a
running total:

```sml
(* A message says "add this number", or "send the total to this process". *)
datatype message = Add of int | Get of int Process.pid

fun count (total, inbox : message Process.mailbox) : unit =
  case Process.receive inbox of
    Add n => count (total + n, inbox)
  | Get asker => (Process.send (asker, total); count (total, inbox))

fun counter ((), inbox) = count (0, inbox)
```

`receive` waits for the next message, and `case` picks the line that fits it.
Then `count` calls itself with the new total and waits again. That is a loop:
nothing piles up, and no variable ever changes.

Another process uses the counter by its name:

```sml
fun visitor ((), inbox : int Process.mailbox) =
  (Service.send (Services.counter, Add 2);
   Service.send (Services.counter, Add 3);
   Service.send (Services.counter, Get (Process.self inbox));
   if Process.receive inbox = 5 then () else General.unreachable ())
```

- **Messages have types.** Sending the counter anything but an `Add` or a
  `Get` does not compile.
- **Messages are copied,** so no process can change another's data.
- **Sending never waits.** `send` returns at once, and its result says whether
  the message was taken: the other mailbox may be full, for example.
- **Waiting is free.** A process that waits for a message uses no fuel.

A project file, `app.toml`, names the processes. For the two above it is:

```toml
[[process]]
entry = "counter"

[[process]]
entry = "visitor"
```

What the file leaves out, the memory of a process for example, `smlmc` fills in:
an empty file is an application of one process, `main`. The option
`--listing FILE` writes down every figure, ready to copy and change. With both
pieces of the program in `counter.sml`, `smlmc build --debug app.toml counter.sml
counter.img` compiles the application, and `smlm counter.img` runs it. A wrong
total stops the visitor with a message. When the visitor is done, the counter
still waits for messages, as it would on a board. `smlm` says so, with the line of
`counter.sml` where it waits, and goes on until you press Ctrl-C.

## Regions

Most programs need memory for a moment only: a buffer, a table, a list on the
way to a result. A region holds such data and frees all of it at once when it
ends. This function counts the different characters of a text, and marks in a
table those it has seen:

```sml
(* How many different characters does a text have? *)
fun different (text : string) : int =
  region scratch limit 2048 in
    let
      val seen = Array.newIn (scratch, 256, false)
      fun count (i, found) =
        if i = String.size text then found
        else
          let val c = Char.ord (String.sub (text, i)) in
            if Array.sub (seen, c) then count (i + 1, found)
            else (Array.update (seen, c, true); count (i + 1, found + 1))
          end
    in
      count (0, 0)
    end
  end
```

`region scratch limit 2048 in ... end` opens a region named `scratch` that may
grow to 2048 bytes. `Array.newIn (scratch, ...)` puts the table there. At the
`end` the table is gone, and only the count is left.

A process has 1024 bytes for its regions unless the project file says
otherwise, and this table needs more:

```toml
[[process]]
scratch_bytes = 2048
```

- **Freeing costs next to nothing.** Nothing is searched or collected, however
  much the region holds.
- **Nothing can be used after it is freed.** A function that returned the table
  itself would not compile:

  ```
  the result of this region block, the value at 5:18, borrows from the block's own
  region; copy that value to the heap, or to a region that encloses the block,
  before the block ends
  ```

- **The limit is checked.** Outgrowing it is a fault of that process alone.
- **Regions are optional.** What is built without one lives on the process's
  heap, and a garbage collector frees it.

## Devices

A program is handed its devices when it starts, as [the first one](#a-first-program) is
handed its pin.

- **Other devices.** A project file can also name, where the board has them, a
  color LED or a [strip of color LEDs](docs/language/color-leds.md) on a pin
  (`ColorLed.strip`), a pin that makes a PWM wave (`Pwm.output`), a pin that
  measures a voltage ([`Analog.input`](docs/language/analog.md)), a part on I2C,
  SPI or a serial line, the [chip's temperature](docs/language/temperature.md),
  and values for a phone.
- **A device can say when it is ready.** With
  [`Process.watch`](docs/language/watching.md) a program gets a message when an
  operation that a busy color LED refused is worth another attempt.
- **A mistake does not end everything.** The project file can ask for a process
  to be started again: in [examples/restart](examples/restart/restart.sml) an
  LED keeps blinking while another process fails over and over (it ran on the Dongle
  with `led = "LD1"`, and nobody looked at the LED).
- **Processes can be started as work comes.** In
  [examples/sparks](examples/sparks/sparks.sml) a new spark is lit on a color LED
  every half second. Each is a process of its own, four burn at most, and one
  that fails goes out alone (not tried with an LED yet).
- **A servo is one line away.** With `libraries = ["servo"]` in its project file,
  [examples/knob](examples/knob/knob.sml) turns a servo as far as a knob is
  turned, and is written to keep it still while nobody turns the knob. With `robot`,
  [examples/robot](examples/robot/robot.sml) drives two motors while something moves.
  With `stepper`, [examples/second_hand](examples/second_hand/second_hand.sml) turns a hand
  by 6 degrees each second. A servo followed a knob on a Pico W with
  [another program](docs/tried.md); these three examples were not watched on a board.
  [Servos, motors and a robot](docs/language/motors.md) has the wiring.
- **A thumb joystick.** With `libraries = ["joystick"]`, `Joystick.read` says how far the stick is pushed, and
  [examples/joystick](examples/joystick/joystick.sml) moves a dot over a small screen with it
  ([how](docs/language/analog.md#a-thumb-joystick)). A kit's joystick works with it on a Pico W.
- **A tune, a rainbow, a press of a button.** The libraries `tone`, `strip` and `button`
  do what [examples/tune](examples/tune/tune.sml),
  [examples/rainbow](examples/rainbow/rainbow.sml) and
  [examples/button](examples/button/button.sml) show, each in a few lines. None of the three
  was tried on a board yet.
- **A picture on the micro:bit's LEDs.** The library `grid` lights them in a process of its
  own, so [examples/heart](examples/heart/heart.sml) moves a text over them and then
  shows a heart while the program counts prime numbers without rest. It ran on a micro:bit V2.
  The same LEDs feel light: [examples/night_light](examples/night_light/night_light.sml) lights
  them in the dark (not tried).
- **A sensor of motion.** The library `mpu6050` reads one on two wires, and
  [examples/tilt](examples/tilt/tilt.sml) colors a strip of LEDs by how it is tilted (not tried).
  `registers` reads any part of that sort, by a line or two for each
  ([I2C](docs/language/i2c.md)). On a Raspberry Pi Pico W it has read a kit's sensor.
  `lsm303agr` reads the one inside a micro:bit V2, and
  [examples/marble](examples/marble/marble.sml) rolls a dot over its LEDs with it; it ran there, and nobody has looked at which way the dot rolls.
  `compass` says where north is, by the same part, and [examples/needle](examples/needle/needle.sml)
  shows it on the LEDs (not tried).
- **Text and pictures on a small screen.** `Screen.print (screen, "Hello!")` puts a word
  on the screen of 128 by 64 dots that many kits have, or on the color screen of a T-Deck
  ([how](docs/language/screens.md)). [examples/screen](examples/screen/screen.sml)
  shows the room's temperature and humidity on the small one (the parts were tried, this program not yet), and the library draws bars
  and small pictures too. The same functions draw on the micro:bit's 25 LEDs and on a panel of
  color LEDs ([LEDs as a screen](docs/language/screens.md#leds-as-a-screen)), which no board has shown yet.
- **Letters on a character display.** `Lcd.print (lcd, "21 C\n28 %")` writes on the display of two lines that
  many kits have ([how](docs/language/lcd.md)). It has not been tried with a real part.
- **Small games.** `Screen.frame` shows moving things thirty times a second, and
  [a page](docs/language/games.md) builds a game with a ball and a bat step by step.
  [examples/catch](examples/catch/catch.sml) is that game.
  [examples/snake](examples/snake/snake.sml) and [examples/gaps](examples/gaps/gaps.sml), a
  flier with one button and a buzzer, are two more, [examples/rocks](examples/rocks/rocks.sml)
  is a ship among rocks with four buttons, and [examples/wall](examples/wall/wall.sml)
  is a wall of colored bricks on the T-Deck, with sounds. [examples/snake_leds](examples/snake_leds/snake_leds.sml)
  is the snake on a micro:bit's own LEDs and buttons, and in
  [examples/roll](examples/roll/roll.sml) you tilt that board to roll a marble to a light.
  [examples/bends](examples/bends/bends.sml) is a racer whose road runs to the horizon.
  [A list](docs/language/games.md#choose-a-game) shows a picture of each and the parts it needs.
  Of these only `wall` has been played on a board, a T-Deck.
- **Distance, temperature, humidity.** The libraries `hcsr04`, `dht11` and `dht22` read
  [a sensor of distance](docs/language/distance.md) and
  [sensors of temperature and humidity](docs/language/climate.md). `hcsr04` and `dht11`
  have each been tried with a kit's sensor.
- **Air pressure.** The library `bme280` reads [a BME280](docs/language/climate.md#a-bme280-the-pressure-of-the-air-too). It has not been tried with a real part.
- **Light.** The library `veml7700` reads [a VEML7700](docs/language/light.md). It has not been tried with a real part.
- **Somebody comes, or rain.** A motion detector, a relay and a rain plate need no library ([how](docs/language/relay-and-detectors.md)):
  [examples/visitor](examples/visitor/visitor.sml) switches a lamp on when somebody comes. None of the three was tried with a real part.
- **Numbers by chance**, for a die or a game: [`Random.below 6`](docs/language/chance.md). Each run draws others, on a computer and on a board (tried on the nRF54L15-PDK, the Dongle and a T-Deck Plus).
- **The date and the time.** The library `ds3231` sets and reads [a DS3231](docs/language/clock.md). It has not been tried with a real part.
- **The keys of a T-Deck.** The library `keyboard` reads the board's own keyboard, and
  [examples/keyboard](examples/keyboard/keyboard.sml), not tried in this form, says each line that is typed
  ([how](docs/language/keyboard.md)). `Keyboard.start` and
  `Keyboard.read` have read the keys of a T-Deck Plus; `Keyboard.key`, which waits for a key, has not
  run on a board yet.
- **Sounds of a T-Deck or a micro:bit.** The library `sound` plays notes, sweeps and rows of them on the
  board's own speaker, and with [examples/piano](examples/piano/piano.sml) the T-Deck's keys are a piano
  ([how](docs/language/sounds.md)). A piano and a game were heard on a T-Deck, and nothing on a micro:bit yet.
- **Where am I?** [examples/gps](examples/gps/gps.sml) lights the board's LED while a GPS
  module on a serial line knows its place: one wire, and `gps = "GP5"` in the project
  file of a Raspberry Pi Pico. It has not heard a module yet. A micro:bit V2 and the
  nRF52840 Dongle have [serial lines](docs/language/serial.md) too.
- **More to try.** [examples/candle](examples/candle/candle.sml) turns the
  KB2040's color LED into a candle (not tried). On the nRF52840 Dongle a phone can set the
  color of the board's own light, which was not tried with a phone: [docs/dongle.md](docs/dongle.md) goes from a new
  Dongle to that lamp.

## Libraries

A library knows a sensor, a motor or a screen, so that a program need not. Many ship with SML/M, and
nothing is downloaded: a program names those that it uses in the first line of its project file.
With `libraries = ["servo"]` there, `Servo.set (servo, 90)` turns a servo to 90 degrees.

- [Libraries](docs/language/libraries.md) lists them all, each with its page.
- [Programs with libraries](docs/language/programs-with-libraries.md) is the place to begin: one part, two parts, and
  a tune that plays beside them.
- [Writing a library](docs/language/writing-a-library.md) shows how to write your own: a file in a directory of your project.

## Documents

- [docs/design/](docs/design/README.md): the design, the one normative document, one file per section.
- [docs/guide/](docs/guide/README.md): the guide, for somebody new to all this: from a
  Raspberry Pi Pico in its box to a button, a sensor and a screen.
- [docs/download.md](docs/download.md): which computers SML/M runs on, which file is for
  which board, and what to do when the way there was cut.
- [docs/tried.md](docs/tried.md): what was tried on a real board, and what was not.
- [docs/dongle.md](docs/dongle.md): from a new nRF52840 Dongle to a lamp that a phone sets.
- [docs/pico.md](docs/pico.md): which pin is which on the Raspberry Pi Pico and Pico W, and what each can do.
- [docs/microbit.md](docs/microbit.md): your own programs on the BBC micro:bit V2.
- [docs/nrf54l15.md](docs/nrf54l15.md): your own programs on the nRF54L15-PDK, a lamp with
  Bluetooth among them.
- [docs/pico2.md](docs/pico2.md): the same for the Raspberry Pi Pico 2, whose steps are new and mostly untried, and
  [docs/interstate75w.md](docs/interstate75w.md): the Interstate 75 W, which is experimental.
- [docs/t-deck.md](docs/t-deck.md): your own programs on the LilyGO T-Deck.
- [docs/language/](docs/language/README.md): the reference, a page for each thing that a
  program can do, and every function. One page more,
  [regions and locality](docs/language/locality.md), is for whoever works on SML/M itself.
- [docs/implementation-plan.md](docs/implementation-plan.md): milestones,
  work items, design gates and the working method.
- [spec/](spec/README.md): formal specifications in Strata, and TLA+ models
  in `spec/tla/`.
- [docs/track/](docs/track): open work outside the plan; `tools/track`
  prints its summary.
- [CLAUDE.md](CLAUDE.md): the working agreement for every change.

## Building and checking

A build from a checkout needs clang 20 or later, CMake, Ninja, OCaml 5 with
dune, and Ruby 3.2 or later. The protocol models also need a JVM and the
TLA+ tools (`TLA_TOOLS_JAR` names the jar). Build output goes outside the
source tree, to `../microml-build` unless `BUILD=` says otherwise. The
runtime and compiler builds each generate their instruction and image
tables from `spec/` with Ruby (`RUBY=` names another interpreter).

The compiler builds with dune and the OCaml packages of an opam switch
(Menhir, Alcotest, QCheck). Load the switch's environment before running
`make` with `eval $(opam env)`, or pass the command:
`make check C=compiler DUNE='opam exec -- dune'`.

```sh
make help                 # the targets
make check C=compiler     # the compiler's build and tests
make check C=runtime      # the C runtime, plain and with sanitizers
make check C=spec/isa     # one component, specification or model
make spec                 # every specification and model
make gate                 # every suite, once before each commit
```

## License

BSD 2-Clause; see [LICENSE](LICENSE).
