# 43 Timed pulses

## Decisions every reader needs

- **A timed line is a client of section 13's transaction unit, as a part on SPI is.** `Pulse.exchange` sends one pulse and asks for times back, and `Pulse.answer` takes what was recorded.
- **One exchange is one pulse out and one list of times in, from one start.** The pulse is a length in whole microseconds. The reply says how long the line's pad was low, then high, then low, in turn, from the moment at which the pulse began. That carries what a program starts and what ends by itself: an HC-SR04's trigger and echo, and the start and the forty bits of a DHT22 or a DHT11.
- **The chip keeps the times, never the program.** A block of the chip plays the pulse and records the pad, with no step of a program between two changes.
- **A turn lasts at most 65,535 µs at the pad, the longest that a time can state**, and ends sooner, where the recorder can count its times, when the reply has those asked for. The recorder counts, whatever the wire does. The longest pulse is 65,531 µs, since a recorder may play one 4 µs longer. So the kind has what SPI has: no deadline, no abort, the end policy `finish`, and one check for a turn that does not end.
- **A line's pad is pulled low or let go, never driven high, and listened to throughout.** A part with a trigger input names a second pad, which is driven high for the pulse. The project file states what is wired: the recorder `PULSES`, the pad `line`, and `trigger` where the part has one.
- **A line's room is 84 times of two bytes, reserved with the program that names the line.** A program without a line pays no byte of its arena.
- **A part is a library in the language.** A part that speaks unasked, as a remote control's receiver, and one that needs many pulses in one turn, as a DS18B20 on one wire, are other shapes, which this section does not carry.

## Context and requirements

Of the 175 parts that the libraries of CircuitPython, MicroPython, Espruino and Arduino serve, six speak in pulses that are timed in microseconds and one more on one wire, and they are in most beginners' kits (`records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a`, `parts/report.md`, parts 1 and 2). The owner's order of the kinds is I2C, SPI and then this one. It runs beside 0.1 and is no part of its promise.

**What the parts ask for**, each from its maker's document:

- *An HC-SR04* measures a distance by sound. Its trigger input takes a high pulse of at least 10 µs; its echo output is then high for as long as the sound took there and back, 58 µs for each centimeter, from 2 cm to 4 m. Its document suggests more than 60 ms between two measurements [U5]. That part runs from 5 V, and its echo needs a divider before a pad of 3.3 V; a later one runs from 3.3 V as well [U12] [U13], and at that supply needs none. No sheet states the echo's level or its current.
- *A DHT22* (AM2302) answers a temperature and a humidity on one line that rests high through a resistor. The board holds the line low for at least 1 ms and lets go. After 20 to 40 µs the sensor holds it low for 80 µs and high for 80 µs, and then sends 40 bits, each a low of 50 µs and a high of 26 to 28 µs for a 0 or of 70 µs for a 1. It wants more than two seconds between two readings [U6], and a second after its power comes on, or two by its later manual [U15]. That manual gives each time a least and a greatest: 75 to 85 µs for each half of the answer, 48 to 55 µs for a bit's low, 22 to 30 µs and 68 to 75 µs for the high of a 0 and of a 1, and 45 to 55 µs for the low behind the last bit.
- *A DHT11* answers in the same flow, in whole percents and whole degrees. Two early editions of its document differ on the start: no less than 18 ms in one, the DHT22's words in the other [U10]. The edition of 2017 gives each time a least and a greatest: 78 to 88 µs and 80 to 92 µs for the answer, 50 to 58 µs for a bit's low, 23 to 27 µs and 68 to 74 µs for its high, and 52 to 56 µs behind the last bit; and it puts the sign of a temperature below zero into the highest bit of the fourth byte [U16].

**A process cannot time them:** a step of a program takes some 2 µs at its shortest on the RP2040 (section 29, "What a call affords") and has no longest, so two calls of `Pin.set` make a pulse of 2 µs or of 20 ms.

The design is judged by section 13's case, someone who wires a part, writes its line in the project file and loads the app, with no C; by section 37's rule that a part is a library in the language; and by the three parts' sheets.

## Overview

### The surface

A person who wires a part writes its line in `[devices]` and one call of its library.

```toml
[devices]
sonar = { at = "PULSES", line = "GP14", trigger = "GP15" }
climate = { at = "PULSES", line = "GP17" }
```

```sml
(* Says how far away the nearest thing is, about twice a second. *)
fun run sonar =
  ( case Hcsr04.millimeters sonar of
      SOME distance => Log.line (Int.toString distance ^ " mm")
    | NONE => Log.line "nothing in range"
  ; Process.sleep (Time.fromMilliseconds 500)
  ; run sonar )

fun main {sonar : Hcsr04.sensor} = run sonar
```

```sml
(* The room's temperature and humidity, every five seconds. *)
fun run climate =
  ( Process.sleep (Time.fromSeconds 5)
  ; case Dht22.read climate of
      Ok {temperature, humidity} =>
        Log.line (Int.toString (Int.quot (temperature, 1000)) ^ " C, " ^ Int.toString (humidity div 1000) ^ " %")
    | Err Dht22.NoAnswer => Log.line "no sensor answers"
    | Err Dht22.Unexpected => Log.line "the reading did not check"
  ; run climate )

fun main {climate : Dht22.sensor} = run climate
```

A library is written over the kind's two operations. `Hcsr04` asks for a pulse of 10 µs and two times back, `Pulse.exchange (sonar, 10, 2)`, and then calls `Pulse.answer (sonar, distance)` with its pure function over the reply's bytes.

| Operation | Form (section 13) | What it does |
|---|---|---|
| `Pulse.exchange (line, pulse, count)` | call | Asks for a pulse of `pulse` microseconds and for `count` times back. `Ok` means accepted, never done |
| `Pulse.answer (line, read)` | take | Lends the reply, at most `count` times, to `read`, and takes the outcome whole |

| Case | What it says |
|---|---|
| `Pulse.Exchange.Busy` | The last exchange is not answered, not taken or not over at the pad, or the line is lent or being reset |
| `Pulse.Exchange.Range` | `pulse` is outside 0 to 65,531, or `count` outside 0 to 84. No pad moved |
| `Pulse.Answer.Empty` | There is no outcome to take |
| `Pulse.Answer.Lost` | The recorder could not keep the times of this turn, and gives none. The pulse was played |

A part that is absent, or that answers something else, is no case: the reply then has other times, or fewer. The exchange is a call, since a pulse and a count are two scalars, and starts a turn as `ColorLed.show` starts a frame (section 29).

### A pulse and a reply

**A time is two bytes, the low one first: a count of microseconds from 0 to 65,535.** The pulse is played on the trigger's pad where the line has one: the pad is high for the pulse and low at every other time. Else it is played on the line's own pad, which is pulled low for the pulse and let go at every other time. A pulse of 0 moves no pad.

**The reply** is the levels of the line's pad from the moment at which the pulse began: how long it was low, then high, then low, each stretch that ended within the turn being one time. In both wirings the pad is low at that moment, by the board's own pull or by an echo output at rest, so the first time is the board's pulse as the wire kept it, or the wait for an echo. A first time of 0 says that the pad was high, as an echo still under way is. A line that pulses its own pad records the pulse, since the recorder sees the wire and not who pulls it, and with nothing wired answers that and nothing more.

**What a part on the line's own wire does wrong is in the reply too, never an error.** A part that is missing gives the pulse alone, and so does one that begins behind the turn. One that begins late gives the stretches that ended within the turn. One that holds the wire low from some moment on gives nothing behind that, and one that holds it low for good gives a reply of no time, since the pulse then ends in no edge. `Lost` says only that the recorder failed.

**What a recorder owes** is the same on every board: a pulse is never shorter than asked and at most 4 µs longer; each time of a reply is right to within 4 µs; and every stretch of 10 µs or more is in the reply. A shorter one may be missing, its neighbors then counted as one. The three parts need less: their shortest stretch is 20 µs, and a DHT's two bits lie 42 µs apart. A recorder that could not keep these figures in a turn answers `Lost` and no times.

### How a turn ends

**The recording ends** at the first of two: the reply has `count` times, or 65,535 µs have passed since the pulse began. A recorder that cannot count while it records, as Nordic's, goes on to the second and leaves out of the reply what came behind the first; its turn is longer and its reply the same. The stretch that was under way is not in the reply, so every time fits its two bytes, and a reply may be shorter than was asked for. The turn ends when the recording has ended and the pulse is played to its end, which the longest pulse reaches within the same 65,535 µs.

**The end does not wait for the wire.** The recorder counts the time itself, and the times where it can. At the end the block is stopped and holds nothing, and what carries times to the room has carried its last, or has been ended and settled; only then does the recorder report. The most that it waits for is the chip's own transfer of what the block still holds. The unit may start the next line's turn inside that report, so all of this one is settled before it, with no transfer under way and no interrupt pending. The length reported is that of the times taken, never of those asked for. So a wire that changes without end and one that never changes both end at the bound, and nothing of one turn reaches the next. A reply is the same whenever the handler runs: what the block saw behind the turn's time is cut by that time, counted from the turn's start and never summed from the reply's rounded times.

**Every turn ends by its own report**, within the entry's **longest turn**: 65,535 µs, the end's own work, which the wire cannot raise, and the handler's longest wait, which under a kernel is the kernel's to bound (section 30). The entry states both. A handler that is kept from running delays the report and changes no reply. On an RP2350 with a panel the longest wait is the copy of a picture behind a `show`, by a handler of the same priority (section 34): 74 to 78 µs on the Arm cores and 180 µs on the RISC-V cores, with a report 0.16 ms behind the turn's time at the latest, where it is 0.10 ms without a panel (tracker `pulse_unmeasured`).

**So the transaction unit is used as it is built**, as SPI's driver uses it (section 38): an abort that does nothing, no timer, and no bound that a client could reach. Its storage too: the kind's driver writes the pulse's two bytes into the line's room and has the unit accept them, and the reply comes back into the same bytes, as on every bus. Nothing of the unit's rules, of `spec/ownership` or of its model changes.

**The end policy is `finish`, the kind's only one.** A reset finds an exchange at the pad, which runs to its report while the line answers `Busy`, or one that waits for its turn, which never starts. So a pulse is played whole or not at all, and a process that restarts waits at most one longest turn for its line. **A turn that does not end is a failure of the firmware**, by SPI's rule and with SPI's consequence, the reset of the board (section 38; section 28, "When the firmware fails"). Neither a part nor a program can bring it about.

### The line and its pads

| Key | What it states | Where it is left out |
|---|---|---|
| `at` | The recorder: the board's entry `PULSES`, which occupies no pad of its own | Refused, as for every device |
| `line` | The pad that is listened to, by its printed name, and that the pulse pulls low where the line has no trigger | Refused: every line has one |
| `trigger` | The pad that the pulse drives high instead, for a part with an input of its own | The pulse goes to `line` |

**`line` and `trigger` are parameters of section 13's type `pad`** ("A parameter that names a pad"). The load gives each pad one holder, the line, under whatever names the board prints for it: no process holds either as a pin, and no two lines share a pad. `line` is the kind's identity, as the select is on SPI. `trigger` may be left out, as a select may not, and the load then holds no pad for it.

**The line's pad is never driven high.** It is low or let go, with the pad's weak pull-up on, and its input stays on throughout. So no moment turns the line from sending to listening, and the board cannot short a part that pulls low. The pull is `up` for every line: a divider at an echo keeps both levels of its pad's input against it, with 8.2 kΩ or less to ground, as the RP2350's revision A2 needs (section 35), and a line with nothing wired reads high, which no library takes for an answer. The resistor to the supply that a DHT's sheet draws, some 5 kΩ [U10], is wired.

That revision's erratum E9 leaves the line's rest alone. Its leak, some 120 µA toward 2.2 V, needs a pad whose input is on, whose own output is off and whose level lies between low and high, and the pull-up takes the pad out of there [H71, D.5.1]. So a sensor that lets the wire float is read as high there too. A sensor's own output overcomes the resistor of 5 kΩ or so, and with it the leak; a weaker pull to ground, such as a resistor of 10 kΩ, can leave the wire between low and high, where it need not be read as low. A trigger's pad is driven at all times and its input is off, so the leak does not arise on it.

**A line's pad is one that its board lists both as an input and as an output.** The kind states the pull `up` and the end `release` for `line` and the end `low` for `trigger`, and the load admits a pad only where its entries admit them (section 13). The pull belongs to the binding, as an input's does (section 13, "An input pin"): it is on from the line's configuration, and the end of a holder, which finds the pad let go already, leaves it so for the next. The pad beside the Feather RP2040 DVI's red LED, which that LED holds at neither level, is no input and so no line.

### Several lines, and the room

A recorder is one unit with a place for each line, held as any devices are: by one process, by processes of one app through a `service` (section 12), or by several apps. The unit runs whole exchanges in turn, in the order of acceptance, so one holder makes another wait one turn for each place that it holds, in each round. Only the line whose turn it is, is listened to, and between two exchanges, which may lie any time apart, nothing is recorded: this kind serves a part whose whole answer follows one pulse.

**The room is 84 times, 168 bytes, in the line's place** with the unit's slot, reserved with the program that names the line (section 13, "A place's storage"): a DHT's reply, the longest that a part of this section answers. The recorder writes each time where the take lends it, so nothing is copied; a chip that samples the pad has its samples behind the room, in the same place; and what a recorder writes behind its holder's end is still that line's memory. The room's size is the kind's and the same on every board, so no line of a project file makes a library's request too large.

### The parts

Each is a library of section 37: functions over a `Pulse.line` that the caller holds, which wait by sleeping and drop no refusal. What each decides is a pure function from a reply's bytes, which a test runs with no device.

| Part | Pulse | Asked | The reply, and what decides |
|---|---|---|---|
| HC-SR04 [U5] | On the trigger, 10 µs, the sheet's least | 2 | The wait until the echo rose, and the echo. The distance is the echo's microseconds times 10 by 58, in millimeters, to the nearest. No distance: fewer than two times; a first time of 0; an echo outside the sheet's 2 cm to 4 m, 116 to 23,200 µs, by more than the recorder's 4 µs |
| DHT22 [U6] [U15] | On the line, 2,000 µs, within the "1 to 10 ms" of one sheet and the 0.8 to 20 ms of the later | 84 | The pulse; the sensor's wait, its low and its high; a low and a high for each of 40 bits. Every time is held to a window around the sheets' figures ("The windows"), and a high in neither bit's window is no reading. Sixteen bits of humidity and sixteen of temperature in tenths, the highest of these the sign, and eight that are the low eight bits of the sum of the other four bytes. A value outside the sheet's 0 to 100 % and −40 to 80 °C is no reading |
| DHT11 [U10] [U16] | On the line, 20,000 µs, between the 18 ms and the 30 ms that the edition of 2017 asks for | 84 | The DHT22's, with the whole percent in the first byte and the whole degrees in the third. The second byte is 0. The fourth is 0 in the early editions; the later one has the sign in its highest bit, and parts on sale send tenths of a degree in the others [U11]. So that bit is taken as the sign and 0 to 9 as tenths, and anything else is no reading. Nor is a temperature outside −20 to 60 °C, or less than 5 % or more than 100 %: a DHT22's first byte is 3 at most. So neither library reads the other sensor's reply |

**The windows.** The two sensors share the pulse, the flow and the 40 bits, and so one library, `dht`, which decodes a reply and on which `dht22` and `dht11` stand, as those of parts on I2C stand on `registers`. It takes each time from the least that any of the two sensors' sheets states to the greatest, and 10 µs beyond at both ends: 4 that the recorder may be off, and 6 for a wire whose edge is slow, as one with a weak resistor or a long lead. A 0 is 30 µs at the most in the sheets and so 34 in a reply, and a 1 is 68 µs at the least and so 64. The library takes 12 to 40 µs for a 0 and 58 to 85 µs for a 1, so each bit keeps 6 µs to the end of its window, and the 17 µs between the two are no bit. A bit that is not heard makes one stretch of its neighbors, longer than any window.

**What a call does.** `Hcsr04.millimeters` clears what an earlier exchange left, sleeps 60 ms, sends its pulse and returns when the answer is there, so the sheet's pause stands in front of every trigger, however often a program calls and whatever it sent before. `Dht22.read` and `Dht11.read` return after one exchange, and the plain readings that stand on them, such as `Dht22.celsius`, keep the sensor's two seconds in front of each and wait for a sensor that does not answer (section 45). Readings are whole numbers in section 37's units: millimeters, and thousandths of a degree Celsius and of a percent.

**What a library answers** (section 37, "It drops no refusal"). Before its own exchange a library takes and drops an outcome that an exchange of the program's own left, a reply or `Lost`, and sleeps while one is at the pad; its own it takes exactly once (section 37, "The driver ends every wait"). So `Busy` ends by sleeping. `Lost`, and a reply that is not whole or not within its windows, is `NONE` for a distance and `Unexpected` for a reading. A DHT's reply of the pulse alone is `NoAnswer`. `Range` ends the process at the library's line, since no board gives it.

**What each cannot do**, said on its page. No mark on an HC-SR04 tells a part for 5 V from one for 3.3 V, so its page has every part, a US-100 too [U14], wired to 3.3 V and none joined to 5 V, and a part that then finds nothing replaced. Its document does not say what the echo does when no sound returns, so the library promises `NONE` and no time by which it comes, beyond the turn's 65 ms; and a stray pulse of an echo's length is a distance. A DHT wants more than two seconds between two requests, a pace that is the program's, and gives no reading in the first one or two seconds of power, so the example sleeps before it reads. A reading is the measurement before the call [U10] [U15] [U16], so one that follows a long pause is old. Its last bit's high ends at a low that a part of the later manuals has [U15] [U16]: one without it gives 83 times and no reading (tracker `pulse_parts_unverified`).

### What a recorder supplies

The kind's driver is portable C over the unit, written once. It judges the two scalars whole, as signed numbers, before anything is written and before the unit is asked, so `Range` is told whatever the line is doing. A port adds its recorder, the unit's bus driver (section 13, "The driver's side"):

- **A configuration**, which lets a line's pad go with its pull, and drives a trigger low, before any turn. It is handed two pads for every line, the one that is listened to and the one that the pulse is played on. Where the line states no trigger both are the line's own, so the pad that was left out ends at the kind's driver, and no recorder meets a place in the board's table that is none.
- **A start** of the exchange whose turn has come: it plays the pulse and records the pad into the room from the same moment. Where the line pulses its own pad, the recorder first looks when the pad has fallen, so that no reply begins with a 0 of the fall's making.
- **An end for every start**, as "How a turn ends" says, reported once, from its handler, with the count of times or that the turn was lost. Never from inside the start, which the unit makes under its lock.
- **A bound on the processor's work in a turn that the wire cannot raise.** A recorder that takes an interrupt for each change stops listening at a count of them that its entry states, and answers `Lost`.
- **The age of the turn**, for the check; **quiet**, which is no turn at work, the handler returned, the block stopped and empty, every line let go and every trigger low, and which a port that gives its engine up in a turn reaches at that turn's end and no sooner, since until then the turn writes a room of that engine's memory; and **its figures** in the board's entry, the places and the longest of the end's work and of the handler's wait.

**The room is the recorder's from a start to its report**, for at most the times asked for, and the unit's and the program's otherwise. The end of a holder takes nothing back: the turn runs on into the same memory, which is still the line's, and its report gives the room up. So once the unit is quiet and the handler has returned, no recorder holds an address of a place, which is what the port's quiesce waits for.

**What the driver does not take from a recorder** is the length of a reply. It holds the count that is reported to the count that was asked for, and a greater one is `Lost`: behind the times of this turn can lie those of the line's last holder, and behind the room another app's memory, so no fault in the arithmetic of one recorder reaches either.

The kind's fake is the generated one (section 13, "Declarations"), which a test scripts and which knows no part's protocol.

### What records the changes on each chip

| Chip | What plays and records | What it takes of the chip | What it rests on |
|---|---|---|---|
| RP2040 | State machines of a programmable I/O block that nothing else uses, and one DMA channel that carries the times to the room [H16, 3, 2.5]. One interrupt, at the end | The second of the chip's two blocks, with its 32 places for instructions, two of its four state machines, and a third that never runs and hands pads over. One of 12 DMA channels, of which the color LEDs have two and SPI two | The datasheet, and a model of the block on a host, which executes the recorder's own program; and a Raspberry Pi Pico WH, on which an earlier form of the program, with the same turn and a longer start, kept this kind's figures (`records:measurements/2026-12-27-three-boards-on-the-laptop/pico-wh-suite.txt@71e9409`) (tracker `pulse_unmeasured`) |
| RP2350 | The same, by the same code | The third of its three blocks, since the panel of section 34 has the second [H71, 11, 12.6]. One of 16 DMA channels, two more being the panel's | With the RP2040's; and a Raspberry Pi Pico 2 and an Interstate 75 W beside its panel, each on both kinds of cores, which kept this kind's figures: a time 1.1 µs off at the most, a pulse 0.6 to 1.9 µs longer (tracker `pulse_unmeasured`) |
| ESP32-S3 | A sending and a receiving channel of the remote control peripheral [H60, 37] | | Read in the manual alone. A later target (section 33) |
| Nordic's nRF52833, nRF52840 and nRF54L15, under Zephyr | A PWM unit, which plays the pulse, and an SPI controller, whose data in samples the pad each 2 µs into RAM by its own DMA. Two interrupts, at the start and at the end | One of each block that nothing else uses, 4 KB of samples for each line, in the line's place, and on the two nRF52 a pad for the controller's clock that nothing is wired to | Measured on a micro:bit V2 and an nRF54L15-PDK, beside the radio too; the nRF52840 not yet (tracker `pulse_recorder_beside_a_radio`) |
| Alif's | Open | | Not read |

**The RP2040's recorder hands over an entry for each time that was asked for, in every turn.** One state machine plays the pulse. The other looks at the pad once in each microsecond of the turn and counts the looks; where the level has changed, it hands over the count. At the last look it hands over a mark for each time that did not come. So the DMA channel always ends by its own count: no transfer is broken off, and the chip's erratum about one that is, RP2040-E13, does not arise [H16, B.3.2]. The turn's time is the last look, so nothing behind it is ever recorded and the handler cuts nothing. The handler turns the counts into times by one pass of differences, in which no error adds up. Where the channel falls four entries behind, the listening machine stands still until it is served and the block keeps note of that; the turn then ends later by that wait and answers `Lost`.

**The color LEDs keep their block to themselves.** Their driver loads its program of ten instructions while no state machine of that block runs, and both of its generators use the block's interrupts (`runtime/ports/rp2/color_led.c`). A recorder in the same block would break the first and share the second, so it has a block of its own on both chips.

**On Nordic's chips the pad is sampled, and no change of it makes an interrupt.** The PWM unit has the line. It pulls it low for the pulse through the pad's open-drain drive and lets it go at every other time, since a unit that is still leaves its pad at the level of the pad's own output register [H87, 6.16.4], on the nRF54L15 with the unit's register for that level set alike [H26, 8.15.4]. A trigger is the same unit on the other pad. The controller's data in listens to the line. That two blocks have one pad rests on what the boards showed and not on the documents: these forbid two that *drive* it [H87, 6.23.3], and the nRF54L15's warns of two that are assigned to it at all [H26, 8.19.4]. A GPIOTE channel that watches, and a data in, take the pad from the program's own drive, as the documents say [H87, 6.9.3; H26, 8.9.3], and leave it to the PWM unit.

- *What it keeps.* A sample each 2 µs is wrong by 2 µs at the most for each time, and shows every stretch of 10 µs. The pulse is in steps of 2 µs, so it is at most some 1 µs longer than asked. The chip's crystal has to run for the turn, since its own oscillator may be off by 8 or 10 % [H87, 5.4.4.1; H26, 11.2.1]; the port's glue asks for it once, before the engine runs, as for the serial line. A crystal at the end of the 40 ppm that Bluetooth allows it adds up to 2.6 µs to a stretch of a whole turn, so such a board keeps the 4 µs for stretches up to 50 ms. The parts' longest is 23.2 ms.
- *Where the reply begins.* From its start to its first sample the controller takes some microseconds, more than a time may be wrong. So it starts first and the pulse 16 µs later, with interrupts masked between the two. The pulse then begins at one known sample or, where its edge falls between two, at the next. A line with its own pulse shows which of them, and the reply counts from the first that is low. A trigger's turn counts from the known one, a sample early at the most. On the two boards the first time of a trigger's turn was from 0.2 µs too short to 2.6 µs too long.
- *The turn lasts its whole time,* 65,535 µs, whatever was asked for: the transfer has a length, and the controller counts no changes. The reply is cut at the count all the same. From the exchange to its report 66.1 ms passed at the most on a micro:bit V2 and 65.9 ms on an nRF54L15-PDK, beside the radio too, and the boards' test fails above 66.5 ms. To stop there would take a timer that counts changes, and the micro:bit's firmware has none left.
- *The end's work* is one pass over the samples and at most 84 changes in them, whatever the wire did: 0.28 ms on the micro:bit V2 and 0.12 ms on the nRF54L15-PDK.
- *The samples lie in the line's place,* behind its room and in no copy, so a program that names no line pays nothing for them.
- *The turn begins and ends in the controller's handler.* The engine's thread asks for a turn and does nothing of it, so the 16 µs in which every interrupt waits are the handler's, and a turn that starts behind another starts by the same path.
- *The units, by board.* The micro:bit V2 gives PWM3 and SPIM2, the nRF52840 Dongle PWM3 and SPIM0, and the nRF54L15-PDK PWM22 and SPIM22: what each firmware has left beside its lights, its buses and its serial lines. On the Dongle the controller of 32 MHz, whose errata the others do not have, stays unused. An nRF52's turn does not end without a clock's pad, and the nRF54L15's does.
- *The clock's pad* is `P0.27` on both nRF52 boards. It has no net on the micro:bit's schematics [H80] and none on the Dongle's [H104], and it is none of the pads that the chips' documents keep to slow signals. The table states it as the recorder's, so no app can have it.
- *Which pads a line can have.* On the nRF52 the blocks reach every pad. On the nRF54L15 a block reaches only the port of its own power domain [H26, 8.8], which is P1 for these two; so the board's unit check refuses a line or a trigger elsewhere. It refuses a pad of a PWM channel too, on every board, since the channel's unit drives it. The runner says so at the project file's line.
- *The memory is the controller's until it is at rest.* The controller writes the samples whether or not the program is still there. A program that ends, is stopped or restarts in a turn leaves the unit busy, and the port is not quiet until the handler has turned both blocks off; before that no arena is given to anybody. A turn older than a second is a broken chip's: the firmware stops feeding its watchdog, whose reset ends the transfer, as for an SPI exchange (section 30). The Bangle.js 2's firmware, whose program lies in RAM that such a reset would lose, has no recorder.

**An interrupt for each change is no recorder beside the radio.** A GPIOTE channel can watch the pad while the PWM unit drives it, and a timer takes each time exactly. But a handler has to read it before the next change. On both boards, with changes 10 µs apart, a handler behind the radio's came too late in one turn of six or seven while the board advertised, and on the micro:bit in one of thirteen in a connection. In front of them it lost none of more than eleven million changes, and the radio lost nothing by it. That place is above everything that Zephyr masks, which section 30 gives no driver, and a wire that changes without end would hold the processor there.

### What it does not carry

Each waits for a part and a person who want it, with the least that would carry it as an untested idea (tracker `pulse_left_out`).

- **A part that speaks unasked,** as a remote control's receiver. A code of the NEC form lasts 67.5 ms and repeats in slots of 108 ms [U7] [U8], longer than a turn; it begins when a person presses a key, and a line is deaf between two turns and while another line has the recorder. It needs listening without end, with what was heard kept over several turns.
- **Many pulses in one turn,** as the slots of one wire, where a DS18B20 wants a pulse for every bit and answers within 15 µs of each [U9]. It needs a list of times out, finer figures than this kind owes, and an answer to when a 0 is sampled, which the sheet does not settle for a recorder of stretches.
- **Also:** a carrier, as a remote control's LED; a pad that is driven and rests low, as a 433 MHz sender's input; two pads listened to at once, as a PS/2 keyboard's; counting that never ends, as a knob's contacts; a pad that is driven high and then listened to, as a sonar's with one pin; and a room of another size.

## Invariants

| Invariant | Why it holds | What would break it | Checked by |
|---|---|---|---|
| A time is the chip's: no step of a program and no call of the engine lies between the pulse's two ends, or between a change and its record | The block plays the pulse and records into the room, from one start | A handler that reads a clock when it runs | Each recorder's model, with its handler delayed at every point; on the board, the kind's figures with every other user at work |
| A line's pad is never driven high | The recorder's only acts on it are low and let go: the block holds the pad's level low from the configuration on, and the pulse moves the direction alone | A pulse played through a pin's ordinary set, or a level left high behind a pad that is let go | The model's pad records every drive, on a wire that the part pulls low too; on the board, what the chip says that it drives the pad to, read throughout a turn |
| Every turn ends by its own report, within the entry's longest turn, whatever the part, the wire and the programs do | The recorder counts the times and the time, and its end waits for no change of the wire | An end that waits for a change, or for a transfer whose word never comes | A wire that never changes and one that changes without end, faster than the block's queue is emptied |
| A reply holds only times of its own turn, at most `count`, and the recorder writes nowhere else | The end stops and empties the block and settles its transfer before the report, inside which the next turn may start, and the take lends the count that the report states, which the driver holds to `count` | A block left running, or a transfer under way, at the report; a reply bounded by the room and not by `count` | Guard words on both sides of a room; after a wire of more changes than were asked for, the next turn, of another app's line |
| The pulse of an accepted exchange is played whole or not at all, while the chip works | `finish`: the driver ignores the abort, and what waits at its line's reset never starts | An abort that cuts a pulse; a waiting exchange started after the reset | A reset at every time of a turn and before its turn |

Section 13's invariants hold for this kind as for I2C and SPI.

## Interfaces

The kind is one declaration, `basis/kinds/pulse.toml` (section 13, "Declarations"): the structure `Pulse`, the kind `line`, the two operations with the cases of "The surface", the parameters `line` (a pad that is read with the pull `up` and kept at the end `release`, and the identity) and `trigger` (a pad kept at `low`, which may be left out), the end policy `finish`, and no setting. The type `pad`, its form in a request and the rules of its load are section 13's, where a pad that may be left out and a pad that its driver reads are stated for every kind; their facts are in `spec/image` and `spec/budget`. The board's table lists the entry `PULSES` with its figures. Nothing is added to `spec/isa` or `include/smlmicro.h`.

## Failure handling

An app is refused at load, as section 13 says: when the board has no entry `PULSES`; when it has no pin of a pad's name, the app may not name it, as an output and for `line` as an input too, or its entries do not admit the pull or the end that the kind states; when a pad is in use, or `line` and `trigger` name one pad; when the recorder has no place left. `smlmc build` refuses a line without `line`. A turn that does not end has no answer: it ends in the reset of the board.

## Security

A request's pads are untrusted input, as their names are (section 10): held to the grammar and the bound of a name before any lookup, and compared, never followed. A request names a recorder and pads only among the entries that policy lets its app name (section 13): for `line` both of the pad's entries, as an output and as an input, so an app that may not read a pad as a pin cannot listen to it as a line.

**The wire is untrusted input too.** Whatever a part or a loose wire does at the pad, an exchange gives at most `count` times in its own line's room, ends within the longest turn, costs the processor no more than the recorder's bound, and leaves nothing that the next turn could read ("How a turn ends"). A library reads a reply by patterns over its bytes, which the language bounds (section 7).

An admitted app can pull its own line low and raise its own trigger, for at most 65,535 µs at a time, as often as its fuel allows, and take the recorder for one turn of each place that it holds in each round. It cannot drive a line high, reach another line's pad or reply, see an earlier holder's times, keep the recorder, or make a turn that does not end, so it cannot bring about the reset of the board. The kind promises no secrecy of timing between holders.

## Verification

Each case is paired with a seeded fault that it must catch.

- **`finish` over the unit as it is built:** section 38's first case with this kind's driver over a scripted recorder: a reset at every time of a turn and while an exchange waits. Seeded: an abort that ends the pulse; the waiting exchange started.
- **The cases of the kind**, on two lines of one recorder, over the unit and over the generated fake, with a wire that the test plays: a line that answers its own pulse; a reply that ends at `count` and one at 65,535 µs, each without the stretch under way; a reply that is whole while the pulse still plays; a pad that is high at the start; a pulse of 65,531 µs and a count of 84; a pulse and a count of 0, and each just outside the kind's; a line with a trigger; a report of more times than were asked for, over a room that a last holder filled. Seeded: the stretch under way reported; the turn's time counted from the pulse's end; a count of 85, and a pulse of 65,532 µs, passed on to the unit; a turn that goes on behind a whole reply; the trigger's level recorded; the count asked for reported as the reply's length; the reported count trusted.
- **A wire that the end does not wait for**, over each recorder's model: one that never changes; one that changes faster than the block's queue is emptied; changes just before and just behind the turn's time, with the handler delayed; a transfer under way at the end; then a turn of another app's line, started inside the report, whose reply has no time of the first. Seeded: the block left running at the report; the queue not emptied, or, where the block hands over a mark for each time that did not come, the marks left out; the cut made by the sum of the times, or behind the turn's time; the report made before the transfer has ended; a reply handed on though the queue was full.
- **The pads, at load**, each case one change to an admitted selection: a pad that the board lacks; one that it lists as an output and not as an input; one whose entry as an input the app may not name; one whose entries do not admit the pull or the end; `line` and `trigger` on one pad, under its two names too; a line without a trigger, which holds one pad. Seeded: a pad left out taken for the first entry's; pads compared by their names; a line admitted by its output's entry alone; the input's entry found among all of the board's.
- **The parts**, each library's pure function against replies made from its sheet's least, usual and greatest times and the sheet's own example (the DHT22's 65.2 %, 35.1 °C and 10.1 °C below zero [U6]; the DHT11's 33 % and 26 °C [U10]), both edges of each window and the lengths between a 0 and a 1; both ends of an echo's range and a step beyond each; a first time of 0; a reply of every length short of the whole; forty highs too short for any bit, whose bytes of 0 have a sum that checks; and replies whose sum checks and that are no reading: each sensor's example read by the other's library, a DHT11's second byte that is not 0 and ten tenths in its fourth, a value a step outside each range. Seeded: a threshold on the wrong side of a sheet's figure; the sum, the sign, the range's near end, the windows, the fractions and the ranges, each unchecked. Then the programs of "The surface" against the fake, in the evaluator and compiled, where two calls of `Hcsr04.millimeters` send pulses no less than 60 ms apart, and each library is called after an exchange of the program's own that nobody took, a reply and `Lost`. Seeded: the sleep dropped; the outcome that was left not taken, so that the call waits without end.
- **Each recorder**, on a host over a model of its block and of a wire that two sides pull low, held to the cases above; and on its board, unattended, under the board's whole load: a line with nothing wired, which answers its own pulse within the kind's figures; a DHT's answer, by the pad itself and by a second pad at the other end of a wire, with the low behind its last bit and without; a wire that is held low for good; stretches of 10 µs for a whole reply; a turn of 65 ms. Seeded: a recorder a step too coarse; a pulse a step too short; a line's own pad driven high; a turn that never reports, which is reset.

## Costs

| Path | Work | Least possible |
|---|---|---|
| An exchange accepted, an answer taken, the end of a holder | Section 13's for a call, a take and a reset. Two bytes are written for the pulse, and the reply is read where the recorder wrote it | The same |
| A turn at the pad | One interrupt whatever the lengths, on Nordic's chips a second that starts the turn, and at most one pass: over the times recorded, where the block counts otherwise than in microseconds or cannot stop at the turn's time, or over the samples of a turn, where the block takes those | One interrupt and no pass |
| A line named in a project file | One place: the unit's slot, the trigger's pad and 168 bytes, 232 bytes in all on a chip of 32 bits, from the program's memory. On Nordic's chips 4 KB of samples more | The bytes of the part's longest reply, which a key of the line could state (tracker `pulse_left_out`) |
| A program that names no line | No byte of its arena. Of the firmware's own memory: the driver's code where a chip runs it from RAM, the recorder's state, and a ready flag for each place | The code alone |

**The counting tests**, in the gate, fail above these figures. Over the unit and a scripted recorder, the recorder is handed the room's own address, and the kind's driver and the unit move no byte of a reply. Seeded: a reply copied before it is lent. Over each recorder's model: one interrupt for an exchange, and two on Nordic's chips. Seeded: an interrupt for each filling of the block's queue. Section 13's counting test holds an image that names no line to no byte for the kind.

## Alternatives considered

- *A list of times out, as well as in,* so that one exchange holds the slots of one wire. Not taken for parts that send one pulse: a list needs a fill, a judgment of its sum before a pad moves, a room divided between what goes out and what comes back, which the unit's storage does not have, and a first time of 0 for a list that begins low.
- *A recorder for every line, which listens until its program ends,* as CircuitPython's `PulseIn` does [U1]. Rejected for parts that are asked: a block or a handler for each line, which the load must share out, an abort at a holder's end, and interrupts without end on a chip that takes one for each change.
- *Two kinds, one with a trigger and one without,* so that no pad is left out. Rejected: two declarations, each operation twice and two types in a library's signatures, against one rule of section 13.
- *The trigger as a pin of the program's,* set and cleared around a listening. Rejected: its pulse has no longest, where the sheet names 10 µs, and the listening may be over before the program's next step.
- *Every pad its own entry,* so that a line reads `sensor = "GP15"`. Rejected: a ready flag for each listed pad in every firmware, and no count of places to bound a wait. The price is `at = "PULSES"` in each line.
- *A pull-down on a line with a trigger,* so that an absent sonar reads as silence. Rejected: a pull that depends on the wiring, which the RP2350's revision A2 cannot hold (section 35).
- *Times to 2 µs and stretches from 4 µs,* as one wire's slots need. Not owed: the three parts need a fifth of it.

## Risks and open questions

**The names of "The surface" are decided** (section 20; tracker `pulse_names` has those that were weighed). Shown to the owner and agreed: the project file's line `sonar = { at = "PULSES", line = "GP14", trigger = "GP15" }`, and beside it `Hcsr04.millimeters`, `Dht22.read` and `Dht11.read`. Not shown one by one: `Pulse.line`, `Pulse.exchange`, `Pulse.answer` and the four cases, which stand because they follow the words that the owner accepted for I2C and SPI; and the library `dht`, which no program names.

**Open:**

- **The RP2040's recorder is not measured beside SPI** (tracker `pulse_unmeasured`), nor is its quiet on a board. Its program takes 22 of its block's 32 places.
- **Nordic's recorder is not measured everywhere** (tracker `pulse_recorder_beside_a_radio`): on the nRF52840, on the nRF54L15 in a connection, beside an SPI bus or a serial line at work, and with a real sensor on any of them.
- **Three facts rest on less than a maker's own sheet** (tracker `pulse_parts_unverified`): an HC-SR04's echo when no sound returns, the tenths in a DHT11's fourth byte, and which edition's start and range a DHT11 on sale keeps. No real sensor has answered either library.
