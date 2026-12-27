# 38 SPI

## Decisions every reader needs

- **A part on an SPI bus is a client of section 13's transaction unit, as a part on I2C is, and its select pad is what tells it from the others.** The kind `Spi.device` has I2C's two operations with I2C's meaning: `Spi.exchange` sends some bytes and asks for some back, `Spi.answer` takes what came of it. Who knows the one kind knows the other.
- **The bus drives the select pad, low for exactly one exchange.** No program holds it, so at most one part of a bus listens at a time, whatever the programs that share the bus do, and the end of a holder leaves no part selected.
- **An exchange is write, then read.** The bytes that the program wrote go out, then as many come in as it asked for, while the out line carries a byte that the project file states. What a part says while it is told is dropped.
- **The project file states what is wired:** the bus by the board's name `SPI` or by its three pads, the select pad, the fastest clock that the part and its wires bear, and the clock's mode. A line that states only the bus and the select gets 1 MHz and mode 0.
- **The bytes are built in the storage that the wire is fed from, and read where the wire put them.** A device's room is its controller's own span: the engine copies nothing and the driver copies nothing. A frame or a file that is larger than the room goes in several exchanges.
- **An exchange reaches its part whole or not at all.** Nothing a part does can delay an SPI transfer, so the end of a holder lets the exchange on the wire finish, within a bound that the board states, and one that still waits never starts.

## Context and requirements

Of the 175 parts that the libraries of CircuitPython, MicroPython, Espruino and Arduino serve, 31 need SPI and 20 more can be had by it instead of I2C; 369 of 661 CircuitPython boards name its pins (`records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a`, `parts/report.md`, part 2, and `parts/data/kinds_parts_list.csv`). Eleven of the 31 are displays, the others converters, memories, radios, card readers and LED drivers. "Which parts it serves" names each.

The bus has four lines: a clock, a data line out of the board, a data line into it, and for each part a select line, which is low while the part is meant. A part's datasheet states four things of it, and they differ from part to part:

- *How fast the clock may be.* An MCP3008 converter takes 3.6 MHz at 5 V and 1.35 MHz at 2.7 V [W7, "Timing Parameters"]; an MFRC522 card reader 10 Mbit/s [W8, 8.1.2]; a color display is useful from 20 MHz on (the catalog's column, from memory there).
- *The clock's mode:* whether the clock rests low or high, and on which of its two edges a bit is taken. Datasheets number the four combinations 0 to 3, and many parts take two of them: the MCP3008 takes 0 and 3, which it writes 0,0 and 1,1 [W7, page 1].
- *What a transaction is.* The select goes low, bytes go out and come in, the select goes high, and the part acts on what it got between the two edges: the MCP3008 starts at the first high bit that it is clocked in after its select fell, and a part that had its select low at power-up must see it rise and fall once [W7, 5.0]. A display's controller, the ILI9341, begins a transmission at the falling edge, and continues a run of data that a rising edge interrupted behind a whole byte [W9, 7.1.9 and 7.1.12].
- *What the out line must carry while the part answers.* Most parts ignore it. Some do not: the ADS7846 touch converter begins a new command at the first high bit on its input [W10, table III], so it must be sent zeros while it answers.

A program for the kind is judged by section 13's case: someone wires a part to a board, writes its line in the project file and loads the app, with no C, no build of firmware and no description of the board. And it is judged against I2C: the same two operations, the same watch, the same names of errors, so that a library or a person who has written the one writes the other.

What the design must settle, each in its part of the overview: full duplex or write then read; who drives the select and for how long; rate and mode, with defaults; several parts of one bus in several processes or apps; transfers larger than a sensor's few bytes, without a copy that isolation does not need; the bound on an exchange's time and what a stop does in the middle; the cost in copies and interrupts; and what the RP2040's memory allows (section 23).

Out of this section: a display's and a card's driver, which are libraries (section 37); graphics of any sort; the board as the part that is selected; and buses of two or four data lines.

## Overview

### The surface

`Spi`, its type, its functions and its error cases are names of this design, and the owner's to approve ("Risks and open questions"). This program reads a knob that is wired to the first input of an MCP3008 converter, fifty times a second, and makes an LED as bright as the knob is turned up.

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

The byte `0x18` holds the converter's start bit, its bit for one input against ground and the number of the input, with the last of them in the byte's last bit; the part then takes one clock more, sends a zero and then its ten bits, the highest first [W7, 5.0], which is the pattern of `level`. The program differs from section 13's program for I2C in the structure's name and in the part's line, which states a select pad where that one states an address.

| Operation | Form (section 13) | What it does |
|---|---|---|
| `Spi.exchange (part, count, write)` | fill | Lends the device's room to `write` and asks for `count` bytes back. `Ok` means accepted, never done |
| `Spi.answer (part, read)` | take | Lends the reply, just `count` bytes, to `read`, and takes the outcome whole |
| `Spi.room part` | call | The bytes of the device's room: the most that one exchange sends, and the most that it brings back |

### An exchange

**On the wire, an accepted exchange is one transaction of its part.** The select falls. The bytes that `write` wrote go out, each with its highest bit first, and what the part sends meanwhile is dropped. Then `count` bytes come in, while the out line carries the line's `filler` byte each time. The select rises. A program that only sends asks for 0 bytes, and one that only reads writes none. An exchange of nothing either way lowers and raises the select with no clock between, which some parts take as a latch or as a wake; it is accepted and answered as any.

**The reply has just as many bytes as were asked for**, as on I2C, so a parser of a fixed form meets no short one. SPI has no acknowledgment: a part that is absent, unpowered or wired wrongly cannot be told from one that answers all ones or all zeros, so the kind has no case `NoAnswer`, and a library that wants to know asks the part for a register whose value its datasheet states.

**Write then read, and not both at once.** On the wire a bit goes each way at every clock, and three shapes of an operation follow from that. This one drops what comes in while the program's bytes go out. It is what nearly every transaction of the catalog's parts is: a command, an address, then data one way. It is I2C's shape, so the reply needs no prefix skipped and a read needs no padding written. And it leaves the transaction unit as it is, whose client sends from its storage and then receives into the same place (section 13, "The driver's side"). The two uses of the other shape among the parts read cost one exchange more here: a part that reports a status while it is sent a command is asked for the status by itself, and the MFRC522, which takes the next register's address while it sends the last one's value [W8, 8.1.2.1], is asked for one register in each exchange. "Alternatives considered" has the shape that was rejected.

| Case | What it says | What a program does |
|---|---|---|
| `Spi.Exchange.Busy` | The last exchange is not answered, not taken or not over on the bus, or the device is lent or being reset | Waits for the watch's message. Behind its own take or callback it tries again itself (section 13, "A watch") |
| `Spi.Exchange.TooLarge` | `count` is above the device's room, or below zero | Asks for less, in several exchanges: waiting changes nothing |
| `Spi.Exchange.Unavailable` | The bus cannot become quiet (section 13, "Ends") | Gives the part up: the host recovers the bus |
| `Spi.Answer.Empty` | There is no outcome to take | Waits for the watch's message |
| `Spi.Answer.Timeout` | The bus heard no end within its bound: its controller failed, or the bus's bounds leave a part less than its turn. What reached the part is unknown | Tries again; that can meet `Busy` until the bus lets go, which the watch tells |
| `Spi.Answer.Unavailable` | The controller reported an error of its own | Tries again, or reports the bus |

The cases are I2C's without `NoAnswer`, each with I2C's meaning and I2C's rule for what the watch owes. A callback that writes more than the room holds is refused by its own builder, and the exchange then sends nothing and answers `Callback` with the builder's error, as every fill does (section 13).

**A line that qualifies an exchange is the program's.** A display's data or command line, a radio's enable, a part's reset: each is a `Pin.output` that the program holds beside the part, and a busy or interrupt line is a `Pin.input` with its watch (section 13). Such a line is set before the exchange is started and moved only after its answer was taken, since `Ok` from `Spi.exchange` says accepted and never sent.

### The line of the project file

```toml
[devices]
knob = { at = "SPI", select = "GP17" }
screen = { at = "SPI", select = "GP20", rate = 20000000, mode = 3 }
touch = { at = "SPI", select = "GP21", filler = 0 }
```

| Key | What it states | Where it is left out |
|---|---|---|
| `at` | The bus, by the board's name for it ("The name of a bus") | Refused, as for every device |
| `select` | The pad of the part's select line, by its printed name | The part has no select line and hears every byte of the bus |
| `rate` | The fastest clock that the part and its wires bear, in hertz | 1,000,000 |
| `mode` | The clock's mode, 0 to 3, as the part's datasheet numbers it | 0 |
| `filler` | The byte on the out line while a reply comes in, 0 to 255 | 0 |

**`rate` is a ceiling.** The controller clocks at the fastest rate that it can make and that is not above it, so a part is never clocked faster than its line states, and an entry admits every rate from the slowest that its bound allows ("Time and ends") upward: a line that asks for more than the controller can make gets the controller's fastest. A program does not change the rate. The one part of the catalog that is started at one rate and then used at another is an SD card, which "Risks and open questions" takes up.

**The default is 1 MHz, mode 0.** 1 MHz is under the slowest ceiling among the datasheets read, the MCP3008's 1.35 MHz at 2.7 V [W7, "Timing Parameters"], and a breadboard's wires carry it. It is MicroPython's default; CircuitPython's is 100 kHz and Arduino's 4 MHz [W1, line 82] [W2, `SPI.c` line 182] [W3, `SPI.h` line 82]. Mode 0 is the mode that most parts take, and both Arduino and CircuitPython default to it. A display's line states its rate, since at 1 MHz a full picture of 320 by 240 pixels takes more than a second.

**Mode by its number.** 0 rests low and takes a bit on the first edge, 1 rests low and takes it on the second, 2 and 3 rest high. Every datasheet and every system of "How other systems do it" uses the number or the two bits that make it, so a person copies it from the part's page.

`smlmc build` holds the line to the kind's declaration and writes the defaults into the request, as for every kind (section 13, "Choosing a device"): a `mode` of 4 or a `filler` of 300 is refused at the desk with the key named, and whether the board has the bus and the pad is judged at load.

### The select pad

**The select pad is the part's, named in its line, and the bus's driver alone moves it.** It is a parameter of the kind of section 13's type `pad` ("A parameter that names a pad"): the load finds the board's output pin of that name, takes its pad for the device, and refuses it to everything else, with both named. So no process holds a select pad as a `Pin.output`, no two parts of one bus have one select, under whatever names the board prints for the pad, and a pad that an LED of another app has is refused to the part:

```
dial: knob = { at = "SPI", select = "GP15" }: GP15 is in use by the app lamp (led)
```

`select` is the kind's identity, which on I2C the address is: two devices of one bus differ in it. A bus has at most one part without a select line, since two such lines are two devices of one identity.

**Low for exactly one exchange.** The select falls before the first edge of the clock and rises behind the last, with half a period of the clock or more on either side, and is high between two exchanges for a period or more. It is driven high from the device's configuration, before any process runs, until the host gives up the engine. Three reasons put it with the bus and not with the program:

- *Sharing.* A bus that serves the parts of several holders in turn (section 13, "Sharing") is only a bus while one part listens. A select that a program drives stays low when that program stops between two steps, and its part then answers into another app's exchange.
- *Ends.* The select rises with the exchange, so the end of a holder has nothing to raise, and no end policy speaks of the pad.
- *The person.* In the systems of "How other systems do it" that leave the select to the program, forgetting it, or leaving it low on an error's path, is the mistake that their own documents warn of.

**It is never held from one exchange to the next.** A select that stays low while the program computes is the bus kept through a pause of its holder, which section 13 excludes: a unit is taken at acceptance and for one operation, so that each client waits for at most one operation of each other. So a transaction that a part wants under one select is one exchange, and the room bounds it. A part that takes a pause, as the ILI9341 continues a run of picture data behind a select that rose after a whole byte [W9, 7.1.12], is sent a long run in several exchanges.

**Before the engine has configured the device, and after a reset of the chip, the pad is as the chip's reset leaves it** (section 13, "Ends"), which on some chips is pulled low: a part then counts as selected until the firmware starts, and may take noise on the clock for bits. A part that must not see that has a resistor of its own that holds its select high, as most parts on a board of their own have.

### Several parts, several holders

A bus is one unit with a place for each part, and its parts are held as any devices are: by one process, by several processes of one app, by several apps. The transaction unit runs whole exchanges in turn, the turn going round the parts that wait.

- **Each exchange is clocked as its own part's line states.** The controller takes the rate, the mode and the filler of the part whose turn has come, and brings the clock to that mode's resting level while every select is still high. So two parts of different modes and rates share a bus, and neither line knows of the other.
- **A program that dawdles holds its own room and nothing of the bus.** The bus is taken at acceptance, when the callback has returned and its bytes are committed (section 13, "Scoped resources").
- **What one holder can make another wait is one exchange for each turn**, which lasts at most the bus's bound ("Time and ends"). An app can neither select another's part, since that pad is the other device's, nor hold the clock or a data line as a pin, since they are the bus's.

Processes of one app share a part through its holder, which has a `service` (section 12), as they share any device.

### Large transfers

**A device's room is the span that its controller sends from and receives into.** `Spi.exchange` lends it to the program's builder, which writes the bytes in place (section 7, "Writers"); the controller clocks them out of that storage and the reply into it; and `Spi.answer` lends the reply where it lies, to a pattern that reads it in place. Between the program and the wire nothing is copied, by the engine or by the driver, and no address of the process reaches the driver (section 13, "Invariants"). The one move of bytes that isolation asks for is the program's own, where the bytes existed before in its heap; a program that computes its bytes, as one that paints, writes them once, into the room.

**The room is a figure of the board's entry**, the same for each place of a bus, in storage that the board's C declares outside the arenas (section 13, "Operations and lent bytes"), and `Spi.room` answers it. A room holds a memory's page with its command, a radio's packet, a card's block with what goes before and behind it, or some lines of a display. It does not hold a color display's picture: 320 by 240 pixels of 16 bits are 153,600 bytes, which is most of a small board's arena.

**What is larger than the room goes in several exchanges**, each with its own answer: a picture in bands, a file in blocks. Where the part wants a command in front of each piece, the piece is that much shorter. The throughput of such a run, with a receive, a take and a callback between two pieces, is computed and not measured (tracker `spi_unmeasured`).

### Time and ends

**An exchange's time is known when it starts:** the bytes each way, times eight, at the clock's rate, with the select's margins. Nothing that a part does lengthens it, since the controller makes every edge of the clock. The bus's bound, section 13's turn bound, is the time of a whole room each way at the slowest rate that the entry admits, and the bound from acceptance to the answer is that for every place of the bus (tracker `bus_bounds_unchecked`). A report that does not come within the turn bound is a failure of the controller: the unit asks for the abort, and the exchange answers `Timeout`.

**The end policy is `finish`, the kind's only one.** When the holder of a part ends, an exchange that is on the wire runs to its end, with its select, and one that waits for its turn never starts. The device answers `Busy` until the wire is free, and signals. So an exchange reaches its part whole or not at all, whatever ends the program: a memory's page is written whole or left alone, and no command is cut behind its first bytes. I2C's policy is `cancel`, since a part there can hold the clock and only an abort ends that; here the wait has the turn bound for its limit, and the name says the difference.

| What stops | What the part sees |
|---|---|
| The holder ends: it returns, faults, is stopped or runs out of restarts | The exchange on the wire whole; one that waited, not at all |
| The host gives up the engine | The same: the host starts each device's reset and waits for the bus to be quiet (section 14), for at most the turn bound |
| The controller fails to report in its time | Unknown. The controller and its transfer are stopped, the select is raised, and the exchange answers `Timeout` |
| The chip is reset, loses power, or is taken into its loader | A transaction cut wherever it was, and a select that the chip's reset leaves to the board ("The select pad"). No policy is carried out (section 13, "Ends") |

### What a controller supplies

The kind's driver is portable C over the transaction unit, written once, as I2C's is. A port adds its controller, which is the unit's bus driver (section 13, "The driver's side"):

- **A start** of the exchange whose turn has come: with every select high it sets the part's rate and mode; lowers the part's select through the pin driver's function for the pad, which every port has (section 29); clocks the room's bytes out and the reply into the room, with the filler on the out line; raises the select; and reports once, from its handler.
- **An abort**, which stops the controller and its transfer in any state, raises the select and reports. The unit asks for it when the turn bound has passed, and never at a reset.
- **Quiet:** no transfer of it is at work, its handler has returned, and every select is high.

Storage that a transfer by DMA uses is the room itself, reachable by the transfer and coherent with the caches whenever a byte of it is lent or sent (section 13). The controller's own select output is not used: a controller has one, on few pads, and the RP2040's rises between two bytes in mode 0 [H16, 4.4.3.10]. What the RP2040's controller is, and what it takes of that chip's memory, is section 23's.

### The name of a bus

A board with an SPI bus has an entry `SPI`, on the three pads that its pinout gives to SPI, or, where the pinout names none, on those that its maker's own software takes: a Pico's are GP18 for the clock, GP19 out and GP16 in, and a KB2040's are the pads that it prints as SCK, MOSI and MISO [H18, `src/boards/include/boards/pico.h` lines 51 to 64 and `adafruit_kb2040.h` lines 57 to 70]. So a project file that names `SPI` moves between boards, as one that names `I2C` does (section 13). A chip whose pads can be a bus in several places also has an entry for each place that its board's table lists, named by the three pads as the board prints them, the clock first, then out, then in: `GP18/GP19/GP16`. A name with the pads in another order is no entry, and the refusal says the order and lists the entries. The three pads are the pins of the entry's unit, so a pad that a bus holds is refused to a pin, a strip, a PWM output and an analog input, and the other way round. The entry states its places, its room and the slowest rate that it admits.

### Which parts it serves

The 31 parts of the catalog that need SPI, by the catalog's names. Only the MCP3008, the MFRC522 and the ILI9341 were read in their makers' datasheets for this section, and the ADS7846, which the XPT2046 is said to follow; what the table says of the others is what the catalog's column and their libraries say, and each is held to its datasheet when its library is written (tracker `spi_parts_unverified`).

| Served | Parts | What they need beside the bus |
|---|---|---|
| By exchanges alone | MAX31855/MAX6675, MAX31856, MAX31865 (PT100), MCP3008, MCP4xxx digital potentiometer, MAX7219 digits and matrix, TLC5947/59711/5940, SPI flash (W25Q), APA102/DotStar | A `mode` or a `rate` in the line for some. The APA102 has no select and is alone on its bus. The TLC5940 takes its clock for brightness from a PWM output |
| With pins that the program holds | SSD1331/1351 color OLED, ST7735, ST7789, ILI9341, ILI9488/9486/HX8357, GC9A01 round, PCD8544 (Nokia), ST7565 and UC1701 of ST7565/ST7920/UC1701, e-paper (SSD16xx, UC81xx, IL0xxx), XPT2046/STMPE610 panel, SX127x/RFM95 LoRa, SX126x LoRa, nRF24L01, RFM69, MCP2515, MFRC522, WIZnet W5500, VS1053 | A data or command line and a reset as `Pin.output`; a busy or interrupt line as `Pin.input` with its watch. The VS1053 has two selects, so it is two lines of the project file. A picture goes in bands |
| By a library over a served part | LoRaWAN stack, ENC28J60 | The kind carries the bytes; the protocol above them is a library's, and Ethernet through the ENC28J60 needs an IP stack, which nothing here has |
| Not as designed | SD card | It is started at 400 kHz at the most and then read faster, and it wants one select over a command, a wait of no fixed length and a block. One rate and a room that holds all three serve it slowly; "Risks and open questions" |
| Not served | Sharp memory display, ST7920 of ST7565/ST7920/UC1701 | A select that is high while the part is meant; the Sharp display also takes each byte's lowest bit first, which its library can turn (tracker `spi_left_out`) |

The 20 parts that take I2C or SPI, which the catalog counts under I2C, are sensors that are read by their registers, and are expected to need exchanges alone; none of them was read for this section.

Left out for every part: a select that is active high, a word of other than eight bits, the lowest bit first on the wire, one data line for both directions, and two or four data lines. Each has its line in tracker `spi_left_out`, with the parts that would need it.

### How other systems do it

Read as data, nothing copied (appendix C, [W1] to [W6]); appendix B says what is taken.

- *MicroPython.* `machine.SPI(0, baudrate=400000)` makes the bus in the program, `spi.write`, `spi.read(nbytes, write=0x00)` and `spi.write_readinto` each wait for the wire, and the document says that the select is the program's to manage and shows a `Pin` that the program drives low and high [W1, lines 10 to 11, 26 to 29, 108 to 129]. For a beginner: a part that does not answer because its select was never lowered looks like a part that is broken; an exception between the two edges leaves the part selected; and nothing stops two objects from being made on one bus with two rates.
- *CircuitPython.* `busio.SPI` manages three of the four lines and says so; the program takes the bus with `try_lock`, configures it, and unlocks it, and the document warns that using the class directly "requires careful lock management" [W2, `SPI.c` lines 29 to 32, 68, 159 to 161, 208 to 212]. A library, `SPIDevice`, does it right: inside `with`, it spins on `try_lock`, configures the rate and the mode of its part, lowers the select, and raises it and unlocks at the end [W2, `spi_device.py` lines 89 to 116]. For a beginner the right way is a second thing to find, and the first way, the one that the core module teaches, hangs for ever where a lock was not given back.
- *Arduino.* `SPI.beginTransaction(SPISettings(...))` sets rate, bit order and mode and keeps interrupts that use the bus away; the select is `digitalWrite(pin, LOW)` before `SPI.transfer` and `HIGH` behind it, as the library's own example has it [W3, `SPI.h` lines 81 to 82 and 161 to 176; `DigitalPotControl.ino` lines 65 to 72]. `SPI.transfer` sends and receives at once, so every read sends something. For a beginner: the select is three statements of the sketch's own, and a sketch without `beginTransaction` works until a second library sets another mode.
- *Zephyr.* A part is a node of the devicetree under its bus, with `spi-max-frequency` and its select as a GPIO of the bus's node, and a call hands `spi_transceive` a set of buffers to send and one to receive; the driver moves the select. `SPI_HOLD_ON_CS` keeps the select low behind a call and `SPI_LOCK_ON` keeps the bus for the caller, until `spi_release` [W4, lines 192, 211, 260, 449 to 538, 671 to 679, 946, 1066]. It gets the select right. For a beginner the wiring is in a devicetree overlay and compiled into the firmware (section 13, "Choosing a device"), and a caller that forgets `spi_release` keeps every other part off the bus.
- *embedded-hal.* Two traits tell the two things apart that the others mix: `SpiBus` is the whole bus owned by one, and `SpiDevice` is one part on a bus that may be shared, whose `transaction` takes a list of operations (read, write, both at once, a delay) that run under one select [W5, lines 26 to 50, 320 to 347]. A driver of a part is written against `SpiDevice` and then shares a bus by construction. For a beginner it is a set of traits, generic parameters and a choice of the crate that implements the sharing, before the first byte moves.
- *Embassy.* That crate, for its executor: an `SpiDevice` over a mutex around the bus and an output pin for the select, which lowers the select, runs the operations, and flushes and raises the select also where one failed; a second type sets a part's own configuration at each transaction [W6, lines 40 to 147]. The select and the sharing are right; the program still builds the bus, the mutex and each part in its `main`, in an order that the types enforce and a newcomer has to learn.

Taken from them: one part with its select as the thing a driver is written against, and a transaction under one select whose end raises it on every path (embedded-hal, Embassy, Zephyr, CircuitPython's `SPIDevice`); a part's rate and mode set at each transaction, so that parts of different modes share a bus (the same four); the rate as a ceiling (CircuitPython); the mode by its number; a byte that is sent while reading, which the caller chooses (MicroPython's `write=`, CircuitPython's `write_value`). Different here: the bus, the select, the rate and the mode stand in the project file and not in the program, so no statement of the program can leave a part selected, forget a lock or set the wrong mode for a neighbor; no operation waits for the wire; and a bus is never kept from one transaction to the next, so there is nothing to release.

## Invariants

| Invariant | Why it holds | What would break it | Checked by |
|---|---|---|---|
| At most one part of a bus is selected, and only within its own exchange | The bus's driver alone moves a select, around the one transfer that the unit has at the hardware; the pad is the device's, so no process holds it | A select that the program drives; a select kept low between exchanges; a pad compared by its name | The conformance cases read the selects with every edge of the clock; at load, a pin asked on a bound select and a select asked on a bound pin are refused, also under the pad's second name |
| An exchange reaches its part whole or not at all, while the firmware and its controller work | `finish`: a reset asks for no abort, and what waits never starts | An abort at a reset; a waiting exchange started behind its holder's end | A reset at every byte of an exchange and before its turn: the wire has every byte or none |
| A part is clocked no faster than its line states, in its own mode | The controller sets both at each start, with every select high, and takes the next rate below | The last part's settings kept; a rate rounded to the nearest; the mode changed with a select low | Two parts of two modes and rates in turn; a rate between two that the controller makes |
| A holder delays another by at most one exchange for each turn | The unit is taken at acceptance and for one operation, and an exchange's time has the room and the entry's slowest rate for its bound | The bus taken at an opening; a select held over a pause | Section 13's ownership model and its replayed cases, with this kind's devices; an exchange started while the other part's callback is open |
| No byte is copied between the program's builder and the wire, or between the wire and the program's pattern | The room is the span that the controller sends from and receives into, lent in place | A driver that sends from a second buffer; a reply moved before it is lent | The counting test of "Costs" |
| Nothing of one holder's bytes reaches the next | Section 13's: a take lends only what came since the device's reset, and a fill's room is never read | A reply lent behind a reset | Section 13's cases, run for this kind: a reset in every state, behind which no byte of the ended holder is met |

Each check is seeded with the first break that its row names, and must fail.

## Interfaces

The kind is one declaration among the release's (section 13, "Declarations"): the structure `Spi`, the kind `device`, the three operations with the cases of "An exchange", the parameters `select` (a pad, which may be left out, and the identity), `rate`, `mode` and `filler` with their defaults, the end policy `finish`, and no setting. The type `pad` of a parameter, its form in a request and the rules of its load are section 13's, with their facts in `spec/image` and `spec/budget`. The states of a client and the rule that a reset of this kind asks for no abort are the transaction unit's, in `spec/ownership`. A controller is declared to the unit as I2C's is, in the port's headers; the board's table lists the bus's entries (section 13, "The board's side").

## Failure handling

An app is refused at load, with the rule, the need and for a use the holder (section 13): when the board has no bus of the name, with the names that it has; when it has no output pin of the select's name, or the app may not name it; when the select's pad or a pad of the bus is in use, or the select is a pad of the bus itself; when another part of the bus has the same select, or is the second without one; when the bus has no place left; when the rate is below the slowest that the entry admits. `smlmc build` refuses a line with a key that the kind lacks or a value outside the kind's. An operation answers the cases of "An exchange" and changes nothing where it answers an error. A controller that never reports is section 13's bus that cannot become quiet: its devices are unavailable and the host recovers (tracker `bus_that_never_reports`).

## Security

An image is untrusted input to the loader (section 10), and a request's pad is input as its name is: held to the grammar and the bound of a name before any lookup, compared and never followed, and shown only through the escaping funnel. Authority is policy's (section 13): a request names a bus and a select only among the entries that policy lets its app name, and a product's binding states both. What an admitted app can do with a part is what the kind allows, at the rate its fuel allows: clock its own part at any rate that the entry admits, and take the bus for one exchange at each turn, which costs every other holder at most the turn bound for each such turn. It cannot select another holder's part, change another part's rate or mode, read another's reply, or keep the bus. It can drive its select and the bus's pads against whatever is wired to them, as any output can, which no table sees. A part's bytes are the program's to judge: a reply is data, parsed under section 7's rules, and nothing in it becomes an address or a length that the engine follows. The controller and the kind's driver are trusted as the firmware is.

## Verification

Each passing case is paired with a seeded fault that it must catch.

- **The cases of the kind**, on two devices of one bus, through their functions and ready flags alone, over the transaction unit with a controller that the test scripts and over the generated fake. The test plays the wire: it sees each select and each byte with its rate and mode, and ends a transfer or lets time pass.
  - The bytes written, then the filler as many times as bytes were asked for, under one select that falls before the first and rises behind the last; the reply is what came in during the second part alone. Seeded: a reply taken from the first clock on; the select raised between the two parts; a filler of zero whatever the line states.
  - An exchange of nothing: one fall and one rise of the select and no clock. Seeded: no edge at all.
  - Each case of both operations; a count above the room and one below zero. Seeded: two cases exchanged; a count too large answered `Busy`.
  - Two parts of two rates and modes in turn, each clocked as its own line states, the mode set while both selects are high. Seeded: the last part's settings kept; the mode set behind the select's fall; a rate above the line's where the controller makes none equal to it.
  - The two parts in turn while one's callback is open. Seeded: the unit taken at the opening.
  - A reset at every byte of an exchange and while one waits: every byte of the first on the wire with one rise of its select, nothing of the second, `Busy` until then and one signal. Seeded: an abort asked at the reset; the waiting exchange started; the select left low.
  - A controller that does not report: the abort at the turn bound, `Timeout`, the select high, and the other part's exchange behind the report. Seeded: no bound on the turn; a select left low by the abort.
  - Over random runs of exchanges, failures, discarded blocks and resets: each accepted exchange has one outcome, its own, and no two selects are low at once. Seeded: the selects of two places exchanged.
- **The pad, at load**, each case from one admitted selection with one change (section 13, "Verification"): a select that the board lacks, with the names it has; a select outside the app's list; a select that another app's pin holds, and a pin asked on a bound select, each with the holder named; two parts of one bus with one select, under one name and under the pad's two names; a second part without a select; a select that is a pad of its own bus. Admitted: two parts with two selects in two apps; a part without a select alone on its bus. Seeded: the pad left out of the record, which admits the pin; pads compared by their names, which admits the second name; the pad looked up in the whole table, which admits a select outside the list. Hand-assembled images whose pad name is empty where the kind wants one, runs past its request or holds a byte outside the grammar are refused before any lookup. Seeded: the grammar test removed.
- **The project file, in the compiler's suite:** the three lines of "The line of the project file" build, and the image of the first states 1,000,000, 0 and 0. A `mode` of 4, a `filler` of 256, a `rate` of 0 and a key that the kind lacks are refused with the key named. Seeded: a default left for the loader.
- **The program of "The surface"**, in the evaluator and compiled, against the fake with a script of a converter's answers: the LED's high time follows the ten bits. Seeded: a script whose second bit is 1, which the pattern must refuse.
- **The counting test** of "Costs", in the gate.
- **Each controller**, on a host over a model of its block, held to the cases above, and on its board: the out pad wired to the in pad, where an exchange brings back its own filler and nothing of what was written, at the slowest and at the fastest rate; an MCP3008 with a knob; and two parts of one bus held in two apps. Seeded on the host: a transfer that ends one byte early, told as whole.
- **Hostile requests:** the fuzz target of admission gains requests with a pad, against a table with a bus and several uses of a pad.

## Costs

| Path | Work | Least possible |
|---|---|---|
| An exchange accepted | The scoped call's steps and two driver calls. The engine copies nothing. The program's builder writes each byte once, into the room | The same |
| An exchange on the wire | No copy: the controller sends from the room and receives into it. On a controller with DMA, at most two interrupts whatever the length, one behind what was sent where a reply follows and one at the end; one where the exchange only sends or only receives. No interrupt of a timer unless the turn bound passes | One interrupt, at the end |
| An answer taken | One signal, one receive, the scoped call's steps and two driver calls; the reply is read in place | The same; an exchange that only sends could do without the take (tracker `spi_unmeasured`) |
| The end of a holder | Section 13's: one tranche and one driver call for each device; the wire is busy for at most the turn bound more | The same |
| A part bound at load | Section 13's passes, and one more lookup among the table's entries for the pad | The same |

**The counting test**, on a host over the model of a controller, for an exchange of one byte each way and for one of the whole room each way: the address that the transfer sends from, and the one that it receives into, are the room's own; the kind's driver and the unit move no byte of the room; and the model counts two interrupts for each, and one for an exchange that only sends. It fails above those figures. Seeded: a driver that sends from a second buffer; a controller that takes an interrupt for each filling of its queue.

A device's storage is its room and the unit's client, which a firmware has for each place whether or not a part is bound there. The figures of the RP2040's ready-made firmware, and what pays for them, are section 23's.

## Alternatives considered

- *One operation that sends and receives at once, the reply as long as what was sent.* It is the wire's own shape, and embedded-hal and Arduino have it. Rejected as the kind's operation: a read then writes its padding byte by byte in interpreted steps, a block of 512 bytes among them; every pattern skips a prefix that says nothing; and a person who asks for two bytes behind a command of one gets the wrong two. Both shapes beside each other are two ways to do one thing. A library that shows a transaction which write-then-read cannot make reopens it (tracker `spi_left_out`).
- *The select as a `Pin.output` of the program,* as MicroPython and Arduino have it. Rejected: "The select pad".
- *A select held from one exchange to the next,* by an operation or by a flag of the exchange, as Zephyr's `SPI_HOLD_ON_CS` with `SPI_LOCK_ON`. Rejected: a program that stops between the two holds the bus against every other holder, and its end would need a policy for the pad and a bound for the hold. What it would serve is a transaction longer than a room, which a larger room serves without it.
- *The controller's own select output.* Rejected: one for a controller, on the pads that the chip gives it, and on the RP2040 it rises between two bytes in mode 0 [H16, 4.4.3.10].
- *An entry of the board's table for each select pad, with the bus as a parameter.* Rejected: a unit states its pins once for all its entries (section 13), so the entries of one bus cannot each occupy another pad, and entries of several units cannot share the bus's three.
- *The rate and the mode set by the program,* as every system above has it. Rejected: they are facts of the part and the wires, which the person who wired it knows and the project file states beside the pads; a program that sets them can set them wrongly for a part it shares the bus with only if the bus keeps them, which this one does not.
- *`cancel` as the end,* I2C's. Rejected: it cuts a transaction behind some of its bytes, which a memory takes for a shorter write, and it is needed only where a part can hold the bus.
- *One room for the bus, or rooms taken from the arenas.* Rejected by section 13: a program that sits in a callback would hold the bus, and no arena holds a device's buffers (section 20, the owner's decision of 23 December 2026).
- *A display's data or command line as a second pad of the kind,* which the driver would move inside an exchange so that a command and its data are one. Left out: it is a display's matter, and graphics have no design; section 13's `pad` is what it would use.

## Risks and open questions

**For the owner**, each also an `asks` of its tracker item:

1. **The names** (tracker `spi_names`). Recommended, as written above: the structure `Spi` with the kind `Spi.device`; the operations `Spi.exchange`, `Spi.answer` and `Spi.room`; the cases `Spi.Exchange.Busy`, `Spi.Exchange.TooLarge`, `Spi.Exchange.Unavailable`, `Spi.Answer.Empty`, `Spi.Answer.Timeout` and `Spi.Answer.Unavailable`; the keys `select`, `rate`, `mode` and `filler` of a part's line, with 1,000,000, 0 and 0 where the last three are left out; the end policy `finish`; the bus's name `SPI`, and its name by three pads in the order clock, out, in; and `pad` as the type of a parameter in a kind's declaration. `Spi.room` has no twin on I2C, which could gain `I2c.room` (tracker `i2c_room`).
2. **What pays for SPI on the RP2040** (tracker `spi_rp2040_memory`; section 23 has the figures). The ready-made firmware has no room left above the arena that it promises to programs. Recommended: the promise goes from 163 to 157 KiB, for a bus of four parts with rooms of 1,024 bytes.
3. **The SD specification** (tracker `spi_parts_unverified`). Its publisher asks a reader to accept a license before the download, so what this section says of a card is unverified. Recommended: accept it, since the card is the one part whose needs may change the kind.

**Open, and not the owner's:**

- **A card's two rates and its long transaction.** Options: a card's line states 400 kHz and the card is slow; or a call that lowers a device's rate below its line's until the next reset, which changes no rule above, since the line stays the ceiling. Decided with the card's library and the specification read (tracker `spi_left_out`).
- **Unverified parts.** All but three of the 31 parts are placed in "Which parts it serves" by their libraries and not by their datasheets, and the XPT2046 by the datasheet of the part that it follows. The makers' sites did not give the fetch the datasheets of the MAX31855, the MAX7219, the W25Q64JV and the nRF24L01 (tracker `spi_parts_unverified`).
- **Unmeasured:** the bytes of the RP2040's controller in SRAM, the time between two exchanges of a run, and with it the pictures a second of a display (tracker `spi_unmeasured`).
- **Other controllers.** Only the RP2040's was read. The nRF54L15's, the RP2350's and the ESP32-S3's are read with their ports, and the Zephyr port takes Zephyr's interface, which moves a select itself: whether the unit's driver or Zephyr's then moves it is that port's to settle.
- **The specifications lag:** `spec/image` and `spec/budget` have no parameter of the type `pad`, and `spec/ownership` no reset that asks for no abort (tracker `spi_specs_lag`).
