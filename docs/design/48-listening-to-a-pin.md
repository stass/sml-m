# 48 Listening to a pin

## Decisions every reader needs

- **One addition carries a knob and a remote control's receiver: the board looks at their pads at a fixed pace, 8,000 times a second, while any of them moves.** One handler of the port does it for every such part. It takes a timer and an input pin's interrupt, and no block of the chip.
- **The pace bounds the work, whatever the wires do.** A wire that changes a million times a second costs the board what one slow turn of a knob costs it. While every part rests there are no looks, and a program that waits for a message uses no time.
- **What is kept differs, so the kinds are two.** A knob needs a count, which needs no more room the longer nobody reads it. A receiver needs times, in whole codes. `Pulse.counter` keeps the one and `Pulse.listener` the other, over the same looks.
- **A knob loses no click at hand speed while its program does something else**, since the count is the board's. Turned faster than the looks can follow, it counts too few clicks, and the next stop puts it in step for what follows.
- **One wire needs a kind of its own and no new hardware.** `OneWire.device` is a bus as I2C is: bytes out, bytes back. Its turn runs on the recorder of section 43, in turn with a sonar's and a DHT's.
- **All of them say `at = "PULSES"`** in the project file, the word that a sonar's line has.
- **The parts are libraries in the language**, each device named by its library's type: `Knob.encoder`, `Remote.receiver`, `Ds18b20.sensor`. None has a `create`.

## Context and requirements

Section 43's kind sends one pulse and records what follows it for at most 65,535 µs. Three common parts do not fit it (tracker `pulse_left_out`). This section runs beside 0.1 and is no part of its promise.

- *A rotary encoder*, a knob that turns without end, joins two contacts to ground, one a quarter of a step behind the other, so that the order of their changes tells the direction. Bourns' PEC11R makes 12, 18 or 24 cycles in a turn, with 12, 18, 24 or no detents, may be turned at 60 turns a minute, and bounces for at most 2 ms at 15 turns a minute, both with the filter of resistors that its sheet suggests [L1]. What it does without one, as people wire it, is not stated. With 24 cycles a turn has 96 changes: one each 10 ms at the part's greatest speed, and one each 2 ms at five turns a second, faster than its sheet allows and about what a flick of the fingers makes (an estimate).
- *An infrared receiver* takes the carrier away and pulls its output low while it hears one. A key of a remote that speaks the NEC form sends a low of 9 ms, a high of 4.5 ms and 32 bits, each a low of 0.56 ms and a distance to the next low of 1.125 ms for a 0 and 2.25 ms for a 1, 67.5 ms in all; a held key sends a short repeat in each further slot of 108 ms, and in one version of the form the whole code again [U7]. The receiver begins a low 7 to 13 periods of the carrier late, so between 0.18 and 0.34 ms at 38 kHz, and makes it up to 5 periods, 0.13 ms, longer or shorter than what was sent [U8]. So the shortest high of a code can be 0.28 ms.
- *A DS18B20* is a thermometer on one wire, sold in a steel sleeve for water. The board resets it with a low of at least 480 µs, and it answers with a low of 60 to 240 µs. Each bit then has a slot of 60 to 120 µs that the board begins: a low of 1 to 15 µs writes a 1, one of 60 to 120 µs a 0, and in a read slot the sensor's bit is valid until 15 µs after the board's fall. A measurement of 12 bits takes up to 750 ms [U9].

**The requirements** are the owner's: a program as plain as those of section 45; no turn of a knob lost at hand speed while the program works; bounded memory and a bound on interrupts, so that a noisy or hostile wire starves nobody; memory for a program that names the part and for no other; every chip family, or a plain word where not; and one general addition rather than three.

## Overview

### The programs

```toml
libraries = ["knob", "led"]

[devices]
knob = { at = "PULSES", a = "GP10", b = "GP11" }
light = "GP15"
```

```sml
(* The knob sets how bright the light is, five percent for each click. *)
fun dim (knob, light, level) =
  ( Led.set (light, level)
  ; dim (knob, light, Int.max (0, Int.min (100, level + 5 * Knob.turn knob))) )

fun main {knob : Knob.encoder, light : Pwm.output} = dim (knob, light, 50)
```

```toml
libraries = ["remote"]

[devices]
remote = { at = "PULSES", line = "GP16" }
lamp = "GP15"
```

```sml
(* One key of the remote switches the lamp. *)
fun run (remote, lamp, on) =
  ( Pin.set (lamp, on)
  ; run (remote, lamp, if Remote.key remote = 69 then not on else on) )

fun main {remote : Remote.receiver, lamp : Pin.output} = run (remote, lamp, false)
```

```toml
libraries = ["ds18b20"]

[devices]
water = { at = "PULSES", line = "GP17" }
```

```sml
(* Says how warm the aquarium is, every ten seconds. *)
fun run water =
  ( Log.line (Int.toString (Ds18b20.celsius water) ^ " C")
  ; Process.sleep (Time.fromSeconds 10)
  ; run water )

fun main {water : Ds18b20.sensor} = run water
```

A person learns a remote's numbers from `Log.line (Int.toString (Remote.key remote))` in a loop, which is the first program of its page.

### The looks

**A look reads the level of every pad that is listened to and compares it with the last.** The unit of the looks is portable C, one for a board. A look comes 125 µs after the last, and later by the time that the handler had to wait. A board states the distance in its clock's own steps, never less than 120 µs of them. The distance and the most pads that are listened to are stated once, for every board.

**Looks begin at a change and end at a rest.** While every pad rests, the unit asks the port for one report of each pad at the level that it does not have, which is what an input's driver asks for (section 13, "An input pin"). The first report takes the asking for all pads back and starts the looks. When no pad has changed for 20 ms, the unit asks again and stops them. **A report is of a level and never of an edge alone**, which makes this safe: a pad that changed between the last look and the asking has the level already and is reported at once. A port whose chip interrupts at a level needs nothing more. One that asks for a latched edge, as the RP2040's does, looks at the pad behind the asking, and the asking itself may then make the report.

**An interrupt that is taken ends the asking, whether or not its level is still there.** A handler can be entered for a pulse that is gone and find every pad as it was. That entry starts the looks, and the 20 ms, as any other does. Without this rule a wire of short pulses makes one entry after another, and nothing bounds them.

**A time is the clock's, never a count of looks.** A handler that came late reads the clock, so its lateness moves one edge and adds up nowhere. A change is dated at the look that found it, so a stretch between two changes is wrong by at most one distance between looks. A level that lasts longer than that distance is always seen. The first change behind a rest is dated by its interrupt, whose entry reads the pads once itself. The clock is read under the unit's lock, so no time is older than one that is kept.

**A part has a rest of its own,** no longer than the 20 ms, and the unit tells the part once when its pads have stood that long behind a change, whatever the pads of others do. It tells the rest before the change that ends it, also where one look finds both, and a part that was added at rest hears of its first rest then. So neither kind reads a clock or counts looks: each is a pure function of the levels before and after and of how long those before stood.

**The bound.** The board makes at most 8,340 looks by its timer in a second and enters the handler of the pads at most 50 times for each pad that listens, since only a rest of 20 ms asks for the next, and once more for each holder that comes. Entries are counted, not changes. A look reads at most 12 pads, those of four counters and four listeners, and writes at most one time for each listener. Neither the wires nor the programs raise that. It is a part of the load that section 16 calls U, which each chip's section states.

### A counter

`Pulse.counter` has two pads and one operation.

| Operation | Form | What it does |
|---|---|---|
| `Pulse.count counter` | call | The clicks since the last count, positive from `a` to `b`, and none left behind. It cannot fail |

**A click is a number of changes**, the parameter `changes`: 4, the default, for a part with a detent for each cycle, as most knobs have, and 2 for one with two detents in a cycle, as the PEC11R with 12 cycles and 24 detents [L1]. One with a detent for each second cycle, 24 cycles and 12 detents, is not carried: it gives two clicks for each detent.

**What a look decides** is a pure function of the two levels before and after. One contact that changed is a step forward or back. None is nothing. Both at once is a step that a look missed, whose direction nobody knows, and counts nothing.

**A bounce cancels itself.** A contact that opens and closes while the other rests makes one step forward and one back, however many of them a look sees. So no rest time is stated and none is waited for. That holds while the other contact rests; how much of a fast turn is left of it without the sheet's filter is to be measured.

**A click counts when a whole one has passed since the last,** in either direction, so a knob that trembles at the edge of a click does not count to and fro. A count takes whole clicks alone; the changes toward the next stay with the knob, and the next count finds that click when it is done. **A rest puts a knob of four changes in step:** when both its contacts have been open for 20 ms, which is where such a knob's detents are, what is left of a click is dropped. The rest is the knob's own, whatever other pads do. So a missed step costs at most one click and never makes the later ones come between two detents, and the kind invents no click that it did not see. A knob of two changes needs no such rule, since a missed step is a whole click of it.

**When it is turned too fast.** Two changes within one distance between looks are a missed step. With clean contacts and a handler that is on time that needs 8,000 changes in a second, 2,000 clicks, where a hard flick of a 24-click knob makes some 120. Contacts that still bounce when the other changes come first, so how fast a real knob may be turned is measured and not promised (tracker `listening_unmeasured`). Beyond it the count is too small, and where three changes fall between two looks it can go the wrong way. The clicks that wait for a count stay at 32,767 either way rather than wrap, so a program's product of a count and a small number does not overflow.

**Its watch** is told when clicks begin to wait for a count, and follows section 13's rule in everything else.

### A listener

`Pulse.listener` has one pad, `line`, held high by the weak resistor, and one operation.

| Operation | Form | What it does |
|---|---|---|
| `Pulse.heard (listener, read)` | take | Lends one frame to `read` and takes it whole. `Empty`: none is there. `Lost`: frames came here that were not kept |

**A frame is what the line did between two rests.** A rest is 12.75 ms without a change, longer than any stretch within a NEC code and shorter than the pause between two codes. A frame ends when that has passed, so a program can hear of a key some 13 ms after its last pulse and need not wait for the next.

**The frame's bytes.** Each is how long a level lasted, in steps of 50 µs, beginning with the level that ended the rest, a low for every receiver. The stretch that the rest ended is not in it. So a NEC code is 67 bytes. **A rest that has passed comes before a change:** a look that finds the pad changed and the 12.75 ms over ends the frame first and gives the change to the next one. So no time is longer than a byte holds.

**Room for four frames of 100 times lies in the listener's place.** A key that is held for some 400 ms while its program is kept away leaves its code, with the repeats behind it. A frame that finds no room when it begins, or that is longer, is dropped whole, also where room comes free before it ends. **One `Lost` stands for each run of dropped frames, in its place among those that were kept**, so what waits is bounded as the frames are. A wire that changes without end fills no memory and makes no frame. The frames that were kept first stay: a program that comes back meets the keys in the order in which they were pressed.

**`Lost` is needed and not a courtesy.** A repeat has no number of its own, so one behind a lost code would be taken for a repeat of the key before it.

**What a listener is for.** Its times are right to one distance between looks, so it hears stretches of 0.28 ms and more, and tells apart what differs by half a millisecond. A DHT's bits are not, nor is one wire, nor a 433 MHz receiver's shorter codes. The page of the kind says so.

### One wire

`OneWire.device` is a client of section 13's transaction unit, as a part on I2C is, with I2C's words.

| Operation | Form | What it does |
|---|---|---|
| `OneWire.exchange (device, count, write)` | fill | A reset, the bytes that `write` puts, then `count` bytes read. `Ok` means accepted. `Busy`; `TooLarge`: `count` is below 0 or above 16. `write` has room for 16 bytes less `count`, and more than that is the writer's own refusal |
| `OneWire.answer (device, read)` | take | Lends the bytes read. `Empty`; `NoAnswer`: nothing answered the reset; `Lost`: the board could not keep the times of this turn |

**A turn is one list of lows, played and heard by the recorder** of section 43. The board pulls the line low or lets it go and never drives it high. Each slot takes 75 µs: a low of 65 µs for a 0, and one of 2 to 6 µs for a 1 and for each bit that is read. **A bit is what the line is 10 to 14 µs behind the board's fall**, which is where the sheet lets a board look. So nothing rests on how a sensor's 0 looks as a stretch, which the sheet leaves open and which kept one wire out of section 43. A reset is a low of 500 to 600 µs and as long a rest. **A sensor has answered if the line is low 70 µs behind the board's letting go and high again at the end of the rest.** By the sheet a sensor begins 15 to 60 µs behind the rise and holds for at least 60, so at that moment each one is low, and an empty wire has long risen. An empty wire and one that is held low for good both answer `NoAnswer`. The wire has a resistor of 4.7 kΩ to the supply, as the sheet draws it; the chip's weak one does not lift it in time, and the page says so.

**A turn is at most 11 ms**: 1.2 ms for the reset and 128 slots. It fits section 43's longest turn, ends by the recorder's own count whatever the wire does, and has the end policy `finish`, for section 43's reasons. The unit's queue is the recorder's, so a one-wire part, a sonar and a DHT take turns, and each waits at most one turn of every other place.

**One part on each pad, with its own supply.** A turn addresses whatever is on the wire, so two thermometers are two pads. Several on one wire need their numbers searched for and written into the project file, and a sensor that is fed through its data line needs that line driven high. Neither is carried.

### What does it on each chip

| Chip | The looks | One wire |
|---|---|---|
| RP2040, RP2350 | A user of the lowest-priority alarm that I2C's bounds share, and the pins' interrupt | The recorder's block, state machines and DMA channel, with a program of its own that is loaded while the block stands still. Raspberry Pi's example needs 17 places [L2] and the recorder has 30 of 32, so the two do not lie there together |
| nRF52833, nRF52840, nRF54L15, under Zephyr | A kernel timer, whose steps are of 30.5 µs on the nRF52, so looks are 122 µs apart, and the pins' interrupt. The clock is the chip's count and not the kernel's time, which stands at a timer's own time while the kernel calls it, so that by it no look is ever late. On the nRF54L15 a pad of P2 has none, and its board admits no such line | The recorder's PWM unit plays a list of lows from memory, and its SPI controller samples the pad each microsecond by DMA |
| ESP32-S3, under Zephyr | The same | The remote control peripheral, as Espressif's own component does it [L3], once that port has a recorder (section 43). Until then the line is refused as one that the board lacks |
| Alif's | The same two things, in a port of its own | Not read |

**A chip's own counter is not better for a knob.**

| | What it is | What it would cost |
|---|---|---|
| RP2040, RP2350 | A program for the I/O block counts up to a tenth of the clock, 12.5 million steps a second at 125 MHz [L4]. CircuitPython's instead interrupts at every change [L5] | 24 of a block's 32 places, from the first, and two pads side by side. The RP2040's two blocks are the color LEDs' and the recorder's |
| nRF52, nRF54L15 | A decoder that samples at a fixed pace, from 128 µs on [H87, 6.17; H26] | One knob on an nRF52 and two on the nRF54L15. It is this section's method, in a block |
| ESP32-S3 | Four counters [H60] | A driver of its own |

Each would be a driver for one chip, and a knob gives at most a few hundred changes in a second. What they are for is a wheel or a motor with thousands, which waits for a person who wants it.

### The parts

| Library | Its functions | What decides |
|---|---|---|
| `knob` | `Knob.turn` waits until the knob was turned and gives the clicks, positive to the right, never 0. `Knob.clicks` gives those since the last call at once, 0 for none | Nothing: the count is the kind's. A knob that counts the wrong way has its `a` and `b` changed over in the project file, which its page says first |
| `remote` | `Remote.key` waits for a press and gives the key's number, 0 to 255, once for each whole code: once however long a key is held, on a remote with the short repeat. It hears any remote of that form. `Remote.read` answers at once: `NONE`, or `SOME` of `Pressed {address, key}`, `Held` or `Unclear` | A pure function from a frame. Every stretch is held to a window around the form's own, by the receiver's tolerance and a look's error; a distance from low to low is a 0 below 1.69 ms and a 1 from there on; the key's eight bits are held against their inverse. An address whose second byte is not the inverse of its first is one of 16 bits. A frame of three times is `Held` where they are the leader's 9 ms, its pause of 4.5 or 2.25 ms and one short low [U7] [L8]. All else is `Unclear`, and so is `Lost` |
| `ds18b20` | `Ds18b20.celsius` and `Ds18b20.fahrenheit`, the nearest whole number, wait for the sensor as every plain reading does. `Ds18b20.read` gives thousandths of a degree, or `NoAnswer` or `Unexpected` | Starts a measurement, sleeps 750 ms and reads nine bytes, whose check must fit and whose fifth must have the form that the sheet gives it. Bits that the sensor's resolution leaves undefined count as 0, and a value outside −55 to 125 °C is `Unexpected`. So is exactly 85 °C, which is what a sensor says that lost its power since the start [U9] and which nothing tells from a true one |
| `led` | `Led.set (light, percent)` on a `Pwm.output`, held to 0 to 100 | So that a dimmed light throws no answer away. It serves any program with a light |

**What each cannot do**, said on its page. A knob tells how far it was turned and not where it points. A remote that repeats its whole code while a key is held is a press each time, which switches a lamp to and fro. `Held` says that some key is held, and a program that ties it to the last `Pressed` forgets that one at an `Unclear`. A remote of another form than NEC's gives `Unclear` for nearly every key, and noise can look like a code once in a long while: RC5, Sony's and an air conditioner's long codes need functions of their own over the same kind, and an air conditioner's a longer room. `Unclear` also comes from sunlight and some lamps. `Ds18b20.celsius` takes three quarters of a second.

**A waiting call asks every ten thousandths of a second.** `Knob.turn` and `Remote.key` wait for a person and have no end of their own, as `Keyboard.key` has none; section 37 names that one alone and gets the rule for all three. A program that must use no time while nothing happens sets the device's watch and calls `Knob.clicks` or `Remote.read` at each message.

## Invariants

| Invariant | Why it holds | What would break it | Checked by |
|---|---|---|---|
| The interrupts of all listening in a second are at most the pace and 50 for each pad | A look comes by the timer, or once by the entry that ends a rest; a pad's interrupt is asked for only behind a rest, and one that is taken ends the asking | An interrupt left on while looks run; a look that starts the next at once when it is late | A wire that changes at every reading of it, over a model of the port that counts |
| No change that lasts is missed at the turn from rest to looks and back | The report is of a level, asked for behind the last look | An edge with no look behind the asking | A change at every point between the last look and the asking |
| Each whole click seen is counted once, or stands at the greatest count | The step and the taking are under the unit's lock, a count takes whole clicks alone, and what is left stays with the knob | A count that is read and cleared in two steps, or that drops what is left | A look at every point of a count, and a count at every point of a click |
| A frame lent is whole and is one stretch of the line between two rests | The handler writes only a room that is not lent and gives it up at the rest, and a passed rest comes before a change | A frame that goes on in the next room; a room written while it is lent | A program that comes back at every point of five frames |
| A one-wire turn drives nothing high and ends by the recorder's count | Section 43's two invariants, over a list where one pulse stood | An end that waits for an answer | A wire held low, one let go, and one that changes without end |

## Interfaces

`basis/kinds/pulse.toml` gets the kinds `counter` (pads `a` and `b`, read with the pull `up` and kept at `release`; `changes`, 2 or 4, the default 4) and `listener` (the pad `line`, as section 43's). `basis/kinds/one_wire.toml` is `OneWire.device` with the pad `line`. Each board's table lists `PULSES` once for each kind that it has, since a name and a kind find an entry (section 13); the entries of `OneWire.device` and `Pulse.line` are of one unit. The looks need of a port what an input needs of it and one thing more: a time at which to be called, and to be called no more. Nothing is added to `spec/isa` or to `include/smlmicro.h`, and `spec/image` gains no rule.

## Failure handling

A line is refused at load as section 43's is: no entry of the kind, a pad that the board lacks or that another has, a pad without an interrupt, no place left. The end of a holder drops all that was heard for it: the clicks, what is left of one, the frames, the one that has begun and a `Lost`. The next holder starts from the levels as they are, and its first frame begins behind a rest, so it is never given the end of an earlier one's. The pads of other lines go on. A part that is not there makes no change: a knob and a remote are then silent, which nothing can tell from a part that nobody touches, and their pages say what to look at. A thermometer that is not there answers `NoAnswer`. When the engine is given up the port's quiesce ends the looks and the pads' interrupts, as it does for what follows a place with no operation under way (section 13), and the unit is quiet when no look, no report of a pad and no shared alarm can still reach a place. A pending look finds no line and asks for no other.

## Security

The wires are untrusted input, a remote's more than any, since whoever stands in the room can send. What they can do is bounded above in interrupts, memory and messages; a frame is bytes that a library reads by patterns, within the language's bounds; and a key's number proves nothing about who pressed it, which the remote's page says for a door or a heater. A request's pads are judged as section 43's. An app learns nothing of another's pads, though it can measure that some pad of the board moves by the time that looks take, as it can of every interrupt.

## Verification

Each case is paired with a seeded fault that it must catch.

- **The looks**, over a model of a port with a clock, pads and a handler that can be late: the first and the second invariant's cases; two lines of which one rests. A pulse that is gone before the handler runs, again and again, with the entries counted and not the reports; a stop with a look and a pad's report pending, and a second engine behind it. Seeded: an edge with no look behind the asking; a change told in place of the rest that it ends; an entry that finds nothing and changes nothing; interrupts left on; a time made of a count of looks.
- **The counter**: every pair of levels; a bounce of each contact at every point of a click; ten turns either way with the count taken at random points, whose sum is exact; a missed step and the click behind the next rest; both values of `changes`. A missed step while another line never rests; a holder that ends three changes into a click. Seeded: a missed step counted; no rule at a rest, and one that waits for all pads; a count cleared behind a look.
- **The listener**: frames of 0, 1, 67, 100 and 101 times, a rest a look too short, a change within the look that ends a rest; four kept, one lost, one taken, one kept and one lost, in that order. Seeded: a frame cut to its room; `Lost` ahead of the frames that were kept.
- **One wire**, over each recorder's model with a sensor's: the sheet's least and greatest times, a slow rise of the wire, no sensor on a wire that rises slowly, a wire held low. Seeded: a bit looked at behind 15 µs; the board's own low taken for an answer; the reset's second half cut short.
- **The libraries**, their pure functions against the sheets' figures: codes at the receiver's tolerance and a look's error, both ways at once; each bit of a code turned over; the sheet's table of temperatures and its example of the check.
- **The counting tests**, which fail above the bound: looks and interrupts in a second of a wire that always changes; none in a second of rest; no copy of a frame.
- **On a board**: a knob turned by a motor or by hand to a mark and back while the program computes, for the clicks; a thousand codes played by a second board; a thousand readings of a real DS18B20 on wires of a hand and of three meters; and each beside the radio on Nordic's chips.

## Costs

| | Figure |
|---|---|
| A look at 12 pads of 12 lines, one of which changes | Measured, with all that a handler's entry and a kernel put around it. RP2040 at 125 MHz: 1,850 cycles, 14.8 µs, **11.4 %** of the processor. RP2350 at 150 MHz, beside a panel: 1,350 cycles, 9.0 µs, **7.0 %**. micro:bit V2 at 64 MHz, beside its radio: 3,750 cycles, 59 µs, **48 %**, of which about 17 % is the kernel's timer and the entry around the handler |
| The same with every pad changing at every look | 16.2 %, 9.3 % and 46 %, the last with fewer looks: they come 153 µs apart |
| How late a look comes, at most in a million | RP2040: 8 µs alone, 14 µs beside a console that writes. RP2350 beside a panel: 76 µs, about what the copy of a picture takes. micro:bit beside its radio: up to 183 to 214 µs, with none to 14 looks of a million past 150 µs by the run, some 44 of a million where a change follows each rest, and 900 to 1,200 of a million where every pad changes; without the radio at most 153 µs |
| What waits for the unit | Every other handler, for as long as the unit holds its lock: at a look 17, 9 and 43 µs, and where it asks for all 12 pads at a rest 22, 13 and 160 µs |
| At rest | Nothing on the RP2040, on the RP2350 and on the micro:bit without its radio; beside the radio it read 2.2 to 2.3 %, which is not explained |
| A counter's place | Some 60 bytes of the program's memory, 40 of them its line of the looks |
| A listener's place | Some 460 bytes: its line, four frames of 100 times and their state |
| A one-wire place | Some 90 bytes; on Nordic's chips the list and the samples of a turn more, some 1.7 KB |
| A program that names none | No byte of its arena. The code in the firmware: 0.9 KB for the looks on a Cortex-M0+, compiled for size, and an estimate of 1.5 KB with both kinds |
| Copies | None: the handler writes a frame where the take lends it, and one wire is as I2C |

## Alternatives considered

- *One kind for both, a list of changes that each library reads.* Rejected: a program that is away for two seconds of turning needs room for a thousand changes, and one that has less loses clicks. A count needs four bytes and has no such end.
- *An interrupt for each change*, as Arduino's Encoder library [L6] and CircuitPython's `rotaryio` [L5] take. Rejected: a wire then decides how much the board works, a bouncing contact among them, and section 43 measured that such a handler comes too late beside a radio.
- *`Pin.input`'s watch, with the counting in the language.* Rejected: one read tells one level, so whatever changed twice within a turn of the program is lost (section 13 says so of it).
- *A block of the chip for each part*, by state machines or DMA that samples the pads into a ring. Rejected for these two: the finest thing to be heard is half a millisecond long, which a handler reads; and a block is what the boards have fewest of.
- *Looks without end*, simpler by the asking. Rejected: a board on a battery would wake 8,000 times a second for a knob that nobody touches.
- *Looks at half the pace, 250 µs apart.* Rejected: the shortest high of a code that a receiver may give is 0.28 ms, so a handler that comes 26 µs late could miss it, and the distances of a 0 and a 1 could meet. At 125 µs a handler may be 150 µs late: the high is still seen, and the distances stay 0.26 ms apart. Behind a panel on the RP2350's RISC-V cores a handler can be 180 µs late (section 43), so there a code at the edge of its tolerance can be lost, as `Unclear`.
- *One wire through a UART*, as Maxim describes and Zephyr drives it [H62]. Rejected: it takes a serial line that boards have few of, and the RP2040 cannot join a UART's two halves on one pad.
- *One wire by a loop with the interrupts off*, as MicroPython [L7] and CircuitPython do. Rejected: a driver's function never waits (section 13), and a reading would hold the processor for 7 ms.
- *A list of times out for `Pulse.line`*, so that one kind serves both. Rejected: a library would then make bits of stretches, which the sheet does not settle, where a kind of bytes looks when the sheet says.
- *How long the line had rested, with each frame,* so that a repeat could be told from one of a code that was not heard. Not taken: it cannot say which key it was, and a program knows by `Unclear`.
- *The position of a knob instead of its clicks*, as CircuitPython gives. Rejected: a program that holds a level between two ends would have to turn back all that went beyond the end.

## Risks and open questions

- **The looks as built cost too much on every chip measured, and on the nRF52833 they stop the radio's controller** (`records:measurements/2026-12-30-looks-at-pads-on-three-boards.md@9bd8b0e`). The limits were 5 % of the processor and a look at most 150 µs late. No chip keeps the first, and the micro:bit does not keep the second either. There the asking for 12 pads under one lock keeps interrupts off for 160 µs, longer than the radio's controller allows between a packet and its answer, and the controller then stops the firmware: it did in five of six runs that asked at each rest. So no port is built on the unit as it is (tracker `listening_unmeasured`). What could be changed, none of it measured: one read of the chip's input register for all pads, with the lines looked at only where a level changed or a rest is due; on Nordic's chips a timer of the chip in place of the kernel's, whose own work alone breaks the limit at this pace; and a lock for each pad that is asked for in place of one for all.
- **The parts' own figures are not measured** (tracker `listening_unmeasured`): a real knob's bounce at speed, and whether a remote and a bought DS18B20 keep their documents' figures.
- **None of the three parts is in the owner's kit** (tracker `listening_parts_to_buy`), which has a potentiometer and a joystick, both read as voltages.
