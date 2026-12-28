# 38 SPI

## Decisions every reader needs

- **A part on an SPI bus is a client of section 13's transaction unit, as a part on I2C is**, with I2C's two operations: `Spi.exchange` sends some bytes and asks for some back, and `Spi.answer` takes what came of it.
- **A transfer that the controller clocks ends by itself, so SPI has no deadline, no abort, no recovery and no failed bus.** The unit is used as it is built: SPI's driver ignores its abort and sets no timer. A turn that does not end is a broken chip, and one check ends it in the reset of the board.
- **Every part names its select pad, and the bus's driver alone moves it, low for exactly one exchange.** The load gives the pad to the device alone, so no program holds a select and at most one bound part listens at a time.
- **An exchange is write, then read**, with zeros on the out line while the reply comes in.
- **The project file states what is wired:** the bus `SPI`, the select pad, the part's fastest clock and the clock's mode, with 1 MHz and mode 0 where the last two are left out.
- **A device's room is the span that its controller sends from and receives into**, so nothing is copied between the program and the wire. What is larger goes in several exchanges. The room is reserved with the program that names the part: a program without SPI has none.

## Context and requirements

Of the 175 parts that the libraries of CircuitPython, MicroPython, Espruino and Arduino serve, 31 need SPI, eleven of them displays (`records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a`, `parts/report.md`, part 2).

The bus has four lines: a clock, a data line out of the board, a data line into it, and for each part a select line, which is low while the part is meant. A part's datasheet states three things that differ from part to part: its fastest clock, 1.35 MHz for an MCP3008 converter at 2.7 V and 10 MHz for an MFRC522 card reader and an ILI9341 display [W7, "Timing Parameters"] [W8, 8.1.2] [W9, 18.3.4]; the clock's mode, numbered 0 to 3, which says whether the clock rests low or high and on which edge a bit is taken; and the times of its select around a transaction, each under 300 ns for the MCP3008 and the ADS7846 [W7] [W10, table VI].

The design is judged by section 13's case, someone who wires a part, writes its line in the project file and loads the app, with no C and no build of firmware; and against I2C, whose operations, watch and names of errors it keeps. Out of this section: drivers of displays and cards (section 37), graphics, the board as the selected part, and buses of two or four data lines.

## Overview

### The surface

This program asks a knob on an MCP3008 for its position, fifty times a second, and makes an LED as bright as the knob is turned up.

```toml
[devices]
knob = { at = "SPI", select = "GP17" }
led = "GP15"
```

```sml
datatype message = Tick | Answered

(* An MCP3008 that is sent 0x18 converts its first input and answers in ten bits. *)
fun ask knob = Spi.exchange (knob, 2, fn w => Buffer.buildInto (w, <<0x18:u8>>))

fun level (reply : bytes) =
  case reply of <<_:u1, 0:u1, value:u10, _:u4>> => SOME (U16.toInt value) | _ => NONE

fun follow (knob, led, inbox) =
  ( case Process.receive inbox of
      Tick => ignore (ask knob)
    | Answered =>
        ( case Spi.answer (knob, level) of
            Ok (SOME value) => ignore (Pwm.set (led, 1023000, value * 1000))
          | _ => () )
  ; follow (knob, led, inbox) )

fun main ({knob : Spi.device, led : Pwm.output}, inbox) =
  ( Process.watch (knob, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromMilliseconds 20, Tick)
  ; follow (knob, led, inbox) )
```

The part answers `0x18` with one clock more, a zero and its ten bits [W7, 5.0]. The program differs from section 13's for I2C in the structure's name and in the part's line.

| Operation | Form (section 13) | What it does |
|---|---|---|
| `Spi.exchange (part, count, write)` | fill | Lends the device's room to `write` and asks for `count` bytes back. `Ok` means accepted, never done |
| `Spi.answer (part, read)` | take | Lends the reply, just `count` bytes, to `read`, and takes the outcome whole |

### An exchange

**On the wire, an accepted exchange is one transaction of its part.** The select falls. The bytes that `write` wrote go out, highest bit first, and what the part sends meanwhile is dropped. Then `count` bytes come in, while the out line carries zeros: the ADS7846, the one part read that minds that line, takes a high bit there for a new command [W10, table III]. The select rises. An exchange of nothing is accepted and answered as any and moves no line.

**Write then read, and not both at once.** Nearly every transaction of the catalog's parts is a command, an address, then data one way, and it is I2C's shape, which the unit's client serves as it is. The MFRC522, which takes the next register's address while it sends the last one's value [W8, 8.1.2.1], is asked for one register in each exchange.

| Case | What it says |
|---|---|
| `Spi.Exchange.Busy` | The last exchange is not answered, not taken or not over on the wire, or the device is lent or being reset |
| `Spi.Exchange.TooLarge` | `count` is above the device's room, or below zero |
| `Spi.Answer.Empty` | There is no outcome to take |
| `Spi.Answer.Unavailable` | The controller reported an error of its own. What reached the part is unknown: a program sends again only what may be sent twice |

These are I2C's cases without `NoAnswer`, `Timeout` and `Exchange.Unavailable`, which nothing on this bus produces: SPI has no acknowledgment, so an absent part looks like one that answers all ones or all zeros. `Answer.Unavailable` is for a controller whose driver can fail a transfer and say so, as Nordic's; the RP2040's never answers it.

**A line that qualifies an exchange is the program's.** A display's data or command line is a `Pin.output` beside the part. Its library keeps one rule: the pin's line states `end = "hold"`, and the pin is set only inside the callback of the part's own exchanges. A room is lent only while nothing of its part waits or is on the wire (section 13), so the level then changes between two exchanges and never under one. The engine does not enforce the rule: a pin that is set elsewhere can change under bytes that still go out, which harms the program's own part alone.

### The line of the project file

| Key | What it states | Where it is left out |
|---|---|---|
| `at` | The bus: the board's entry `SPI` | Refused, as for every device |
| `select` | The pad of the part's select line, by its printed name | Refused: every part has one |
| `rate` | The fastest clock that the part and its wires bear, in hertz | 1,000,000 |
| `mode` | The clock's mode, 0 to 3, as the part's datasheet numbers it | 0 |

**A board with an SPI bus has one entry `SPI`**, on the three pads that its pinout gives to SPI or, where it names none, on those that its maker's own software takes [H18, `src/boards/include/boards/pico.h` lines 51 to 64]. So a project file moves between boards, and section 13's rule that a pin has one unit refuses the three pads to every other use.

**`rate` is a ceiling.** The controller clocks at the fastest rate that it can make and that is not above the line's. An entry states the slowest rate that it admits and the fastest at which it clocks: a line below the first is refused at load, and a line above the second is clocked at it.

**The defaults** are a rate under the slowest ceiling among the datasheets read, which a breadboard's wires carry, and the mode that most parts take. 1 MHz is MicroPython's default, between CircuitPython's 100 kHz and Arduino's 4 MHz [W1, line 82] [W2, `SPI.c` line 182] [W3, `SPI.h` line 82].

### The select pad

**The pad is a parameter of section 13's type `pad`** ("A parameter that names a pad"): the load finds the board's output pin of that name and gives its pad one holder, the device, under whatever names the board prints for it. It is the kind's identity, as the address is on I2C: what tells two parts of one bus apart (section 13, "The board's side"). No process holds a select as a pin, no two parts have one select, and a pad that another app's LED has is refused:

```
dial: knob = "SPI": GP15 is in use by the app lamp (led)
```

**Low for exactly one exchange, and high at every other time**, from the device's configuration on. A select that a program drives stays low when that program stops, and its part then answers into another holder's exchange. Nor is it held from one exchange to the next: that would be the bus kept through a pause of its holder, which section 13 excludes. So a transaction that a part wants under one select is one exchange, and the room bounds it.

**The pad is admitted where the board's entry admits an output's end `high`.** That end comes when the turn ends, not when the holder does: a pad that is admitted as a select may stay low after its holder's end, until the exchange on the wire is over. A board whose pad cannot bear that does not admit `high` for it.

**That end is needed and is not enough.** A select's level is set from the controller's handler and has to change at once. A pad can admit `high` as an output and not do that, as one whose level a PWM unit makes. The port knows its own such pads, and the check of the bus's unit (section 13, "The board's side") refuses a part whose select is one of them: the app is refused, by the part's line, and `smlm` says which pad it is and why. The pad's outputs are what they were.

**The select's times are the driver's contract.** A controller states one figure, its **select time**. The select is low for at least that long before the first edge of the clock and after the end of the last clock, which the controller tells and the arrival of the last byte does not. Every select has been high for that long before any falls, and rate and mode change within that time alone. A part whose datasheet asks more is not served.

**The bus knows the parts that are bound, and no other.** A part that is wired and that no admitted app names is outside every promise here. Its select is as the board's start left it (section 13, "Ends"), or as an app that took the pad for a pin drives it, and where it is low the part answers into other parts' replies. No table sees a wire, so two things are left to whoever wires: a resistor from each part's select to the supply, which the kind's page asks for, and, in a product, a binding of policy for every wired select, which holds the pad whether or not the part's app is admitted. Where a board's maker wired the parts and left the resistors out, the board's file is whoever wires: its start drives high each select that has no entry, once the part has supply, and a pad's own pull is not what holds a part off while the clock moves (section 41 has the first such board).

### Several parts, several holders

A bus is one unit with a place for each part, held as any devices are: by one process, by processes of one app through a `service` (section 12), or by several apps. The unit runs whole exchanges in turn, and a program that dawdles in its callback holds its own room and nothing of the bus, as on I2C.

- **Each exchange is clocked as its own part's line states.** The controller takes the part's rate and mode while every select is high, so parts of different modes and rates share a bus.
- **One holder makes another wait one turn for each place that it holds, in each round.** A turn lasts at most the entry's **longest exchange**: a room each way at its slowest rate, and the handler's waits.

### The room

**The room's size is a figure of the board's entry**, the same for each place. The room itself is part of the device's place, with the unit's slot for the part, reserved with the program that names the part and for as long as the engine lives (section 13, "A place's storage"): a program with one part has one room, a program without SPI has none, and a room that the controller still fills behind its holder's end is still that part's. The program's builder writes into it in place (section 7, "Writers"), the controller clocks the bytes out of it and the reply into it, and the reply is lent where it lies. The room is no smaller than the longest exchange that a served part takes whole, a card reader's 65 bytes [W8, 8.1.2.2, 8.3]; a larger one buys fewer exchanges of a long run, and nothing else.

**No operation answers the room.** `I2c.device` has none either: a person reads the figure on the kind's page, and a `count` above it is refused as `TooLarge`. Only a library that sends a long run in pieces needs to ask, and the first one, a display's, decides the operation for both kinds at once (tracker `i2c_room`).

### How an exchange ends

**Every turn ends by its own report.** The controller makes every edge of the clock, and no part has a line that stops it, where on I2C a part can hold the clock. So a transfer that was started ends, whatever the part and the programs do. Three things could keep a turn from its report:

- *An exchange of nothing* has no transfer that could end: the driver reports it from its handler, without the wire.
- *A byte lost on the way in.* A controller whose receiving side drops a byte that is not taken in time, as the RP2040's, would wait for ever for its count. The entry's fastest rate is one at which that cannot happen (section 23).
- *A chip or a firmware that is broken:* the check below.

**So the transaction unit is used as it is built.** SPI's driver gives it an abort that does nothing and sets no timer, and it tells the unit one and the same time at every call. A report also ends the wait of each client whose bound has passed, timer or none, and at a time that stands still no bound passes, however many turns a client waits for. Nothing of the unit's rules, of `spec/ownership` or of its model changes for this kind; its header says that such a driver may do so. How the unit keeps its clients does change, for every bus and before this kind is built on it, since their slots lie in the reservations of the apps that hold the parts: it knows a client from an acceptance to its report, in a queue through the slots, and gives turns in the order of acceptance (section 13, "The driver's side"). The rule of order in `spec/ownership` and the model follows, and their bound of one turn of each other client stands.

**The end policy is `finish`, the kind's only one.** The reset of a device finds its exchange in one of two states. One that is on the wire runs to its report, since the abort that the reset asks for does nothing; the device answers `Busy` until then, and signals. One that waits for its turn never starts. What tells the two apart is the device's reset (section 13, "Ends"), not the end of the process: an exchange that got its turn between the two runs whole. So the bytes of an accepted exchange go out under one select, all or none, while the chip works and its controller reports no error. A host that gives up its engine waits for the bus to be quiet (section 14), at most one turn of each place.

**One check: a turn that does not end is a failure of the firmware.** The driver tells how long the turn at the hardware has lasted, and the firmware's loop takes one that is older than a time far above the entry's longest exchange for a broken chip or broken firmware. It ends as every failure of the firmware ends, by the reset of the board (section 28, "When the firmware fails"); until then its device answers `Busy`. Nothing is recovered in place, which is enough because neither a part nor a program can bring the case about.

### What a controller supplies

The kind's driver is portable C over the unit, written once, as I2C's is. A port adds its controller, the unit's bus driver (section 13, "The driver's side"):

- **A configuration**, which drives the bound selects high before the bus's pads become the controller's.
- **A start** of the exchange whose turn has come: it sets the part's rate and mode, lowers the part's select through the pin driver's function for the pad (section 29), clocks the room's bytes out and the reply into the room, raises the select, and reports once, from its handler, as received only bytes that the wire brought.
- **An end for every start, by the controller itself.** One that can fail a transfer reports the error; one whose transfer could stand still has the cause taken away by its entry's figures.
- **The age of the turn**, for the check, and **quiet**: no transfer at work, the handler returned, every bound select high.
- **Its figures**: in the board's entry the places, the room, the slowest and the fastest rate, and in the controller's own code the select time.

Section 23 has the RP2040's controller, and section 30 that of Nordic's chips under Zephyr.

### Which parts it serves

Read in their datasheets, and served: the MCP3008, the MFRC522 and the ILI9341, and the XPT2046 as far as it follows the ADS7846. The catalog's other parts are candidates by what their libraries do, each held to its datasheet when its library is written (tracker `spi_parts_unverified`). Not served: a part without a select line, as an APA102 strip; a part that a high level selects; and the SD card, whose specification was not read (tracker `spi_left_out`).

### How other systems do it

Read as data; appendix B says what is taken. MicroPython, Arduino and CircuitPython's core module leave the select to the program [W1, lines 10 to 11] [W3, `DigitalPotControl.ino` lines 65 to 72] [W2, `SPI.c` lines 29 to 32]; Zephyr, embedded-hal and Embassy move it [W4, line 260] [W5, line 347] [W6, lines 40 to 117], with the wiring compiled into the firmware or a bus that the program builds. Different here: the bus, the select, the rate and the mode stand in the project file, so no statement of a program can leave a part selected, forget a lock or set the wrong mode for a neighbor, and a bus is never kept, so there is nothing to release.

## Invariants

| Invariant | Why it holds | What would break it | Checked by |
|---|---|---|---|
| At most one bound part of a bus is selected, and only within its own exchange | The bus's driver alone moves a select, around the one transfer that the unit has at the hardware; the pad has one holder | A select that a program drives or that stays low between exchanges | The cases read every select at every edge of the clock; the pad's cases at load |
| Every turn ends by its own report, whatever a part or a program does | The controller makes the clock, and no line is clocked above the entry's fastest rate | A rate at which the receiving side does not keep up | Each controller's model and board at the fastest rate, with the other users of its DMA at work |
| The bytes of an accepted exchange go out under one select, all or none, while the chip works and its controller reports no error | `finish`: the driver ignores the abort, and what waits at its device's reset never starts | An abort that cuts a transfer; a waiting exchange started after the reset | A reset at every byte of an exchange and before its turn |
| A holder delays another by at most one longest exchange for each place that it holds | The unit is taken at acceptance and for one operation; a line below the slowest rate is refused | The bus taken at an opening | Section 13's ownership model and cases, with this kind's devices |

Section 13's invariants and their cases hold for this kind as for I2C.

## Interfaces

The kind is one declaration (section 13, "Declarations"): the structure `Spi`, the kind `device`, the two operations with the cases of "An exchange", the parameters `select` (a pad, kept at the end `high`, and the identity), `rate` and `mode`, the end policy `finish`, and no setting. The type `pad`, its form in a request and the rules of its load are section 13's, with their facts in `spec/image` and `spec/budget`. The transaction unit, `spec/ownership` and its model are what I2C has. The board's table lists the entry `SPI` with its figures.

## Failure handling

An app is refused at load, as section 13 says: when the board has no entry `SPI`; when it has no output pin of the select's name, the app may not name it, or its entry does not admit the end `high`; when the pad's level does not change at once; when the select's pad or a pad of the bus is in use, or the select is a pad of the bus itself; when the bus has no place left; when the rate is below the entry's slowest. `smlmc build` refuses a line without a select or with a value outside the kind's, as a `mode` of 4. A turn that does not end has no answer and no state of its own: it ends in the reset of the board.

## Security

A request's pad is untrusted input, as its name is (section 10): held to the grammar and the bound of a name before any lookup, compared and never followed, and shown only through the escaping funnel. A request names a bus and a select only among the entries that policy lets its app name (section 13).

An admitted app can clock its own part at any rate up to the entry's fastest, send it any bytes, and take the bus for one turn of each place that it holds in each round. It cannot select another holder's part, change another part's rate or mode, read another's reply, or keep the bus. **It cannot make a turn that does not end**, so it cannot bring about the reset of the board, which on the ready-made firmware leads to the loader (section 28). That rests on the entry's fastest rate, which each controller's cases seed. The kind promises no secrecy of timing between holders.

An app that may name the pad as a pin can select a part that is wired and bound to nothing; a product binds the selects that it wired. The controller and the kind's driver are trusted as the firmware is: one that told a short transfer as whole would show a program what an earlier holder left in the room.

## Verification

Each case is paired with a seeded fault that it must catch.

- **`finish` over the unit as it is built**, before anything else of the kind (plan row W1.1): two clients of one bus over a scripted controller whose abort does nothing and which sets no timer. A reset at every byte of an exchange and while one waits: the first runs to its report, the second never starts, and until the report the device answers `Busy` with no room lent, then signals once. `bus.c` is unchanged, and the case runs again as it is once the unit keeps its queue. Seeded: an abort that ends the transfer; the waiting exchange started; the room lent while the wire finishes.
- **The cases of the kind**, on two devices of one bus, over the unit and over the generated fake, as I2C's are. The test plays the wire: the bytes written, then a zero for each byte asked for, under one select, with the reply taken from the second part alone; an exchange of nothing, with one answer and no edge; two parts of two rates and modes in turn, with the select's times; and random runs of exchanges, errors and resets, in which each accepted exchange has its own outcome and no two selects are low at once. Seeded: a reply taken from the first clock on; a select that falls for nothing; the last part's settings kept; the select raised at the last byte's arrival; the selects of two places exchanged.
- **The pad, at load**, each case one change to an admitted selection: a select that the board lacks; one outside the app's list; one whose entry admits `release` alone; one on a pad whose level does not change at once, on which an output with the end `high` still loads and ends high; one that another app's pin holds, and a pin asked on a bound select; two parts with one select, under the pad's two names too; a select that is a pad of its own bus; a binding of policy whose app is left out, which keeps its select. Seeded: the pad left out of the record; pads compared by their names; the entry's ends not asked; the unit's check left out. The fuzz target of admission gains requests with a pad.
- **The project file and the program of "The surface"**, against the fake with a script of a converter's answers, in the evaluator and compiled. The knob's image states 1,000,000 and 0, and a line without `select` is refused with the key named. Seeded: a default left for the loader; a script whose second bit is 1, which the pattern must refuse.
- **Each controller**, on a host over a model of its block, held to the cases above, and on its board. The model drops a byte that is not taken in time, as the block does: at the entry's fastest rate none is dropped. Seeded: the fastest rate left out of the entry, after which a transfer never reports; a transfer that ends one byte early, told as whole. On the board: the out pad wired to the in pad, at the slowest and at the fastest rate; whole rooms at the fastest rate while every other user of the DMA in that firmware works, with no byte lost; the select's times; and a firmware whose turn is seeded never to report, which is reset.
- **The memory of a program that names no part** is the same with the bus in the board's table and without it, but for the bytes of section 23's list: on a host by section 13's counting test with this kind's entry, and on each ready-made board by the arena in the link maps with and without the bus. Seeded: a room that the controller's C declares.

## Costs

| Path | Work | Least possible |
|---|---|---|
| An exchange accepted, an answer taken, the end of a holder | Section 13's for a fill, a take and a reset. Nothing is copied: the builder writes each byte once, into the room, and the reply is read in place | The same; an exchange that only sends could do without the take (tracker `spi_unmeasured`) |
| An exchange on the wire | With DMA, two interrupts whatever the length, one after what was sent and one at the end; one where it only sends or only receives; and one more at the start on a port that begins each turn in its handler, to mask no radio's (section 30). No timer | One interrupt |
| A part named in a project file | One place, the unit's slot and the room, from the program's memory; nothing for a part that no program names | The same |

The check is one comparison in each pass of the firmware's loop. **The counting tests**, in the gate, fail above these figures, for one byte each way and for a whole room. Over the unit and a scripted controller: the transfer sends from the room's own address and receives into it, and the kind's driver and the unit move no byte of it. Seeded: a driver that sends from a second buffer. Over the model of each controller's block: two interrupts, and one for an exchange that only sends, beside the one of a start in the handler. Seeded: an interrupt for each filling of the controller's queue.

## Alternatives considered

- *A deadline for a turn, an abort at the deadline, a bound on the abort's report, and a bus that has failed for good where none comes.* Rejected: nothing on this bus makes a turn that does not end, so all four would serve a broken chip, which the reset of the board answers already. Their price is a turn that outlasts its holder, a second bound and a state that never ends, each with races between a late report and a timer, in a unit that I2C shares.
- *One operation that sends and receives at once,* the wire's own shape. Rejected: a read then writes its padding, every pattern skips a prefix, and both shapes together are two ways to do one thing.
- *The select as a `Pin.output` of the program, or held from one exchange to the next* (Zephyr's `SPI_HOLD_ON_CS`). Rejected: "The select pad".
- *`cancel` as the end,* I2C's. Rejected: it cuts a transaction after some of its bytes, which a memory takes for a shorter write, and it is needed only where a part can hold the bus.
- *A key for the byte on the out line while a reply comes in, a bus named by any three pads, an operation that answers the room, a second pad for a display's data or command line, and a part without a select line.* Left out until a part, a board or a library needs one: no part that was read wants another byte than zero, each board that was read has one bus on its pinout, no library sends a long run yet, a library can set the line in its callbacks, and a part without a select would have to be alone on its bus.

## Risks and open questions

**Decided by the owner**, the options kept with their reasons:

1. **The names** (tracker `spi_names`): the words that a program and a project file use for SPI. Approved:
   - in a program, `Spi.device` for a part, `Spi.exchange` to send it bytes and ask for some back, `Spi.answer` to take the reply, and four errors: `Spi.Exchange.Busy` (not now: wait), `Spi.Exchange.TooLarge` (ask for less), `Spi.Answer.Empty` (no reply yet) and `Spi.Answer.Unavailable` (the board's SPI hardware reported a failure);
   - in the project file, `at = "SPI"` for the bus, `select` for the pin that picks the part, `rate` for the fastest clock in hertz and `mode` for the clock's mode from the part's datasheet, with 1,000,000 and 0 where the two are left out;
   - two words that only the writer of a driver meets: `finish`, for "an exchange on the wire is finished when its program stops", and `pad`, for a setting that names a pin of the board.

   The other words are I2C's.
2. **The memory on the RP2040's boards** (tracker `spi_rp2040_memory`; section 23). The owner chose the small bus, and said the same day, 27 December 2026, that a program which does not use SPI is not to pay for its memory. Both hold: a part's slot and room are reserved with the program that names the part (section 13, "A place's storage"), and a program without SPI keeps the 163 KiB that the firmware promises. What every program pays is the controller's code in SRAM and the bus's state, under 1 KB together.
   - *Small, chosen:* three SPI parts at a time and 256 bytes in one exchange. A program pays 320 bytes for each part that it names, the slot, the part's clock and its room. A knob, a card reader and a small display work together. A full picture of a color display of 320 by 240 pixels goes out in 600 pieces, three to four a second, and one part keeps the others waiting for about 50 ms.
   - *Large:* four parts and 1,024 bytes in one exchange. A program pays 1,088 bytes for each part that it names. The picture goes out in 150 pieces, five to six a second, and the longest wait is about 200 ms.

**Open beside those:** all but three of the 31 parts are placed by their libraries, and the SD card's specification is unread, since its publisher asks a reader to accept a license first, which is the owner's to answer when a card's library is wanted (tracker `spi_parts_unverified`). Unmeasured on the RP2040: that no byte is lost at the fastest rate, and the time between two exchanges of a run (tracker `spi_unmeasured`). Other controllers are read with their ports, each for what could keep a transfer of it from its end. `spec/image` and `spec/budget` have no parameter of the type `pad` (tracker `spi_specs_lag`).

