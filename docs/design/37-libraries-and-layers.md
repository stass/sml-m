# 37 Libraries and frameworks: the layers above the base

## Decisions every reader needs

- **Three layers, and none names one above it.** A *kind* of device with its driver gives raw access to hardware: operations that return at once (section 13). The *Basis* is the language's own structures. A *library* knows a part or a behavior, is written in the language, and may name other libraries. A new thing finds its layer by what it must know ("The layers"). A framework is a library whose function is handed the program's, and no layer of its own.
- **A library is functions over what its caller hands it.** It is handed devices and names no pin. The libraries that ship take no mailbox and wait in one way, by sleeping, so a call takes none of its caller's messages and reorders none, and two libraries are combined by calling one and then the other. One function is the exception, `Grid.light`.
- **A library drops no refusal, and each function says what its return means.** A function waits until it can, answers why it could not, or ends the process at the library's own line, and one sentence says what has happened when it returns. No wait has a count of the library's own: the driver ends each, or for `Grid.scroll` the screen's process.
- **A process is for what must go on, or fail, apart from the rest.** The scan of a matrix and a tune are such. The library supplies the function that the process runs, and the program's project file declares the process and every pin. A library's own file names other libraries and nothing else.
- **A program tells a process, reads a part, and is told by a message it chose.** Commands go down as messages of the library's type. Readings come up as the values of calls. A device that has something to say sends the message that the program gave `Process.watch` (section 13), and the program then reads. No library registers a callback.
- **One vocabulary over every library.** The first argument is what the call acts on. `start` gives a part that is ready, as the value that the other functions take. A quantity's name reads it, and `set` states an output. A reading is an `int` whose unit stands in one table, and in a name where a reader would guess it wrong. No library has a `close`: the end of a holder is the base's (section 13, "Ends"), and `stop` says only that what moves stands still.
- **What a library decides is a pure function**, which a test runs with no device, over a state that the program keeps where something is remembered. The function that applies it and sleeps stands beside it. The one state that a library's value keeps is the mark of a screen, which says what is known of the glass and nothing of the program (section 44, "The mark").
- **A library is a directory, named in one line of the project file, and gives the structure of its name**: `servo` gives `Servo`, and nothing else of its source is seen. The build takes the project's `servo/servo.sml` where there is one and otherwise the text that ships inside the compiler. It elaborates each library once, against the Basis and the libraries that the library's own file names. There is no registry, no download and no version.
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
4. It is arithmetic on the language's own values, or on a value that a kind takes or gives, and knows neither a part nor a pace: the **Basis**.

Whatever can be written in the language over the kinds is not a kind, and whatever knows a part or a pace is not the Basis.

**A library that is named for a use holds only what that use alone needs.** What a second kind of program would call goes to the library of the part or the behavior that it is about, or to the Basis. So there is no library `game` for a frame of moving pictures, which is `screen`'s, or for chance, which is the Basis's, and the name stays free for what only a game needs (section 46, "Where each part lives").

**Why `Color` is not a library.** The Basis holds the kinds' structures and the arithmetic on the values that they take and give; a library begins where a part or a pace is known. A color is the `u32` that `ColorLed.set` takes, and `Color.rgb`, `rgbw`, `dim` and `wheel` are arithmetic on it that knows no strip, no pin and no pace. Such arithmetic stands with the kind whose value it is, so that one value has one place to look and a program of colors names no library; what waits for a strip or paces an effect is the library `strip`. The owner decided so on 26 December 2026. `ColorLed` is a kind, since no process can make a strip's waveform, and `Bluetooth.read`, `write` and `advertise` are the surface of their kind, in the Basis because the forms below them lend memory (section 13, "A library over a kind"). The candle stays an example; its flicker is an effect for `strip`.

**Frameworks.** A framework is a library whose function is handed the program's functions and decides when they run: the loop of a state machine, a menu, a robot's drive. It runs in a process that the program declares and is a library by every rule of this section. The language has no functors, so it takes its parts as arguments of a function. None ships in 0.1, none is designed here, and no program below needs one.

**Displays.** A panel and its bus are kinds, and drawing is a library, `screen`. Its pictures, its functions and their contracts are section 44's.

### A library is functions

A library's functions take the device, or the devices, that the caller holds: `Servo.set (servo, 90)` on a `Pwm.output`, `Mpu6050.start imu` on an `I2c.device`. The device came to the caller in its entry's record, from a line of the project file (section 13), so the library opens nothing and names no pin, as a module of Espruino is handed its bus and a driver of TinyGo its bus value [F7] [F8]. Two parts of one sort are two devices and two calls: a library has no instance to declare.

**It waits by sleeping, and holds no mailbox.** Where something needs time, a delay that a data sheet asks for, an exchange on I2C whose outcome comes later, a strip that still sends its last frame, the function sleeps a thousandth of a second and asks again. Between two exchanges of one run, each over in less than a thousandth on a bus at the speed that such a part is given, it sleeps for no length instead, which is measured, and which the library `screen` alone does (section 44, "Showing"). `Process.sleep` looks at no mailbox and loses no message (section 12), so whatever was sent to the caller meanwhile waits in its ring, in its order; a function that waited on the caller's mailbox would take every other message in its turn (the [note on waiting](../language/waiting.md)). The device's watch is the program's, for a message of its choosing. This is a rule of the libraries that ship, which their signatures show and review keeps: the language does not give it to every library, since a function that is handed a mailbox can receive from it. `Grid.light` alone is handed one (section 53): what it asks for is another process's to measure, and an answer from a process is a message. It loses every other message that comes before the answer, and its page says so first. The functions that a library of registers is handed run while a driver lends its memory, where no wait can be written (section 5).

**The driver ends every wait**, except that of `Keyboard.key`, which waits for a person. A library's wait has no count of its own but one: `Keyboard.start` asks a part that is still starting again and again, for two seconds (section 41). Three times make up the length of any other. *What it waits for* has a bound of section 13 or 29: the one outcome of an accepted exchange comes within the bus's bound, and a strip is free a frame and its latch after it took one, or two frames where its holder began during an end. *What stands before it*: a start that the bus refuses as busy is asked again until the bus lets go or is of no use, which has no end until a driver bounds a bus that never lets go (tracker `bus_that_never_reports`). *The sleeps* never end early and end late by the turns of other processes (section 12), once for each sleep of a call. `Grid.scroll` alone waits for a process and no driver, for room in the mailbox: `Grid.scan` makes some at each row, and an entry of the program's own in its place that lives and receives nothing would hold the caller without end. The library takes every outcome that it meets: its own, since one that nobody takes leaves the device busy for every later call, and one that an exchange of the program's own left behind, which it drops, so that no use of `I2c` before a library's call makes that call wait without end.

**What a return means is part of each function's contract**, one sentence that the guide states with what bounds the wait ("The libraries of 0.1"). It is often less than the name says: `Servo.set` returns when the output has taken the pulse, not when the shaft has arrived; `Grid.show` when the picture is in the screen's mailbox; and what `start` gave says that the part answered then, not that it still does. Meanwhile the caller's mailbox is a ring as ever: a sender may be answered `Full`, the signals of one watch merge, and a message that asks for a stop is met after the call (section 12). A program that must answer sooner calls the library's pure function from its own loop, or gives the wait a process.

**It drops no refusal.** What a kind refuses, a library's function meets in one of three ways, and `ignore` of a kind's answer is none of them, but for an outcome that a library drops because it is of an exchange that is not its own.

- *It waits*, where waiting ends the refusal: the busy strip, the busy bus.
- *It answers*, where the cause lies outside the program and may pass: a part that is unplugged, a bus that failed. The program's match says what follows.
- *It ends the process*, by `General.unreachable` at the library's own line (section 4), where no board that ships gives the refusal: a PWM output that cannot make a servo's pulse, a reply longer than a board has room for. The process's outputs then go to the ends that their lines state (section 13), which stops a motor whose lines say `end = "low"`, as the examples' do; the report names the library's file and line (section 17); and section 12's policy says what follows. A program in the language asks for every value of each shipped library's ranges against each port's arithmetic of waves on a host, and for the ends of each range at each board's checkpoint, so a board that refuses one fails there and not in a person's program.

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

A button is the first case. Its contacts bounce when they close and when they open, so a press is not a change of the pin. The library has a state, whose first value `Button.released` is a button that nobody holds, and a pure step, `Button.step (state, down)`, which is told whether a look found the button down. A level counts once two looks in a row have found it, and `Button.pressed` is true in the state of the look that made the button count as down, and in no other: one press however the contacts bounce and however long the button is held, and none for what no two looks in a row of the program's loop find, a hundredth of a second or so apart. `down` is the button's and not the pin's: `Button.down pin` answers it for a button between its pad and ground, whose pin reads low while it is pressed (the [note on buttons](../language/buttons.md)), and a button to the supply hands the step `Pin.read pin`. CircuitPython's debouncer is `update` and then `fell` in the same loop [F2]. A program that does nothing between presses waits for the pin's watch and uses no time, as the note shows.

### The vocabulary

Every library that ships follows it, and the guide for a library's author states it with examples. The owner approved its words on 26 December 2026: `start`, `set` for an output, and whole numbers in fixed units; and on 28 December those of a sensor: a part that is named by its type, `read` for the checked reading, and the unit's name for the plain one.

| What | Form | Rule |
|---|---|---|
| What a call acts on | The first argument | A device, the value that `create` or `start` gave, or a process's service |
| A sensor | `type sensor`, a second name of the kind that it is wired as | The entry of `main` names the part by it, and the library's functions take it. No library of a sensor has a `create` (section 45) |
| A part made a value | `create device` | Where one function serves parts of several kinds, as `Screen.print` serves any screen (section 45). It sends nothing and cannot fail |
| A part made ready | `start part` | Where a part must be asked or told something first. It asks the part who it is, wakes it and sets what the library's arithmetic assumes, and gives the value that the other functions take, of a type of the library's own that holds the device: no reading can be asked of a part that was not started. A screen is the exception: it is one type before its start and after it, and says itself that it was not started (section 45). It answers a result where the part can fail to answer, and the value alone where nothing can fail. A part that fails later is started again. A part whose every measurement is asked for anew has none: its `read` asks who it is, sets it up and measures, each time, so nothing that another program or a loss of power left in it reaches a reading |
| What an error means | `explain error` | A sentence for a person, which says what to look at. A plain reading says it with `Log.line`, and a program that handles the error can |
| A checked reading | `read` | Measures once, now, and may sleep. It gives all that one measurement has, in the units below. What the part cannot give is an `Err`, never a number that could be a reading. Where nothing can fail, as with two voltages, it gives the numbers alone |
| A plain reading | The unit's name where the number is a whole one of it, `celsius`, `fahrenheit`, `percent`; else the quantity's, `acceleration` | The number itself, for a program of one part. It waits for its sensor without end, and says one line where it has to (section 45). One name for one quantity in every library that has it, as Zephyr's channels and CircuitPython's drivers have [F10] [F2]. A part of which no echo and no part look the same answers an `option` and waits for nothing, as `Hcsr04.millimeters` does |
| A plain action | `Screen.print (screen, text)` | As a plain reading, for a part that is told something: it makes the part ready where that is needed, and returns nothing once the part has it (section 45) |
| An output | `set (thing, value)` | States what the output is to be, as `Pin.set` and `Pwm.set` do. A value outside the range is held to it, as `Color.rgb` holds its parts: a servo told 200 degrees goes to 180 |
| Being told | `Process.watch (device, inbox, message)` and then the reading | The base's one function. A part's interrupt line is a pin of the entry's record |
| A behavior | A name for what it does, `melody`, `fill` | Its own sentence says what has happened when it returns |
| What a behavior remembers | A state, its first value and a pure `step` | The program keeps the state and hands it to each step. A library keeps none |
| A number with a unit | `int`, by the table below | Rounded to the nearest, a half away from zero, so that a reading and its opposite differ by the sign alone. A library whose own arithmetic needs fractions computes in `f32` and answers whole numbers |
| A failure of a part on an I2C bus | `Registers.error`: `NoAnswer`, `Bus`, `Unexpected` | One datatype for the libraries of such parts, given a further name in each by datatype replication (section 4), so two libraries' readings pass their errors on in one `let` of `val*` |
| The end | Nothing | The end policy of the device's line (section 13). No library has `close` or `deinit`. `stop` is an output's word: `Robot.stop` says that the motors stand still, and their outputs stay the process's |

**Units.** The unit is the one that people say, in thousandths where whole ones are too coarse: thousandths of g; thousandths of a degree Celsius, of a percent of humidity and of a hectopascal of air pressure from `read`, and whole degrees, Celsius or Fahrenheit, whole percents and whole hectopascals from the plain readings; whole lux, from both; millimeters; a date and a time as six whole numbers, the year with its century and the hour from 0 to 23; degrees for an angle; a percent of full drive, signed by its direction, for a motor, whose speed nothing measures; hertz; thousandths of a second for a note's length; 0 to 255 for a part of a color. The guide has the table with each function's range. Where a reader would guess the unit wrong, a name carries it: a function, `millimeters`; a constant for the scale, `Mpu6050.g`, which is one g as `acceleration` counts it; or the type, a `Time.duration` that `Time.fromMilliseconds` makes.

**Errors.** `NoAnswer` says that the part did not acknowledge: the wiring, or the address. `Bus` says that the bus failed, or did not end the exchange in its time. `Unexpected` says that something answers, and not as this part does. Of a write that failed the part may have taken some bytes, so the three have one answer, to start the part again, and are shared only by libraries whose `start` may be repeated. A library whose part must not be told a thing twice declares its own errors; the kind's cases stay for a program that uses `I2c` itself; and `Result.mapErr` joins two types where a program chains them (section 4). A checked reading stands inside a result, and a match that leaves a case out does not build: the line that says what the program does with a part that is unplugged is in the program, where TinyGo's reading of an acceleration returns no error and CircuitPython's raises [F8] [F2].

### The libraries of 0.1

The first six need nothing new; `grid` stands on the micro:bit's LEDs, `registers` is what a library of a part on an I2C bus stands on, as `mpu6050`, `lsm303agr`, `bme280`, `veml7700`, `lcd` and `ds3231` do, and `hcsr04`, `dht22` and `dht11` stand on the kind of section 43; the last two share `dht`, as parts with registers share `registers`. A row's last cell is the function's contract: what has happened when it returns, and what it waits for where it waits. The widths of a pulse and the periods of the waves are constants of each library's source.

| Library, and what it is handed | Function | Takes | When it returns |
|---|---|---|---|
| `servo`, a `Pwm.output` | `Servo.set : Pwm.output * int -> unit` | Degrees, held to 0 to 180 | The output has taken the pulse for that angle. The pulse changes at the end of the period that runs, and the shaft follows as fast as the servo turns: nothing tells where it is |
| | `Servo.width : int -> int` | Degrees | Pure: the pulse's width in nanoseconds |
| `motor`, the two inputs of one side of a bridge, `type t = {forward : Pwm.output, back : Pwm.output}` | `Motor.set : Motor.t * int -> unit` | A percent of full drive, held to -100 to 100: above 0 forward, below it back, and 0 lets the motor coast | Both outputs have taken their waves, the one that goes low first. The bridge has them within two periods of the wave ("A motor that turns round") |
| `robot`, a motor for each side, `type t = {left : Motor.t, right : Motor.t}` | `Robot.drive : Robot.t * int * int -> unit` | The left motor's percent, then the right's | Both motors are set, the left first, and stay so until the next call or the end of the process |
| | `Robot.forward`, `backward`, `left`, `right`, `stop : Robot.t -> unit` | | `drive` at 100 and 100, -100 and -100, -100 and 100, 100 and -100, 0 and 0: `left` and `right` turn on the spot, and `stop` lets both motors coast |
| `stepper`, the four inputs of a ULN2003 with a 28BYJ-48, `type wires = {in1 : Pin.output, in2 : Pin.output, in3 : Pin.output, in4 : Pin.output}` | `Stepper.create : wires -> stepper` | | The motor as a value, which keeps the half step it is at and what its turns leave over. It sets no pin and cannot fail |
| | `Stepper.turn : stepper * int -> unit` | Degrees, below 0 for back, of any size | The move is over and no coil has a current. The motor was led to the half step that is nearest to the sum of all turns of this value; nothing tells whether the shaft followed. It sleeps 2 thousandths of a second behind each half step, of which a turn of the shaft has some 4,076, and the turns of other processes lengthen each. A half step is four sets of a pin, of which one changes the pin: the table of the coils stays whole in the source, and three sets are nothing beside the pause. Nothing is allocated |
| `sound`, a `Samples.output`, `Sound.speaker` | `Sound.tone`, `Sound.sweep`, `Sound.row`, `Sound.play`, `Sound.start`, `Sound.stop`; for other libraries `Sound.ofBlocks`, `Sound.blocks` | Hertz, held to 20 to 4,000, and thousandths of a second; 0 or less is a rest | `play`: the sound is over and the output at rest. `start`: the output has accepted the whole sound, for which a longer one than its room waits. `stop`: it has dropped what its hardware does not have yet (section 49) |
| `microphone`, a `Samples.input`, `Microphone.microphone` | `Microphone.loudness`, `Microphone.waitFor`, `Microphone.record`, `Microphone.recordWhile`, `Microphone.rest` | Decibels of sound pressure, good to a few; a length in thousandths of a second | `loudness`: the loudest moment since the last call, for which the first one waits. `waitFor`: it was louder than so many, behind a moment at which it was not. `record`: what was heard for so long, as a `Sound.sound`, and the microphone rests. `recordWhile`: the same, ended sooner by a function that says no. `rest`: the microphone has no supply (section 53) |
| `radio`, a `Packet.messages`, `Radio.radio` | `Radio.send`, `Radio.sendNumber`, `Radio.sendNamed`, `Radio.heard`, `datatype message = Text of string \| Number of int \| Named of string * int` | | A text of up to 124 bytes and a name of up to 32, each up to the end of a whole character. A send waits only behind two that are on their way. `heard` never waits, and what is no text it drops (section 53) |
| `voice`, a `Packet.voice`, `Voice.radio` | `Voice.send`, `Voice.heard` | A length in thousandths of a second | `send`: the recordings of a sound, its first 255 blocks, all twice. `heard`: `NONE` at once while nobody speaks, and else what was said, no longer than asked for and in no more time than that, with silence for what was lost, or `NONE` where that is more than a quarter (section 53) |
| `tone`, a `Pwm.output` | `Tone.set : Pwm.output * int -> unit` | Hertz, held to 20 to 20,000; 0 or less is silence | The output has taken the wave, high for half of each period, which sounds until the next call or the end of the process |
| | `Tone.melody : Pwm.output * (int * int) list -> unit` | Notes, each a pitch as `set` takes it and a length in thousandths of a second | Each note has been set in turn and its length at the least has passed, and the output has taken silence. A pitch of 0 is a rest, and two notes of one pitch sound as one where no rest stands between them. The output changes its wave at the end of a period, so a note or a rest shorter than a period of the pitch before it may not be heard. It waits the lengths together and the turns of other processes between the notes, and nothing cuts it short |
| | `Tone.next : Pwm.output * int list -> int list` | A row of pitches, each as `set` takes it, one for each turn of the program's own loop | The output has taken the first pitch, and the rest of the row is given back. Of an empty row it has taken silence, and the empty row is given back. It waits for nothing: how long a pitch lasts is the time until the next call |
| `button`, a state of the program | `Button.released : Button.state` | | The first state: a button that nobody holds |
| | `Button.step : Button.state * bool -> Button.state` | The state, and whether this look found the button down | Pure: the next state |
| | `Button.pressed : Button.state -> bool` | | Pure: true in the state of the look that made a press, and in no other |
| | `Button.down : Pin.input -> bool` | The pin of a button that joins its pad to ground | True while the pin reads low, bounce and all |
| `joystick`, two `Analog.input`s | `Joystick.read : Analog.input * Analog.input -> {x : int, y : int}` | The inputs of the contacts VRx and VRy | Each in percent of the way from the middle, from ~100 to 100, below 0 for a voltage below half the supply, by one conversion each. 0 in a little over the first quarter of the way to each side, since a stick that is let go may rest there, and 100 from a little short of the end. It waits for nothing, and cannot tell a stick that is not there |
| `strip`, a `ColorLed.strip` | `Strip.draw : ColorLed.strip * (int -> u32) -> unit` | A function from a pixel's number, from 0, to its color | Every pixel has its color and the strip has taken the frame for the wire, on which nothing answers: no LED is known to show it. It waits while the strip still sends, for a frame and its latch at the most, or for two frames where the holder began during an end |
| | `Strip.fill : ColorLed.strip * u32 -> unit` | One color | `draw` with that color for every pixel |
| | `Strip.rainbow : int -> int -> u32` | A step, then a pixel's number | Pure: that pixel's color at that step, for `draw`. An effect has this form, or is a step over a state as the button's is, which the candle's flicker is |
| `grid`, the service of the process that runs `Grid.scan` | `Grid.show : Grid.picture Service.service * Grid.picture -> (unit, Process.sendError) result` | A picture | `Ok`: the picture is in the screen's mailbox. The LEDs show it a round or two later, unless a later one overtakes it. `Err`: it was not taken, since the mailbox is full or the process has ended |
| | `Grid.picture : string list -> Grid.picture` | Five rows from the top, each of five characters from the left, `1` for a lit LED and `0` for a dark one | Pure: the picture. Anything else is a fault |
| | `Grid.scroll : Grid.picture Service.service * string -> (unit, Process.sendError) result` | A text: the letters, which it shows as capitals, the digits and `.,!?-+:/'`. A space and every other character are a gap | `Ok`: the text has moved through from right to left and is gone, and the LEDs are dark. It sleeps 150 thousandths of a second for each column, and waits for room where the mailbox is full. `Err Closed`: the process has ended, and the rest was given up. It never answers `Full` |
| | `Grid.scan`, an entry | The ten pads `row1` to `row5` and `col1` to `col5`, and a mailbox of pictures | Never. It begins with a dark picture |
| | `Grid.scanWithLight`, an entry | The same, with a `Light.row` as `row1` (section 53) | Never. It measures between two rounds for who asked, and is `Grid.scan` in everything else |
| | `Grid.light : Grid.picture Service.service * int Process.mailbox -> int option` | The caller's own mailbox, to which the answer comes | `SOME` of a number from 0, dark, to 255. `NONE`: the process cannot measure or has ended, or a quarter of a second is over. Another message that came before the answer is lost |
| `registers`, an `I2c.device` | `Registers.read : I2c.device * u8 * int * (bytes -> 'a option) -> ('a, error) result` | A register, a count of bytes, up to the 32 that every board has room for, and a function that sees them where the driver lends them | `Ok`: what the function made of the bytes, which were read in one exchange. `Err Unexpected`: it made nothing of them. `Err NoAnswer`, `Err Bus`: they were not read. It waits for the bus to let go of the exchange before, for as long as that takes, and then for the outcome, which the bus bounds. More bytes than there is room for are a fault |
| | `Registers.write : I2c.device * u8 * u8 -> (unit, error) result` | A register and its byte | `Ok`: the part has acknowledged both. It waits as `read` does |
| | `Registers.exchange : I2c.device * int * (writer -> built) * (bytes -> 'a option) -> ('a, error) result` | The bytes to send, as `I2c.exchange` takes them, a count of bytes back, and the function that sees those | As `Registers.read`, for a part that is told something else than a register and one byte: a command alone, a value of 16 bits, several registers that change together |
| | `Registers.wait : I2c.device * (I2c.device -> ('a, 'e) result) * ('e -> string) -> 'a` | A library's own checked reading, and its sentence for each error | What the first `Ok` had. It asks again a second after each failure, without end, and says the sentence of the first with `Log.line`: the loop of a plain reading (section 45) |
| `mpu6050`, an `I2c.device`, `Mpu6050.sensor` | `Mpu6050.start : sensor -> (started, error) result` | The part, whatever an earlier program left in it | `Ok`: the part has said that it is an MPU6050, was reset and measures, in a range of 2 g each way. It sleeps a fifth of a second, a tenth behind the reset and one behind the waking, and waits for three outcomes as `Registers.read` does. `Err Unexpected`: another part answers, and nothing was written to it |
| | `Mpu6050.read : started -> ({x : int, y : int, z : int}, error) result` | What `start` gave | `Ok`: the pull along each axis, as it was measured last, in thousandths of g from -2000 to 2000; `Mpu6050.g` is 1000. `Err Unexpected`: the sensor lost its power since its start and sleeps, so it is started again. It waits as `Registers.read` does |
| | `Mpu6050.acceleration : sensor -> {x : int, y : int, z : int}` | The part, whatever an earlier program left in it | The same three numbers, of a sensor that this call started and read. A try that failed is made again a second later, with its start, without end, and the first in a call is said with `Log.line` |
| | `Mpu6050.explain : error -> string` | An error | Pure: what to look at |
| `lsm303agr`, an `I2c.device`, `Lsm303agr.sensor`: the motion sensor inside a micro:bit V2 (section 36), and that part anywhere else | `Lsm303agr.start : sensor -> (started, error) result` | The part, whatever an earlier program left in it | `Ok`: the part has said that it is an LSM303AGR and measures 400 times a second, in a range of 2 g each way and with the finest of its three resolutions. Its sheet names no reset, so the start writes every setting that the numbers rest on. It reads them once and drops them, since one that an earlier program read by half stands still. It sleeps a fiftieth of a second, in which the part comes to measure so, and waits for four outcomes as `Registers.read` does. `Err Unexpected`: another part answers, and nothing was written to it |
| | `Lsm303agr.read : started -> ({x : int, y : int, z : int}, error) result` | What `start` gave | `Ok`: the pull along each axis of the part, as it was measured last, in thousandths of g from -2000 to 2000; `Lsm303agr.g` is 1000. The exchange brings the part's settings with the numbers. `Err Unexpected`: they are not those of `start`, since the sensor lost its power or was told something else, so it is started again. It waits as `Registers.read` does |
| | `Lsm303agr.acceleration : sensor -> {x : int, y : int, z : int}` | The part, whatever an earlier program left in it | As `Mpu6050.acceleration` |
| `bme280`, an `I2c.device`, `Bme280.sensor` | `Bme280.read : sensor -> ({temperature : int, humidity : int, pressure : int}, error) result` | The part, whatever an earlier program left in it | `Ok`: what one measurement of this call gave, in thousandths of a degree Celsius from -40000 to 85000, of a percent from 0 to 100000 and of a hectopascal from 300000 to 1100000, by the maker's formula and the part's own trimming values. The last exchange asks for a setting that a loss of power takes away. `Err Unexpected`: another part answers, and nothing was written to it; or the part lost its power on the way; or a number is outside its range. Seven exchanges and 15 thousandths of a second of sleep |
| | `Bme280.celsius`, `Bme280.fahrenheit`, `Bme280.percent`, `Bme280.hectopascals : sensor -> int` | The same | One number of one `read`, the nearest whole one, as `Registers.wait` waits for it. The pressure is that of the place, not that of the sea's level which a weather report states |
| `veml7700`, an `I2c.device`, `Veml7700.sensor` | `Veml7700.read : sensor -> (int, error) result` | The part, whatever an earlier program left in it | `Ok`: the light in lux, from 0 to 140000, in steps of a half at the low end, corrected as the maker's note asks, which vouches for that up to some 100000. One setting covers the darkest room and the sun. `Err Unexpected`: another part answers, and nothing was written to it; or the part lost its power on the way; or there is more light than it can tell. Six exchanges and a quarter of a second of sleep |
| | `Veml7700.lux : sensor -> int` | The same | What the first `Ok` of `read` had, as `Registers.wait` waits for it |
| `lcd`, an `I2c.device`, `Lcd.display` | `Lcd.show : display * string -> (unit, error) result` | The display, whatever an earlier program left in it, half of a command among that, and the text | `Ok`: the whole display is the text, if it kept its power through the call. A newline begins the next line, and a line is cut where the display ends. `Err Unexpected`: the part does not hold its wires as they were set. Each call starts the display anew and sends all its places, those among them that one of two lines has out of sight, so nothing is kept of what was sent and no size is stated |
| | `Lcd.print : display * string -> unit` | The same | The first `Ok` of `show`, as `Registers.wait` waits for it |
| `ds3231`, an `I2c.device`, `Ds3231.clock` | `Ds3231.set : clock * time -> (unit, error) result` | The clock, whatever an earlier program left in it, and a `time`, `{year, month, day, hour, minute, second}`, from the year 2000 to 2099 | `Ok`: the clock goes from that time on, and says of itself that it was set. Its alarms are off, and its outputs are as its first power leaves them. After an `Err` it can hold a part of the new time beside the rest of the old, until it is set again. The six numbers go out in one exchange, so none of them can turn over between two. A date or a time that there is not is a fault |
| | `Ds3231.read : clock -> (time, error) result` | The clock | `Ok`: the time, read in one exchange with the clock's own word that it did not stop. `Err NotSet`: it stopped since it was set, or never was, or was set in a form that `set` does not write. `Err Unexpected`: what answers is no time of such a clock. The error is the library's own, with the three of `Registers.error` |
| | `Ds3231.time : clock -> time` | The clock | What the first `Ok` of `read` had, as `Registers.wait` waits for it |
| | `Lsm303agr.explain`, `Bme280.explain`, `Veml7700.explain`, `Lcd.explain`, `Ds3231.explain : error -> string` | An error | Pure: what to look at |
| `screen`, an `I2c.device`, an `Spi.device` with an output, the service of a process that runs `Grid.scan`, or a `ColorLed.strip` | `Screen.create`, `Screen.print`, and `Screen.start`, `Screen.show`, `Screen.clear` over the pictures that they show (sections 44 and 45) | A screen of the program's device or service; a picture and where on the glass it lies | As section 44 states for each function |
| `keyboard`, a `Keyboard.tdeck`, which is an `I2c.device` | `Keyboard.key`, and `Keyboard.start`, `Keyboard.read` | The T-Deck's own keyboard | As section 41 states for each function |
| `hcsr04`, a `Pulse.line`, `Hcsr04.sensor` | `Hcsr04.millimeters : sensor -> int option` | The part on its line | `SOME`: the distance that one echo measured, in millimeters from 19 to 4001, the part's 2 cm to 4 m with what a time may be off (section 43). `NONE`: no echo from there ended within the turn, or its times were lost; it does not say which, nor whether a part is there. It drops an exchange of the program's own that nobody took, sleeps 60 thousandths of a second in front of its pulse, and waits for its turn, which the line's recorder ends, and for the turns before it |
| `dht`, a `Pulse.line` | `Dht.read : Pulse.line * int * (int * int -> 'a option) -> ('a, error) result` | The microseconds of the pulse, and a function that sees the two numbers of 16 bits, humidity and temperature, as the sensor sent them. No program names this library: `dht22` and `dht11` stand on it | `Ok`: what the function made of the numbers, whose sum fitted. `Err NoAnswer`: the reply was the pulse alone. `Err Unexpected`: the reply was no whole answer, its sum did not fit, its times were lost, or the function made nothing of it. It drops an exchange of the program's own that nobody took, and waits as `Hcsr04.millimeters` does, with no pause in front of its pulse |
| | `Dht.decode : int * bytes -> (int * int, error) result` | The pulse, and a reply | Pure: the two numbers |
| | `Dht.wait : Pulse.line * (Pulse.line -> ('a, error) result) * (error -> string) -> 'a` | The sensor's own `read`, and its sentence for each error | What the first `Ok` had. It sleeps two seconds before each try, and says the sentence of the first that failed, no other |
| | `Dht.whole`, `Dht.fahrenheit : int -> int` | Thousandths; those of a degree Celsius | Pure: the nearest whole number, a half away from zero. Degrees Fahrenheit are made of the thousandths |
| `dht22`, a `Pulse.line`, `Dht22.sensor` | `Dht22.read : sensor -> ({temperature : int, humidity : int}, error) result` | The sensor on its line | `Ok`: what the sensor measured before this call, in thousandths of a degree Celsius from -40000 to 80000 and of a percent from 0 to 100000. `Err` and the wait as `Dht.read`'s. The two seconds that the sensor wants between two readings are the program's to wait |
| | `Dht22.celsius`, `Dht22.fahrenheit`, `Dht22.percent : sensor -> int` | The sensor on its line | One number of one `read`, as `Dht.wait` and the two functions of `Dht` make it. It takes two seconds and more, and never returns where no sensor answers |
| | `Dht22.explain : error -> string` | An error | Pure: what to look at |
| `dht11`, a `Pulse.line`, `Dht11.sensor` | `Dht11.read`, `Dht11.celsius`, `Dht11.fahrenheit`, `Dht11.percent`, `Dht11.explain`, of the types of `Dht22`'s | The sensor on its line | The same, the reading from -20000 to 60000 and from 5000 to 100000 |

A tune that must stop at a message is played note by note from the program's own loop, by `Tone.set` and a timer. A few notes beside a loop that has a beat, as the frames of a game are, are a row that the loop hands on by `Tone.next`: the rest of the row is the loop's state, and another row in its place cuts it short (section 50). A wheel that turns the wrong way has its two lines exchanged in the project file. An effect reaches a strip through `draw` alone, so no program of effects meets the strip's `Busy` or drops it.

**The ends of a servo.** 0.5 to 2.5 ms is wider than the travel of each servo read. The sheet that is passed on with the SG90 names no maker and gives 0.5 to about 2.4 ms, while the maker says of its usual servos that they turn 150 degrees; Parallax's guide gives 0.62 to 2.42 ms for 0 to 180 degrees, with its stops some 10 degrees beyond each [F20]. So 90 is near the middle of each, and the last degrees at one end or both ask a servo past its stop. There it leans on the stop with its current and its wear; Parallax's lets go of pulses under 0.5 and over 2.53 ms, which this library does not send. The library cannot know which servo is wired, and a narrower span would keep some from part of their travel; so the guide's page says how to find a servo's own ends, and has the two numbers changed in a copy where 0 and 180 are to be its ends (tracker `servo_limits_without_a_copy`).

**The axes of a motion sensor are the part's.** `Mpu6050` and `Lsm303agr` give the pull along the axes that the maker's sheet draws on the part, since a library of a part does not know how a board bears it. A program for a board whose part is soldered on turns them to the board's edges in its one line that uses them, and the board's section says how the part lies: section 36 for the micro:bit. The compass in the same chip as the LSM303AGR has an address of its own, and the library `compass` reads both, for the one board whose chip lies as that library says (section 53).

**A motor that turns round.** `Pwm.set` changes a wave at the end of its period, a set that meets that end may leave the pad low for a period more, and two outputs of two counters do not change together (section 29). So for up to two periods after `Motor.set` has turned a motor round, each input of the bridge carries its old wave or its new one, in any combination, and for as long as other processes take where the turn ends between the library's two calls. No call can make the two change as one, so the library is written for a bridge on which every combination is a state of the motor, and names it: Texas Instruments' DRV8833 [F19]. Its data sheet gives both inputs low as coasting, one high as driving and both high as braking (7.3.2, table 1); it keeps the two switches of a side apart by a dead time of its own, for which "external implementation is not necessary" (6.5); and it pulls an input that nothing drives low (6.5), so a pad that is not yet set, or is released at an end, lets the motor coast. On it the library needs no pause: it sets the input that goes low first, so that what its first call leaves is a motor that coasts, and a change of direction is two periods at the most of driving, coasting or braking. A bridge of bare transistors, which shorts its supply while both inputs are high, is not what this library drives, and the guide says so beside the wiring. The L298N and the TB6612 are not read (tracker `motor_bridges_beyond_the_drv8833`).

**The steps of a stepper.** `Stepper.turn` takes degrees, which people say and `Servo.set` takes; a count of steps means something only to who knows the motor's gears. A degree is no whole number of half steps, so a move alone cannot be exact: the value that `create` gives keeps what is left over, in whole parts of a half step, and no number of moves adds up an error. It keeps the half step too, since a move that began at another one would jerk the motor by up to half of its cycle. That is the state of the part, as a screen's value keeps what its glass is known to show, and not the program's: no pin can be asked for it. A process that starts again begins with a new value, and its first move may lose up to four half steps, a third of a degree.

*No coil keeps its current*, which would heat the motor and drain its supply. `turn` sets all four low before it returns. Where the process ends within a move, by a fault or because its app was ended, no code of the library runs, and what holds is the end policy of the four lines (section 13), which the example and the guide state as `end = "low"`. Without one the pins are released, and the chip's own resistors from each base to ground turn an open input off [F28]; that also holds while a board starts. What is left is firmware that fails within a move, as for any output.

*The pace.* One sheet of the motor gives over 600 half steps a second as the fastest that it starts at with nothing on its shaft, and a seller's page 500 [F28]; 2 thousandths of a second meet both, the second with nothing to spare, and a load on the shaft asks for less; the guide says how to slow a copy down. `Process.sleep` never ends early, so no other process makes a half step shorter, which could lose it; a longer one only leaves the motor waiting where it is, and the library does not catch up. On an RP2040 each of the two waits of a sleep was at most 26 millionths of a second late for a process alone, and 480 on average beside two busy apps, 2,242 at most (`records:measurements/2026-12-24-timers-on-boards.md@703d463`), so a turn of the shaft takes some 8.4 seconds alone and some 12 beside two such, by arithmetic.

*The gears.* The sheet says 1/64. Motors that were opened had teeth of 32 to 9, 22 to 11, 26 to 9 and 31 to 10, which are 63.684 to 1, and others 32 to 9, 22 to 11, 27 to 9 and 24 to 8, which are 64 to 1; a third sort is sold with 16 to 1 [F28]. The library has the first as two whole numbers. With the wrong one a turn is 2 degrees off, so the guide has a trial of ten turns and the change for a copy.

### How a library enters a program

**A library is a directory** that holds a source file of its name and, where it names other libraries, a project file of its name: `servo/servo.sml`, `mpu6050/mpu6050.sml` and `mpu6050/mpu6050.toml`. The build may make the source of one that ships from other files of its directory, as it makes the fonts of `spleen` (section 44). **The project file names it**, in one line before its tables:

```toml
libraries = ["servo"]
```

**A name is no path.** It is lower-case letters and digits and begins with a letter, with no `_`, so a library's name and its structure's go one to one: `servo` gives `Servo`. `spec/budget` states the form and the one bound, the libraries of one build; a source and a project file have the bounds that they have without libraries, and those hold the length of a name and of a list. A name that is written twice in one line counts once. No name can spell a separator or a parent, so no text of a project file names a file outside the two places below. That, and no more, is what the build promises of the file system ("Security").

**Two places, in one order: the project's directory, and the text inside the compiler.** For the name `servo` the build opens `servo/servo.sml` in the directory of the project file, and where no such file is there, takes the library of that name whose text is built into the compiler, as the Basis's is. So a released `smlmc` reads no file of its installation, and there is no place to state, no variable of the environment and no network. A file that is there and is not readable, not a regular file, a link that leads nowhere or too long is refused and never passed over; a directory `servo` of photos, without the source, is not looked at. A library comes whole from one place: the project's `servo/servo.toml` is read only beside the project's source, and its absence says that the library names no other.

**The project's library stands before the shipped one of its name**, also where only another library names it. That is how a person changes a library, by copying its directory from the release's archive into the project, and how a friend's is used; Arduino puts a person's own libraries before the bundled ones, and Python the script's directory before its standard library [F1] [F18]. It does not happen unseen: the source must declare the structure of its name and fit every use of it, so a project made inside the project is refused and not built, and the listing gives each library's place ("Alternatives considered").

**Each library is elaborated once, against the Basis and what its own file names**, as a basis file of MLton is, which the basis of whoever names it does not affect [F17]. A library sees the Basis, with the structures of the kinds, and the structure of each library in its own `libraries` line, and nothing else: not a library that the program or another library names, not the program's `Services`. Signatures belong to that environment: one that a library declares is seen by no other source. So what a library means follows from its own text, the libraries that it names and the kinds of the build, and not from what else a project names or in which order. The program sees the libraries of its own line in the same way, so one that names `robot` and calls `Motor.set` names `motor` too. A datatype of a library is one type for everybody who sees it, so two libraries that name `registers` share its errors. A name written twice is the library once, and a library that names itself through others is refused with the chain.

**A library gives the structure of its name, and nothing else of it is seen.** The library `servo` gives `Servo`, its name with the first letter a capital, and `mpu6050` gives `Mpu6050`: whoever has written the line knows what to type after it. Whatever else stands at the top of the source, a helper structure, a signature, a `fun`, reaches nobody, so nothing there needs a refusal and no two libraries can clash: the names of libraries are one each in a build, and their structures with them. Two refusals are left, each one lookup: a source that declares no structure of its name, which says so too where the directory looks like a program of its own, and a name whose structure the Basis, a kind or `Services` has. A program may still declare a structure of a library's name, as it may one of the Basis's (section 4); an entry that its project file names means what the name means at the end of the program. Where a structure is not bound and a library of its name is in one of the two places, the diagnostic says which line to add: `libraries = ["servo"]` before the tables, or the whole list with the name in it where the file has one. An entry of the project file whose structure is a library's says the same.

**A library's project file holds the key `libraries` and nothing else.** Another key or a table is refused with its place and with what to do: a process and a pin are declared in the program's project file.

**The line stands above every table.** The grammar of the file gives a line that follows a header to that header's table, so `libraries` written at the end of a file is a key of its last table, which is a beginner's likeliest mistake. The key is refused in every table, one in a value's braces included, with the words that say where it belongs: put this line above every table. They name no table, since a file may have several of one header, and the line above the second is still the first's. So no device of a program is called `libraries`.

**A source has a name that no host changes, and the compiler knows whose it is.** A library's file is `servo/servo.sml` in diagnostics, in the listing and in the image's debug locations, where it is a library's source as a file of the Basis is (section 17). Diagnostics and the listing add its place, a library of the project or one shipped with `smlmc`; the image does not, so a copy of a shipped library builds the same bytes, and no path of a host enters the image. Whose a source is, the program's, the Basis's or a library's, is never read off its path, so a program at `servo/servo.sml` is not taken for the library. An error in the program names the program's line, and where it shows a declaration of a library, that file and line. The build writes over no file that it read, a library's two files included.

**Unused code is never emitted.** The roots of an image are its entries (section 8), so a function, a value or a datatype of a library that no entry reaches has no instance: a program that names a library and uses nothing of it builds the image that it builds without the line, byte for byte. Its top-level values are evaluated at the build all the same, within the build's bound (section 8), so a library that is wrong can stop a build that does not use it.

**The evaluator** is given the same sources in the same order and environments, so every differential test covers a library's code as it covers the Basis's. **What ships** is the repository's `libraries/` directory, each library with its tests and, unless it is there for another library to stand on, its example: the compiler's build puts its sources into the compiler as it puts the Basis's, and the release's archive carries the source of each, a made one too, to be read and copied; a change to it there changes no build.

### The programs

Each program below is written in the language of section 4 with nothing added to it: with the sources of its libraries before it in one file, in the order above, it is typed, compiled and passed by the verifier ("Costs"). Each names the board whose pads its project file has. Five are here, each for a rule; the guide has these and the others, in the order of a beginner's path: one part, two parts, work that goes on apart.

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

(* Each time the servo goes a quarter of the way to the knob.  The reading of a knob that
   nobody turns goes up and down by a few degrees.  Int.quot drops what is left over, so
   a quarter of 3 degrees is 0: the servo stops where no reading is further away. *)
fun follow (knob, servo, last) =
  let val next = last + Int.quot (angle (Analog.read knob) - last, 4) in
    Servo.set (servo, next);
    Process.sleep (Time.fromMilliseconds 20);
    follow (knob, servo, next)
  end

fun main {knob : Analog.input, servo : Pwm.output} =
  follow (knob, servo, angle (Analog.read knob))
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

Both are a reading, an angle and a pause. Here the pins stand in the project file and are refused at load when another app has them, and the servo goes slack when the program ends. A servo whose travel has other limits than the library's is the library copied into the project, with two numbers changed; angles that one servo does not reach are words of the page on servos and not of the program.

**Why a quarter of the way.** Arduino's turns the servo to each reading, and under a program that did so a servo on a Pico W trembled all the time, since the reading of a knob at rest wandered by some 3 degrees (records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@6855942). The program here goes a quarter of the way at each look. A step is 0 for what is less than 4 degrees off, so the servo comes to rest where every reading is within 3 degrees: in the middle of a span of up to 6, and up to 3 degrees beside the knob. The knob's span was 3; the widest that was measured on that board, of a pad that its own pull-up holds, was 5.98, which leaves no margin (records:measurements/2026-12-31-what-one-analog-read-of-a-pico-may-be-off-by.md@79d0412). A rare reading beyond it moves the servo by one degree.

Two other ways were weighed. A mean of readings alone would still tremble between two angles. A least distance for a turn has to be as wide as the whole span, and turns the servo in steps of that size.

**A behavior with a state: a button that switches a lamp**, on the KB2040, with the button between pad D5 and ground.

```toml
libraries = ["button"]

[devices]
button = { at = "D5", pull = "up" }
lamp = "D7"
```

```sml
(* Each press of the button switches the lamp.  The button stands between its
   pad and ground. *)
fun run (button, lamp, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (button, lamp, state, lit)
  end

fun main {button : Pin.input, lamp : Pin.output} =
  run (button, lamp, Button.released, false)
```

`run` shows all that is remembered: the button's state beside whether the lamp is lit. A press switches the lamp once, however the contacts bounce and however long the button is held, and one shorter than two looks is missed. The pace of the looks is the program's own sleep, so a program that also reads a knob looks at its button in the same loop.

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

fun main {eye : Pin.input, left_forward : Pwm.output, left_back : Pwm.output,
          right_forward : Pwm.output, right_back : Pwm.output} =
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

Both say `forward` and `stop` and no number. gpiozero's two callbacks are our one line of `if`, with no thread behind it. Its four pin numbers are our four lines of the project file, which also say that the motors stop when the program ends or faults; a sensor that came off its wire reads as no motion. `robot` names `motor`, and the program names `robot` alone. The four pads go to the four inputs of a DRV8833 ("A motor that turns round").

**A part that can fail: a tilt sensor that colors a strip**, by the names of the KB2040. No part has been on that board's bus yet (plan L1.9).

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

fun main {imu : Mpu6050.sensor, strip : ColorLed.strip} =
  let
    (* Asks for the sensor once a second until it is there. *)
    fun find () =
      case Mpu6050.start imu of
        Ok started => follow started
      | Err _ =>
          ( Strip.fill (strip, Color.rgb (255, 0, 0))
          ; Process.sleep (Time.fromSeconds 1)
          ; find () )

    (* Colors the strip up to 50 times a second, and looks for the sensor again once a
       reading fails. *)
    and follow started =
      case Mpu6050.read started of
        Ok {x, y, z = _} =>
          ( Strip.fill (strip, Color.rgb (0, shade x, shade y))
          ; Process.sleep (Time.fromMilliseconds 20)
          ; follow started )
      | Err _ => find ()
  in
    find ()
  end
```

The program has two states and a function for each. It uses the checked reading, since it has a second duty: the strip has to say that the sensor is away. No reading is asked of a sensor that did not start: `read` takes what `start` gave, and handing it the device does not build; after a reading that failed the program lets that value go. A sensor that is unplugged shows as a red strip, and plugged in again it is started again. `Strip.fill` waits for a busy strip, cannot fail and needs no match.

**The library behind it**, `mpu6050`, is a short file that the guide shows whole. Its opaque signature gives a program the types `sensor` and `started`, the errors and what they mean, `g`, `start`, `read` and `acceleration`, and hides how a started one is made. The reply is parsed where the driver lends it, by a bit pattern, with no copy, and errors pass on by `val*`. Its project file is the one line `libraries = ["registers"]`: `registers`, on which every library of a part on I2C stands, as CircuitPython's stand on `adafruit_register` [F2], has `read` and `write` of numbered bytes, the three errors, and the waits of "A library is functions", written once. A sensor whose power was lost for a moment answers again, asleep, and its zeros are a reading that a falling sensor can give; so behind three zeros the library asks whether it is awake. Its registers, their values behind a reset, the scale and the identity are the maker's [F21]. It resets the part first, as CircuitPython's driver does [F2], so that no range, filter or axis at rest that an earlier program chose is left, whose readings would pass for right ones. The pause of a tenth of a second behind the reset is the maker's figure for a part on SPI; for I2C the map states none, and none for the first measurement of the accelerometer behind the waking, where the library takes the same.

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

The picture is computed when the program is built, and a row of another length, a row too many or too few or a character that is neither `0` nor `1` stops the build at the picture's line (section 4). **Time alone moves the scan**: `Grid.scan` lights a row for three thousandths of a second and then the next, whatever arrives. A picture that arrives waits for the first row of a later round, so no round shows parts of two pictures; the scan takes them in order while the rows are lit, and each round shows the last one that was taken before it. The scan looks at its deadline before it takes a message, never after its time is over, and the engine reads its clock between turns alone (section 11). So a row's time counts from the reading before its columns were set, each row lasts longer by the turns that the processes are in the midst of when that time is over, and a stream of pictures adds to that the turn in which some are taken and never holds a row. A screen that begins again after a fault is dark until the next `Grid.show`; here its class stops, as the project file leaves it. MakeCode's program is one call that shows an icon, and another that moves a text [F6]; the eighteen lines of the project file are what the process costs here, and they buy that it, its memory and the ten pads are read where the program's own are. Beside the micro:bit's radio, `main` states its heap too, until a board shares out what a program leaves unstated (tracker `microbit_default_memory`). Where the board shows the picture to flicker (tracker `microbit_leds`), the scan becomes a kind and `Grid.show` keeps its name.

**A text that moves.** `Grid.scroll` is a behavior over `show`, in the caller's process, and the screen's process knows nothing of it: each step is a picture, a message like any other. So a program that has other work beside a text gives the text a process, and one that shows no text has no byte of the font. A letter takes the columns that it needs and one dark one, so the LEDs show more of a word than five columns for each letter would. A step takes 150 thousandths of a second, which is the pace of MakeCode's `showString`, and a character that the font lacks is a gap there too [F6]. It is a gap and no fault, unlike a wrong character of `Grid.picture`: a picture is drawn by whoever writes the program, while a text can come from a phone. There is no function for one LED alone: the owner chose the text and nothing else on 27 December 2026.

**In the guide and not here**: a tune that plays while a servo follows a motion sensor, with the tune in a process of its own; a robot that turns at a wall, by `hcsr04`, whose `NONE` stops it, since a wire that came off gives the same; and, as an example that the guide names, the lamp over Bluetooth, which is `examples/color_lamp` with `Strip.fill` and without its watch of the strip, since `fill` waits: the last color that the phone writes is shown, also where it came while the strip was sending. The lamp that keeps its color without power is section 42's.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A call of a shipped library's function takes no message of its caller and reorders none, but for `Grid.light` | Only an entry is handed a mailbox (section 12); a shipped function is handed devices, and a function that it is handed runs under a loan, where nothing waits (section 5), or is the program's own code in the program's process, as the picture of `Strip.draw` is | A shipped function that takes a mailbox, or a function that may wait | Review of each signature; messages sent during a reading are received after it, in order |
| An exchange that was accepted is taken | The library asks until the driver gives the outcome, with no count of its own | A wait that gives up | A reply that comes late is taken, and the next exchange is accepted; a reading after an exchange of the program's own that nobody took ends |
| No refusal of a kind is dropped | Each is waited for, answered or made a fault | `ignore` of a kind's answer in a library | Review; a fake that refuses each call once, with the outcome that the rule names |
| A reading is asked only of a part that was started | Its argument has a type that `start` alone makes | A reading that takes the device | A program that hands it the device does not build |
| Every process, its memory and every pin of an app are in the program's project file | A library's project file holds `libraries` alone | A table or another key admitted there | The refusal of each |
| No text of a project file names a file outside the two places | The form of a name admits no separator and no parent | A looser form | Names that climb are refused, and a decoy beside the project is not opened |
| What a library means does not follow from what else a project names | It is elaborated against the Basis and the structures of its own line alone, and its signatures are its own | One environment, or one name space of signatures, for all libraries of a build | A library that uses a structure or a signature which only the program or another library names is refused, whatever stands before it |
| One library is elaborated once | The build keeps what it has elaborated, by name | One elaboration for each library that names it, which would make its datatypes twice | Two libraries that name `registers` chain their errors in one `let` of `val*` |
| Nothing of a library but the structure of its name is seen | The build binds that one structure for whoever names the library | A second name let out | A program that uses a library's helper structure, signature or loose function does not build; a library whose structure the Basis or a kind has is refused |
| A change of a motor's direction passes through states of its bridge alone | Each input carries its old wave or its new one, and the bridge that the library names makes a state of each combination [F19] | A bridge that shorts its supply while both inputs are high | The order of the two calls against the fake; the robot run on that bridge |
| A library that is not used costs no byte | The roots of an image are its entries (section 8) | A function or a value of a library made a root | The image with unused libraries is the image without them |
| The image is the same on every host, and with a library from either place | A source is named by its library, never by a path of the host or by its place | A host's path, or the place, in a debug location | Builds in two directories, and with a shipped library and its copy in the project, are compared |

## Interfaces

- **The project file** gains the key `libraries`. A library's project file is that key alone. The key, the form of a name and the bound on the libraries of one build are `spec/budget`'s.
- **`smlmc build`** reads the libraries that the project file leads it to, and gains no option. Its listing gains each library's name and place.
- **`smlm run`** and `smlm new` are unchanged: the compiler's diagnostics pass through the first, and the second's blink names no library.
- **A library's author** has the vocabulary above and the shape of a directory. The guide is three pages of `docs/language`: `programs-with-libraries.md`, a beginner's path from one part to work that goes on apart; `libraries.md`, the list of all that ship; and `writing-a-library.md`, which states the vocabulary and the shape of a directory and shows `mpu6050` and `registers` whole, with regions and replies that a driver lends last.
- **The Basis** keeps `Color` whole and gains nothing. **The six libraries of 0.1** have the functions of "The libraries of 0.1".
- **The libraries' sweep** is a program in the language that asks the PWM outputs and I2C devices for what the shipped libraries ask of them: on a host for every value of each range, against each port's arithmetic of waves, and at each board's checkpoint for the ends of each range. The libraries' own sources are the one place of those figures.

## Failure handling

- **A part that is unplugged, or answers wrongly**, is an `Err` of `Registers.error` from the call that met it. The program's match says what follows, and the process lives. A part that answers again is started again.
- **A bus that does not end an exchange** ends it by the driver's bound, and the library answers `Err Bus` once it has taken that outcome. The next call waits until the bus has let go.
- **A strip that is busy** is waited for: nothing is answered and nothing is lost.
- **A refusal that no shipped board gives, and a picture that is none**, are the fault `Unreachable` of the process that called, reported with the library's file and line (section 17). Its devices go to their ends, and section 12's policy for the process applies. For a value at the top of a program the same fault stops the build.
- **A fault in a process whose entry a library supplies** ends that process, and what follows is what the program's project file says for its class. A message sent to it between its end and its restart answers `Closed` (section 12), which the library's function passes on.
- **Refusals at the build**, each one line, and below it the line of a source that it is about, with the file, the line and what to write: a name that is no name; a library that neither place has, with the words that nothing is fetched; a source or a project file of a project's library that is there and cannot be read; a library that names itself through others, with the chain; a source that declares no structure of its name; a library whose structure the Basis, a kind or `Services` has; a structure that is not bound and is a library's, with the line to add; a key or table that a library's project file may not hold; more libraries than the bound; the key `libraries` inside a table, with the words that it stands above every table.

## Security

**What the name promises, and what it does not.** A project file may be somebody else's. Its `libraries` line is held to the form of a name and to the bounds before any file is opened, and the build composes each path from a place and a name, so no text of a project file names a file outside the two places. The build promises nothing more of the file system. It opens a project's library as the operating system resolves its two files, links included, exactly as it opens the program's own source, and that a file is a regular one says nothing of where it lies: whoever can write into the project's directory decides what the build reads, and is trusted as the author of the program is, as with the sources of every compiler. The shipped texts are the compiler's own and are read from no disk. A person who takes a directory from somebody takes its links with it.

**What a build does with what it reads.** It reads regular files of bounded size through the compiler's one reader, which tells a file that is not there from one that cannot be read; it writes over no file that it read, and no library chooses an output's path; and it starts no program but the compiler's own verifier. Top-level values of every library, used or not, are evaluated in the build's one run of the language's own evaluator, within its one bound of steps (section 8), which reaches no file, no clock and no device. The libraries of one build are bounded, as each source and project file is, each library is read once however many name it, and a chain that returns to its start is refused when it is found.

**What a library can do in a program.** It is code that the person chose to build, as their program is. A library from either place is elaborated as a program is, after the kinds and before the program's `Services`, and not as the Basis is, so it names no primitive; the image passes the same verifier. A library is no domain of protection inside a process: it has the devices that it is handed and the fuel and the heap of its caller, and may sleep, fault and start a process of a class that the program declared. What the shipped libraries refrain from is their authors' rule, which review keeps; the language protects at the process and at the app. A library asks for no device, no class and no restart: the image's requests are those of the program's project file, which the firmware's policy judges (section 13). So a library from elsewhere is read for what it does with what it is handed, and the project file for what that is.

**What a part or a person can send.** A reading that a part cannot have given, a picture that is none and a reply of another length have defined outcomes: an `Err` or a fault, never a number that passes for a reading. A library's text, name and place reach a diagnostic through the tool's escaping funnel, as a program's do. The lamp's characteristic is written by any phone nearby (section 31), and the guide says so with the example. With no download there is no source of code that the person did not put on their disk.

## Verification

Each passing case stands beside the seeded fault that shows the code under test ran.

- **The programs** of the guide build through their `libraries` lines and run against the kinds' fakes, in the evaluator and compiled, and each on the board it names at that board's checkpoint. The servo's pulse follows the analog fake's value, and the knob's servo is still while that wanders as a knob at rest does, the robot's four outputs the eye's level and the strip's colors a scripted exchange of the MPU6050; the rows and columns show the heart's bits in turn while the other process computes; the lamp switches once for each press of a recorded bounce on the pin fake; the tune's pitches come in order while a pressed button switches the light. Seeds, each failing its program's test and no other: the servo's width made a constant; the servo turned to each reading; the eye's level turned; the level of `Button.down` turned, so that the lamp switches at the release; a byte order of the reading swapped; a row's index held at zero; the tune played in the process that reads the buttons.
- **A part that fails and comes back.** The I2C fake refuses its address: the reading is `Err NoAnswer` and the strip turns red; it answers again: the sensor is started again and the colors follow. A part of another identity is `Err Unexpected` from `start`. Seed: the check of the identity removed; the strip shows colors of the wrong part.
- **An accepted exchange is taken.** A reply that the fake gives late, within the bus's bound, is the reading's value. An exchange that the bus gives up is `Err Bus`; the next reading waits while the bus is not yet quiet and then succeeds. Seed: a count on the wait; the late reply is left, and the next reading never starts.
- **A color is not lost.** The phone's fake writes a color while the strip's fake holds a frame on the wire, and nothing after: the strip shows that color. Seed: a `fill` that passes over a refused pixel; the color before stays.
- **Time alone moves the scan.** Under pictures sent as fast as the ring takes them, each row is lit for its time and a few turns more, and each round shows one picture. Seeds: the row advanced at each message, so that the rows' times shrink; messages taken for as long as there are any, so that a row stays lit; a picture taken in the midst of a round.
- **A press is one press.** The pure step, run by the evaluator over recorded looks, tells one press for a press that bounces and for a button that is held, none for a bounce at the release, and one at the second look for a button that is down from the first. Seed: the step made an edge of the level; the bounce tells three.
- **What a return means.** Right after each function of "The libraries of 0.1" the fake holds what its sentence says: the wave, the frame, and after `Tone.melody` silence, each note having lasted its length on the logical clock. Seed: the last note left sounding.
- **A motor that turns round.** A change of direction sets the input that goes low first, so that between the two calls the fake holds no wave; on a DRV8833 the robot drives forward and back in turn (plan L1.5). Seed: the two calls in the other order.
- **A refusal that ends the process.** A PWM fake that refuses a wave ends the calling process with `Unreachable` at the library's line, and its outputs go to their ends. Seed: the answer ignored; the process runs on.
- **Unused code.** A program with the lines of libraries it does not use builds the image of the program without them. Seed: a library's function made a root; the images differ.
- **The two places.** A project's `servo/servo.sml` stands in for the shipped library, also for one that only a library names, and the listing names its place; a directory of the name without the source leaves the shipped library in its place; a file of the project that cannot be read is refused, and a source of the project is never joined with the shipped line of its name. Seeds: the order of the places turned; a file that cannot be read taken for one that is not there.
- **Names.** A name with a separator, a parent, an upper-case letter, a `_` or no characters is refused, and so is a build of one library more than the bound, and a decoy beside the project is not opened. Seed: the form's check removed; the decoy is read. A link in the project's directory is followed, which a test states as the behavior.
- **Each library alone, and once.** A library that uses a structure of a library it does not name, or a signature that another library declares, is refused, whether or not the program names that library first. Two libraries that name a third share its datatype, and a chain that returns to its start is refused. Seeds: one environment, and one name space of signatures, for all, so that the build passes in one order and fails in the other; a library elaborated for each that names it, so that the `val*` over both is a type error.
- **One structure, and a library's project file.** A program that uses a helper structure or a loose function of a library does not build; a source without the structure of its name, as a project made inside the project is, and a library named as a structure of the Basis or of a kind are refused; a program that uses `Servo` without the line is told the line, and one that uses `Motor` beside `libraries = ["robot"]` the name to add; a table or another key in a library's project file is refused with what to write in the program's. Seeds: a library's whole top level let out; the project file's check removed, so that the image gains a request.
- **A library's rights.** A library from either place that names a primitive is refused, and an unused one whose top-level value sends or calls a device stops the build. Seed: the shipped texts elaborated in the Basis's environment.
- **Diagnostics and the same bytes.** A wrong argument to a library's function is reported at the program's line with the two types, as one to a function of the Basis is, a mistake inside a library under the library's name and place, and a program at the path of a library's name as the program. The image is the same from two directories, and with a shipped library or its copy in the project. Seeds: every source read under one name; a host's path in a debug location; whose a source is read off its path.
- **Waiting.** Messages sent to a process during `Registers.read` are received after it in the order sent; a ring that fills meanwhile answers `Full` to the sender and loses nothing that it accepted; two signals of one watch arrive as one. A reading after an exchange of the program's own that nobody took ends. Seeds: the wait written with `receiveBy` on the mailbox, so that the first message is gone; the outcome that was left behind not taken, so that the reading waits without end.
- **Pure functions with no device.** The servo's width, the tone's wave at 0 and at both ends of its range, the motion sensor's scaling at both signs and at a half, the button's step and the picture's bits are checked on stated examples by the evaluator. A person's own library does the same with no C: a program of top-level values that compare its pure functions with examples, where a wrong one stops the build at its line (section 4). Seed: one constant of each changed.
- **Costs**: the counting tests below.

## Costs

Figures of images are the sizes of the files that `smlmc build` writes on a host for the programs, each with its libraries before it in one file, by a compiler of commit `fad3f21d1`, each admitted by the verifier; none was run (record: tracker `library_survey_record_unfiled`). Figures of a listing are read from that build's listing and are no count of a run. Figures of memory are section 16's. What is neither is a target, which its counting test holds.

| What | Cost | Least it could be |
|---|---|---|
| A library that is named and not used | No byte of the image, nothing at run time. Built: the servo's program with five libraries more has the same 408 bytes of size; that the bytes are the same is the counting test's | The same |
| A call of a library on a kind of calls (a servo, a motor) | The kind's calls and the arithmetic between them; no allocation, no message, no process (target) | The same |
| A reading over I2C | One exchange; the reply parsed in the memory that the driver lends, with no copy; a closure of 8 or 12 bytes in a region of 32 for the bytes to send; no object in the heap but what the program keeps of the result, and for an acceleration one of 20 bytes, kept or not, and as many for a reply that is `Unexpected`; for `Mpu6050`, where all three axes are 0, one exchange more, which asks whether the sensor still wakes; for `Lsm303agr` 8 bytes more in the one exchange, for its settings; a sleep of a thousandth of a second for each look that finds no outcome yet, whose count on a board is unmeasured | The watch's message in the place of the sleeps, which needs the caller's mailbox |
| `Strip.fill`, `Strip.draw` | A call for the strip's length, one for each pixel and one for the frame, and for `draw` a call of the program's function for each pixel; no allocation by the library (target); a sleep of a thousandth for each look that finds the strip busy | The same |
| A command to a process | One message: encoded, copied into the ring and decoded once (section 12) | The same, for a process |
| The screen's process | 3,648 bytes of sizes: 64 of derived stack, 2,048 of stated heap, and by default 1,024 of scratch and a ring of 512. With the process's own records and the collector's maps for that heap (section 16) its block is 4,936 bytes, by the loader's arithmetic compiled for a Cortex-M4; the micro:bit's own figure is still to be read (tracker `microbit_leds`) | A class that states nothing takes up to 16,072 bytes, those records included (section 16) |
| `Grid.scroll` | One message and one sleep for each column, and five of each at the end that move the last one out; no allocation; 4 bytes in the image for each place from `!` to `Z`, 232 in all. The heart that ships is 2,112 bytes with its text and 1,408 without, by the compiler that ships with it | The same, without the dark places |
| The images | 408 bytes for the servo, by a compiler of `1010c7eb6`, 372 for the button, 680 for the robot, 2,812 for the tilt sensor with three libraries, by the compiler that ships with it, 1,052 for the heart without its text; in the guide, 776 for the lamp, 1,052 for the melody, 780 for the robot at a wall | |
| The build | Each named library is read and typed once in each build; nothing is kept between builds | A cache, where a build is reported slow |

**What a process's memory rules out.** A class that states nothing takes up to 16,072 bytes, and the micro:bit's firmware has an arena of 82 KiB in all (section 16). So a process for every part, or for each of eight buttons, is not a design that these boards hold. Hence the rules above: functions first; a process only for what must go on apart; and its memory stated in the project file, which brings a screen to under 4 KB of sizes. What has many small paces is asked in turn by one loop.

Counting tests: the image of the unused libraries; no allocation and no message in a call of `Servo.set`, of `Motor.set`, of `Tone.next` and of `Strip.fill` on a strip that is free; the objects in the heap and in a region of one `Registers.read`, one `Registers.write`, one `Mpu6050.read` and one `Lsm303agr.read` against the fake, where they succeed, where they fail and where the outcome comes late; one message for one `Grid.show`, and one for each column of a `Grid.scroll`; the image of a program that shows pictures alone, with two fonts; the sizes of the screen's class.

## Alternatives considered

- *A library's project file that brings processes and pins*, so that the heart's project file is one line. It would save seventeen lines in each project of the 25 LEDs and bring a class whose restart policy and memory a file other than the program's chooses, processes and pins that arrive because a library names a library, and the origin of each class and line in the listing and the diagnostics. Not taken for 0.1, by the owner's choice of 26 December 2026: an example that is copied gives the same first minute, and the reader of a project file sees all of it.
- *A project's library of a shipped name refused*, with both places. It would keep an unchanged `robot` from driving through a project's `motor` without a word. Not taken: a library's name is its structure's, so a changed copy would need a new name in every line that uses it, and a copy of `robot` besides; a release that ships a new library would stop every project that has one of its name; and whoever made the directory is who builds.
- *`smlm run` naming each library that stands in for a shipped one.* Not taken: a record in the file of places and its reader in C, to tell a person at every run of a directory that they made. The listing says it.
- *A library that gives every structure and signature of its top level.* Rejected: it needs loose names refused and a name declared twice in a build refused with both places, all against one silent shadowing, and no library of the plan has a second structure.
- *The shipped libraries as a directory that the compiler finds from its own place, or is told.* Rejected: a released `smlmc` reads no file beside itself, and this would be the first, with an installation that is moved or lacks a file, and an option.
- *A button's state kept by the library*, in a `ref` behind `start`. Rejected: what `pressed` answers would follow from how often it was asked, which no reader sees in the program.
- *A joystick whose middle is learned*, by a reading at the program's start or a `start` that answers it. Rejected: a stick that is held at the start would be off for the whole run, the program would have a value to keep, and a spring that does not bring the stick back to the same place each time leaves a band to choose even so. The band is 26 hundredths of the way to each side. The maker of one such stick allows it to rest 5 degrees off, of the 23 that it goes, which is 22, and single readings of a Pico W lay up to 3 more off, by the guide's page on voltages. The documents of a game controller for computers give its left stick 24 hundredths and its right 27 [F26]. What is left of the way is counted from 0, so a push begins slowly.
- *An option for an axis that is mounted the other way round, and a function for the four directions.* Not needed: a program subtracts the number in the place of adding it, or exchanges two pins in its project file, and a direction is one comparison.
- *An operation that changes two PWM outputs as one*, or a pause in `Motor.set`. Not needed for a bridge that makes a state of each combination of its inputs, and of no use for one that does not.
- *A process for every part*, a server that owns the device and answers requests. Rejected: 4 to 16 KB each; a mailbox has one type, so its answers would need the caller's type; and a device has one holder already.
- *Values that follow each other by themselves*, gpiozero's `source` [F4]. Rejected: a thread, here a process, for each pair.
- *Callbacks that a library keeps*, `when_pressed`. Rejected: a closure crosses no process, and inside one process something would have to own the mailbox and call them, which is a framework that every program would then run under.
- *A library's function that waits on its caller's mailbox for the device's message.* Rejected: it takes the caller's other messages, so every caller would hand it a function for them. `Grid.light` waits so for another process, for want of a device that it could ask.
- *A wait that only a device's signal or the clock ends and that looks at no mailbox*, beside `sleep`. Left out: a new step of the engine for what no program above is bad without. A measurement on a board decides it (tracker `device_wait_without_mailbox`).
- *A count of sleeps after which a library gives an exchange up.* Rejected: the outcome stays with the driver and the device is busy for every call after it, and a second bound beside the driver's is a second figure to get wrong.
- *Every refusal of a kind answered as a result*, a PWM output's too. Rejected: the first program would match, at every call, an error that no shipped board gives. *Dropped.* Rejected: a motor that was told to stop and did not. *`Strip.fill` that answers `Busy`.* Rejected: every program would write the same wait, or lose a color.
- *Readings as `real` in SI units*, as CircuitPython has them [F2]. Rejected: a Cortex-M0+ computes them in software, and the kinds answer integers already.
- *One error type for every part on every wire.* Rejected: what a program may do after a failure differs between a sensor that is read and a part that must not be told twice. *One for each library*, as Rust's driver crates have. Rejected for the parts read through registers: two readings would not pass their errors on in one `let`.
- *One environment for all libraries of a build, in the order written.* Rejected: a library would build or not by what stands before it, and a copy of it would be found incomplete in another project.
- *No line: the build finds a library by the structure that the program names.* Rejected: finding by a name in the source is Arduino's search with its two candidates [F1].
- *A path, an address or a version in the line; a registry.* Rejected for 0.1: no case above needs one, and each system that has them records a failure for them [F1] [F2] [F3].
- *The file system held to the two places*, with no link followed, as section 21 holds a program's files. Rejected: it would guard the person's files against the person's own directory, which no compiler does for its sources, by opens that the compiler's language does not offer.
- *A bare file beside the program as a second shape of a library.* Rejected: two shapes and two rules of search, to save one directory.
- *`Color.dim` and `Color.wheel` in the library `strip`*, or all of `Color` in a library. Not taken, by the owner's answer: one value would have two places to look, and the first rainbow would need a line ("The layers").
- *A framework as a fourth layer*, and *a library's process typed by the program's messages through a functor.* Neither is needed: a framework is a library that is handed functions, and the entry of one line that the program writes does today what a functor would (section 2).

## Risks and open questions

Decided by the owner on 26 December 2026: the one line `libraries = [...]` before the tables; every process and pin in the program's own project file; the words of the vocabulary; `Color` whole in the Basis; and what 0.1 holds: the mechanism; `servo`, `motor`, `robot`, `tone`, `button` and `strip`, which need nothing new; `registers` and `mpu6050` with the first I2C controller and a part that was checked; `grid` with the micro:bit, once its scan has been measured. After 0.1: the rest of the catalog's 25, a `settings` library with a store on flash, frameworks, and whatever fetches a library. The names of the three cases of `Registers.error` and of the functions in "The libraries of 0.1" stand as written; the owner was not asked them one by one.

Open, and not the owner's:

- Whether a process scans 25 LEDs without flicker, beside one that computes and under a stream of pictures, is unmeasured (tracker `microbit_leds`).
- The delay and the fuel of a reading that sleeps for its answer are unmeasured on a board (tracker `device_wait_without_mailbox`).
- A wait behind a bus that never lets go has no end until a driver bounds it (tracker `bus_that_never_reports`).
- What the LSM303AGR's library rests on is its sheet: the settings behind a loss of power, and that a number is right a fiftieth of a second behind the start. On a board its identity alone was read (tracker `microbit_i2c_first_run`).
- The MPU6050's start and its pauses are the maker's and the drivers' figures, and no part has run them (plan L1.9). The robot has not run on a DRV8833, and no other bridge's data sheet is read (plan L1.5, tracker `motor_bridges_beyond_the_drv8833`).
- On a file system that does not tell letter cases apart, a project's `Servo/Servo.sml` is found for the name `servo`, and on another it is not, so one project builds two images (tracker `library_name_letter_case_on_hosts`).
- A person's own library is tested on its part, by pure examples at the build, or against a kind's fake that a C test plays. A script of expected exchanges with their replies and failures, which `smlm` plays on a desk, is not designed (tracker `library_fake_scripts_for_users`).
- A second process of a library needs an entry and its own device lines in the program's file. Lines of devices beneath a `[[process]]` table would spare the entry (tracker `library_two_instances_with_devices`).
- The lamp keeps its color without power by the store of section 42, whose `Store.get`, `Store.set`, `Store.read` and `Store.write` are in the Basis. A library `settings` over them would add nothing that a case has shown (tracker `store_surface_words`).
