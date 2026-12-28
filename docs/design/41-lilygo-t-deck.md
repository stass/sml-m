# 41 LilyGO T-Deck

## Decisions every reader needs

- **The board is section 33's chip and port, and the first ESP32-S3 board that SMLMicro runs on.** The loader, the slot, the watchdog, the stack and the installation are section 33's. This section has the board: its pads, its parts, and what a program can do with them, in the order that the work allows.
- **The firmware turns the peripherals' supply on at its start and leaves it on.** One pad switches the supply of the keyboard, the radio, the card, the trackball, the sound and the battery's divider. No entry of the board's table reaches that pad, so no program orders power, and no part of a bus is without supply while the bus is driven.
- **Three parts share one SPI bus, and the board's file holds each of their selects high from its start, whether or not a program names the part.** The radio, the screen and the card are wired by the maker with no resistor at two of the selects. The pad's own pull stands for the resistor that section 38 asks of whoever wires a part, and section 38's bus is used as it is.
- **The keyboard is a second processor that answers one character at an I2C address.** A library reads it; a key is a character, and the queue of keys is a mailbox of the program.
- **The radio sends nothing until the program has named its region.** The library `lora` gives the value that `send` takes only for a region of its table, and a region states the bands, the most power and how much of the time a sender may use. No region is the default.
- **The screen is recorded and not designed.** Its pads and its controller are stated here and nothing drives them, by the owner's decision of 26 December 2026 on graphics (section 20).
- **This section is written for the plain T-Deck.** The T-Deck Plus is the same board with a receiver for satellite positions; the T-Deck Pro is another board ("Which T-Deck").

## Context and requirements

The project owner has a T-Deck and no Matrix Portal S3 (27 December 2026; section 20), so this is the board on which section 33 is first seen. Whether it is the plain T-Deck, the Plus or the Pro is not said.

**Evidence, and its limit.** No board was used, and nothing here was seen on one. The pads and parts are read from the maker's schematic of 1 June 2023, its table of pins, its examples and the source of the keyboard's firmware [H96], and the chip's strapping pads from its data sheet [H10, 3]. Not read, because their publishers' pages did not give them to a plain request: the data sheets of the radio chip, of the radio's module, of the trackball's sensors, of the touch panel and of the sound parts, and the maker's shop pages (tracker `tdeck_parts_unread`). What rests on those says so.

**Requirements.** A person with this board types on it and sees the keys on the computer, reads the trackball and the battery, and sends a word to a second board by radio, each with a program of some ten lines and no C. Nothing that a program does keeps `smlm` from the board (section 33). No program sends by radio outside what the law of its region lets a sender do, as far as a library can hold that. Nothing replaces what the board is delivered with before the owner says so.

Left out: the screen and its touch panel; the speaker and the microphones, for which no kind exists; the card (section 38); the chip's own radio (section 33); the receiver of the Plus.

## Which T-Deck

| | T-Deck | T-Deck Plus | T-Deck Pro |
|---|---|---|---|
| To the eye | A color screen above a keyboard, with a trackball between them | The same; what marks it on the outside is on the maker's shop page, unread | A screen of electronic paper, which keeps its picture without power, and by its table of pins no trackball |
| The board | This section's | This section's, with a receiver for satellite positions on the two pads of the plain board's socket, which is then of no use [H96, `README.MD`, "News"] | Another: its pads have other parts [H97, `examples/factory/utilities.h`] |
| Flash and RAM outside the chip | 16 MB; 8 MB on eight data lines [H96, `boards/T-Deck.json`] | As the plain board, by the maker's one board file | 16 MB; 8 MB on four data lines [H97, `boards/T-Deck-Pro.json`] |
| The keyboard | A second processor at address 0x55 | The same | A key scanner, TCA8418, at 0x34; address 0x55 is a battery gauge there [H97, `README.md`] |
| The radio | SX1262, in a module; some boards are sold without one [H96, `examples/UnitTest/UnitTest.ino:327`] | The same | SX1262 |

**Over USB nothing tells them apart.** Each shows the chip's own USB device with Espressif's numbers 0x303A and 0x1001 [H96, `boards/T-Deck.json`; H97, `boards/T-Deck-Pro.json`], as every board with this chip does under a firmware that leaves that device on (section 28, "Which board"), and the ROM's loader names the chip and no board. So the eye decides before the first installation, and the identity line of our firmware afterwards.

**The plain board and the Plus take one firmware**, as they take one factory firmware of the maker's [H96, `firmware/README.MD:17-18`], since the table leaves the socket's two pads out. **A Pro takes none of this section's.** Its pad 10 is a modem's line, its pads 38 to 41 enable other parts, and its I2C bus lies elsewhere, so the T-Deck's firmware would drive pads that are wired otherwise. Nothing checks that: the installation's page says which board the file is for, and a firmware that finds no keyboard at 0x55 says so in its report (tracker `tdeck_first_run`).

## The board

The chip is in a module, an ESP32-S3-WROOM-1, with 16 MB of flash on four data lines and 8 MB of RAM outside the chip on eight [H96, `schematic/schematic.pdf`; `boards/T-Deck.json`]. The RAM outside the chip takes pads 35 to 37 and is not used (section 33). The USB socket is wired straight to the chip's two USB pads, 19 and 20, so the console and the two lines of section 33 are this board's as they stand. A button, RST, is on the chip's enable pad. A slide switch joins the cell or the USB supply to a converter that makes the 3.3 V of the chip. A charger, a TP4065B, charges a single lithium cell from USB and lights an LED of its own; nothing tells the chip that it charges. The board has no light that a program can set.

**What `spec/slot` and the installation take from this board**: a flash of 16 MB; the mode that the maker's own command line writes with, two data lines at 80 MHz, which the ROM reports back at a start [H96, `firmware/README.MD:68` and `:108`], while the maker's board file names four; and the RAM outside the chip, which no part of the layout touches.

### The peripherals' supply

Pad 10 turns a transistor on, which switches two supplies at once [H96, the schematic, nets `PWR_EN`, `V3V` and `BAT`]:

| Supply | What it feeds |
|---|---|
| 3.3 V for the parts, behind the switch | The keyboard's processor; the radio's module; the card; the four sensors of the trackball; the microphones' converter; the screen's backlight; the resistors that pull the parts' side of the I2C bus up, and the two transistors that join that side to the chip's |
| The cell's voltage, behind the switch | The speaker's amplifier, and the divider at which the chip measures the battery |
| 3.3 V, always | The chip's module; the screen's logic; the touch panel; the resistor at pad 0; the socket's supply pin |

**The firmware drives pad 10 high at its start, before the engine exists, and no entry of the table names the pad.** With the switch off the keyboard does not answer, the battery reads zero, the trackball's sensors say nothing, and a bus that is driven feeds its parts through their inputs. A pad that a program held would be a pin with one holder (section 13), which the keyboard's program and the radio's program would both need, and whose order against a bus's configuration every program would have to get right. With the switch on from the start none of that can be written.

Its cost is the parts' current whenever the board is on, which nobody has measured. The chip never sleeps on this port (section 33), so the saving that the switch was made for is not taken in any case.

**A reset lets the pad go**, so the supply falls for as long as the ROM and the firmware's start take, and whether a part loses its state in that time is seen on the board. A library therefore assumes neither: `Lora.start` resets the radio by its own line, and `Keyboard.start` tells the keyboard which mode it is to be in.

The schematic has a small circuit, boxed and marked as a change, that also reaches the switch (net `TP_EN`). What it does is not stated there and was not worked out (tracker `tdeck_first_run`).

### The strapping pads

The chip reads four pads when it is reset as a whole: when power comes up, when the RST button is let go, and at a reset by its detector of a low supply or by its super watchdog, and at no other reset [H10, 3; H60, table 7.1-1, note 1]. On this board each of the four has a part [H96, the schematic]:

| Pad | The chip reads | The board's part there | What can go wrong |
|---|---|---|---|
| 0 | Low: the ROM's loader | The trackball's press, with a resistor of 100 kilohms to the supply | Nothing: it is the board's BOOT button |
| 46 | High with pad 0 low: neither a start nor the loader [H10, table 3-3] | A line of the keyboard's processor, with 4.7 kilohms to the parts' supply | With the parts' supply still up, the trackball held and RST pressed does not reach the loader [H96, issue 62 of the maker's repository] |
| 45 | High: the flash is fed 1.8 V, and this module's needs 3.3 V [H10, table 3-4] | The radio's interrupt line | RST pressed while the radio holds its interrupt and its supply is still up: the chip may not start until it is reset again |
| 3 | The source of the debug port's signals, on a chip whose eFuse asks for that | A sensor of the trackball | Nothing, since no eFuse of ours is programmed (section 33) |

**The two lines of the USB port do not read the pads**, and neither does the firmware's watchdog: both are resets of the chip's digital part [H60, table 7.1-1] (section 33). So `smlm` reaches the loader whatever the keyboard and the radio do, and section 33's first requirement holds here as on any board.

**When power comes up the parts' supply is off**, since nothing drives pad 10, and pads 45 and 46 are low by the chip's own pulls. So the entry by hand that does not depend on the parts is: switch the board off, hold the trackball down, and switch it on. The maker's page gives the same advice for a board that will not take a program [H96, `README.MD`, "Tips", 2]. The trackball with RST works where the parts' supply has fallen before RST is let go, which is a matter of how long the button is held and is seen on the board.

**What stays open** is the third row: a press of RST, or a fall of the supply, while the radio's interrupt stands. `Lora` clears an interrupt when it reads it, which makes the case short and does not remove it. What the chip does then, and whether the next reset mends it by itself, is seen on the board (tracker `tdeck_first_run`).

## The pads

Every pad of the module that the board uses [H96, the schematic; `examples/UnitTest/utilities.h`]. The names of the entries are this section's proposal and wait for the owner (tracker `tdeck_names`).

| Pad | The board's part | As the table offers it |
|---|---|---|
| 0 | The trackball's press, low when pressed; BOOT | `TRACKBALL_PRESS`, an input with the pull `up` alone |
| 3, 15, 1, 2 | The trackball's sensors for up, down, left and right, as the maker's test moves a pointer on the screen | `TRACKBALL_UP`, `TRACKBALL_DOWN`, `TRACKBALL_LEFT`, `TRACKBALL_RIGHT`, inputs |
| 4 | Half of the battery's voltage | `BATTERY`, an analog input |
| 18, 8 | The I2C bus inside the board, data and clock | `INSIDE`, a bus that admits the keyboard's address alone |
| 46 | A line from the keyboard's processor | Left out: the keyboard's firmware as read never drives it |
| 41, 38, 40 | The SPI bus: data out, data in, clock | `SPI` |
| 9 | The radio's select | `RADIO_CS`, an output that admits the end `high` |
| 13, 45, 17 | The radio's busy line, its interrupt line and its reset | `RADIO_BUSY` and `RADIO_DIO1`, inputs with the pull `none`; `RADIO_RESET`, an output |
| 12, 11, 42 | The screen's select, its line for data or command, and its backlight | Left out; the select is held high |
| 16 | The touch panel's interrupt line | Left out |
| 39 | The card's select | Left out; the select is held high |
| 5, 7, 6 | The speaker's amplifier: word select, bit clock, data | Left out |
| 48, 47, 21, 14 | The microphones' converter: its clocks and its data | Left out |
| 43, 44 | The socket beside the screen, with 3.3 V and ground | Left out until a kind is offered there |
| 10 | The peripherals' supply | The firmware's |
| 19, 20 | USB | The firmware's |
| 35, 36, 37 | The RAM outside the chip | Nobody's |

**The trackball** is four sensors of a magnetic field, one for each direction, and a contact under the ball. A sensor's output changes its level, either way, at each step of the ball in its direction [H96, `examples/UnitTest/UnitTest.ino:1131-1175`], and the press shorts pad 0 to ground. The four are inputs of section 13, with its watch: a message says that a pin changed, never how often, so a program counts one step for each change that it reads, and steps that come faster than it reads are merged. That is enough to move through a menu and too little to measure how fast the ball turns. The pulls that the sensors' pads admit are `up`, which the maker's software states, and `none`; which is right is in the sensor's data sheet, unread.

**The battery.** Two resistors of 100 kilohms, of one percent, halve the cell's voltage at pad 4, with a capacitor beside them [H96, the schematic, `BAT_ADC`]. A program doubles what `Analog.microvolts` answers (section 29). With USB plugged in and no cell, the reading is the charger's output. A single lithium cell lies between about 3.0 and 4.2 V, which is general knowledge of such cells and no figure of this board's.

**The socket** carries the two pads that the chip's first UART has at a reset, and no I2C by the maker's naming. On a Plus the receiver is on them.

**The speaker** is driven by a MAX98357A, a digital amplifier with a serial sound input, and **the microphones**, four on the schematic, by an ES7210 converter that is set up over I2C at address 0x40 and read over a second serial sound line. The maker notes that the trackball's press is of no use while the microphones are [H96, `README.MD`, "Tips", 1]. No kind carries sound, and none is designed here.

**The screen** is 2.8 inches, 320 by 240 pixels, with an ST7789 controller on the SPI bus [H96, `README.MD`, "News", 2; `examples/UnitTest/UnitTest.ino:925`; the schematic, connector P2]. Its reset is tied to the supply and has no pad. Its backlight has a driver, an AW9364, that takes pulses on pad 42 for sixteen levels [H96, `examples/UnitTest/UnitTest.ino:276-300`]; with nothing on that pad the backlight is off, so under this firmware the screen is dark. Its touch panel answers on the I2C bus, at 0x5D in the maker's own log [H96, `firmware/README.MD:118`]. This is a record for whoever designs graphics, and nothing more.

## The I2C bus

The bus joins three parts of the board and reaches no contact, so it has a name of the board's own and admits only the addresses that a program may ask (section 13, "The board's side"): `INSIDE`, and 0x55. The touch panel and the microphones' converter are admitted with the designs that use them. A program that names `I2C`, for a part that a person wires, is refused as on any board without such a bus, which is right: nothing can be wired to this one.

The keyboard and the converter lie behind two transistors that join them to the chip's side of the bus only while the parts' supply is on, and each side has its own resistors of 4.7 kilohms. The touch panel is on the chip's side.

**The controller** is this chip's, under the Zephyr port, and is read with its row, for what section 36 found of another chip: whether Zephyr's driver holds its caller, and what ends an exchange that a part holds up. Section 13's bound and cases are what it is held to.

### The keyboard

A second processor, an ESP32-C3 with a flash of its own, scans a matrix of five columns and seven rows and is a part on the bus at 0x55. Its firmware is the maker's, published in source [H96, `examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino`], and what follows is read from that source:

| The chip does | The keyboard |
|---|---|
| Reads one byte | Answers the character of the last key that was pressed since the last read, or zero. It holds one character: a key pressed before the last one was read replaces it |
| Writes 0x01 and a byte | Sets the brightness of the keys' own light, 0 to 255 |
| Writes 0x03, or 0x04 | Answers from then on five bytes, a column each with a bit for each row that is held; or characters again |
| Writes 0x20 to 0x23 with their frames | Takes a new firmware for itself, where it allows that ("Security") |

A character is the keyboard's own choice: the letter of the key, in capitals while a shift key is held, the key's symbol while the symbol key is held, 0x0D for Enter, 0x08 for the key that deletes, and a space. One round of its scan takes at least 35 ms, a millisecond for each of the 35 crossings, so two keys are at least that far apart. No register says what the part is, so a keyboard is known by its answer at the address alone.

**The library is `keyboard`**, with no C, on the vocabulary of section 37:

- `Keyboard.start keys` asks the address once, sets the mode of characters, and gives the value that `read` takes, or says that nothing answers.
- `Keyboard.read keyboard` asks once and answers `NONE`, a character, or the bus's failure. It may sleep while the exchange is out.
- **The queue is a mailbox.** A program that has other work gives the keyboard a process: the library supplies the function that asks every 20 ms and sends each key to the program as a message of the program's own choosing, by section 37's form for a process that tells. The mailbox holds the keys in their order and is bounded as every mailbox is; a key that finds it full is dropped, and the program's project file states the mailbox's size.

Asking every 20 ms loses no key that the keyboard scanned, since its scan is slower. What the pace costs is an exchange of one byte fifty times a second.

## The SPI bus

`SPI` is on the three pads that the maker's software takes (section 38, "The line of the project file"). Three parts are on it, each with a select: the radio, the screen and the card.

**What the board asks of section 38's bus is one thing, and it asks it of the board's file.** Section 38 knows the parts that are bound and leaves every other wired select to a resistor that whoever wires adds. Here the maker wired, and the schematic shows resistors at the card's lines, three for its four, and none at the radio's or the screen's select. A select that floats may read low, and its part then answers into another part's exchange or takes that exchange's bytes for commands of its own, and a radio has a command that sends. So the board's file turns on the pad's own pull at each of the three selects when it starts, and leaves it on: pads 9, 12 and 39. A select that a program's part is bound to is driven by the bus's driver, against which the pull does nothing. Nothing of section 38 changes, and no select has an entry only to be held.

Everything else is section 38's as it stands:

- **Each part's rate and mode are its own line's**, so the radio and a later screen need not agree.
- **The radio's busy line and the screen's line for data or command are the program's pins** (section 38, "A line that qualifies an exchange is the program's").
- **A packet of the radio's, at most 255 bytes, need not fit one room.** The radio takes its bytes at an offset that the command states, so a packet goes in as many exchanges as the board's room asks.
- **The parts' supply is on before the bus is configured**, by the firmware's start.

**A card that was never addressed** is the one case that this section cannot close. The card's specification is unread (section 38; tracker `spi_parts_unverified`), so what a card in the socket does with the clock and the bytes of the radio's exchanges while its select is high is not known here. The maker's software drives the three selects high and does nothing more before it uses the radio [H96, `examples/UnitTest/UnitTest.ino:865-875`]. A card in the socket while the radio works is seen on the board.

**The controller** is this chip's, read with its row for what could keep a transfer from its end (section 38, "What a controller supplies"), and the entry's figures, the room and the rates among them, are stated then.

## The radio

The radio is an SX1262 in a module, an HPD16A [H96, the schematic]. The chip has four lines beside the bus: the select; `BUSY`, which is high while the radio cannot take a command; `DIO1`, which rises when something that the program asked to be told has happened; and a reset. The maker's software sets the radio up through a library whose defaults feed the radio's oscillator from the chip's third line at 1.6 V and have its second line switch the antenna [H96, `lib/RadioLib/src/modules/SX126x/SX1262.h:47`; `SX126x.cpp:56`]; whether this module needs both is in its data sheet, unread, and the library's first run on the board decides. The maker has the board for 433 MHz and for 868 to 915 MHz, by the names of its two antenna sheets [H96, `datasheet/`], and without a radio.

**The library is `lora`**, with no C. It is handed four devices, the part on `SPI` and the three pins, and gives a program four things:

- `Lora.start (devices, region)` resets the radio, sets it up for the region's first channel and leaves it listening. It answers the value that the other functions take, or that no radio answers, which is also what a board without one says.
- `Lora.send (radio, packet)` sends once and answers when the packet has left, or why it was not sent.
- `Lora.read radio` answers the packet that came, or `NONE`.
- The program is told of a packet by the watch of the interrupt's pin (section 13), with a message of its choosing, and then reads.

**No wait of the library is without an end.** An exchange ends by section 38. The wait for the busy line is the one that no driver ends: the radio's data sheet bounds how long the line is high, and beyond a time well above that the library answers that the radio does not respond.

### What the law asks of a sender

A sender on these bands needs no license, on terms that differ by region. The terms bind whoever sends, and they are three: where, how strongly, and for how much of the time.

| Region | Band | Most power | How much of the time | Source |
|---|---|---|---|---|
| The European Union | 433.05 to 434.79 MHz | 10 mW radiated | A tenth | [H98, table B.1, row H] |
| | 863 to 865 MHz | 25 mW radiated | A thousandth | [H98, row K] |
| | 865 to 868 MHz, and 868.0 to 868.6 MHz | 25 mW radiated | A hundredth | [H98, rows L and M] |
| | 868.7 to 869.2 MHz | 25 mW radiated | A thousandth | [H98, row N] |
| | 869.4 to 869.65 MHz | 500 mW radiated | A tenth | [H98, row P] |
| The United States | 902 to 928 MHz, with a signal at least 500 kHz wide | 1 W at the antenna's socket, and 8 dBm in any 3 kHz | No limit | [H99, (a)(2), (b)(3), (e)] |
| | 902 to 928 MHz, with a narrower signal | 1 W over fifty channels or more | A sender changes its channel, and stays on one for at most 0.4 s in 20 s | [H99, (a)(1)(i), (b)(2)] |

The European rows are those of the standard's edition of 2018, which states the Commission's decision of 2017; later decisions were not read, and the library's row reads the one in force. They offer a second way, listening before sending, which this library does not take. The maker's examples send at 868.0 MHz with 22 dBm, 158 mW, which is above the 25 mW of that band [H96, `examples/UnitTest/utilities.h:62-88`].

**A region is a value of the library, and `start` takes one.** `Lora.eu868`, `Lora.eu433` and `Lora.us915` are the three whose texts were read. A region states its channels, each with its band's row of the table, and its first channel is where `start` listens. The value that `send` takes comes from `start` alone, so no program sends, or listens, without a region that it wrote down. There is no default and no region that means "anywhere": a program for a country whose rule is not in the table does not build, and the row is added when its text has been read.

**What the library holds a sender to**, for the region that the program named:

- *Where.* A channel is one of the region's. A program chooses among them and states no frequency.
- *How strongly.* The power is the band's most or less. The library counts the power at the chip's output as radiated; an antenna that gains more than a plain rod needs a lower figure, which the program states.
- *For how much of the time.* After a packet that was on the air for a time T in a band whose share is 1 in n, the library sends nothing in that band for n times T less T. A `send` before that answers how long is left. One time is remembered for each band, in the value that `start` gave. The time on the air is computed from the packet's length and the channel's settings by the formula of the radio's data sheet, a pure function.
- *In the United States* a channel is 500 kHz wide and fixed, the first row, so nothing hops.

**What it cannot hold.** The account lives in the value that `start` gave, so a process that starts again, or a board that is reset, begins with nothing owed, and a program that restarts in a loop while it sends passes its share (tracker `lora_share_over_a_restart`). The share is taken as a pause after each packet, which keeps a sender at its share over any long time and lets it be over by at most one packet's time within one interval of the rule. The standard's first part, which states that interval, was not read; the library's row reads it and keeps the pause or takes a sum over the interval instead. And the table is what a sender keeps. It does not make a board with an antenna equipment that was approved for sale, which is its maker's matter, nor does it know which country the board is in.

## What a program can do, in the order that the work allows

| A program | What it needs | Plan |
|---|---|---|
| Runs, loaded by `smlm run`, and says lines with `Log.line` | Section 33's rows; the board's first day; the board's files, with the supply on and the selects held; the owner's leave to replace the delivered firmware | E1.9, E1.10 |
| Reads the trackball | The five inputs in the board's table | T1.1 |
| Reads the battery | The analog kind on this chip, with its converter read in the chip's manual (section 29) | T1.2 |
| Reads the keyboard | The chip's I2C controller; the entry `INSIDE`; the library `keyboard` | T1.3, T1.4 |
| Sends and hears by radio | Section 38's kind (plan W1); the chip's SPI controller; the radio's data sheet, read; the library `lora` with its table; and a second board with the same radio for the test on the air | T1.5, T1.6, T1.7 |
| Reads the card | The card's specification, which the owner's answer opens (tracker `spi_parts_unverified`) | None |
| Plays or records sound | A kind for serial sound, which is not designed | None |
| Draws on the screen | The owner's code for graphics | None |

### Two programs

The names are this section's proposal, and each library's row settles its signatures against section 37's vocabulary.

**What is typed appears on the computer**, a line at each Enter.

```toml
libraries = ["keyboard"]

[devices]
keys = { at = "INSIDE", address = 0x55 }
```

```sml
(* Says each line that is typed on the board's keyboard, at its Enter key. *)
fun run (keyboard, line) =
  case Keyboard.read keyboard of
    Ok (SOME #"\r") => (Log.line line; run (keyboard, ""))
  | Ok (SOME key) => run (keyboard, line ^ String.str key)
  | Ok NONE => (Process.sleep (Time.fromMilliseconds 20); run (keyboard, line))
  | Err _ => Log.line "the keyboard stopped answering"

fun main ({keys : I2c.device}, _) =
  case Keyboard.start keys of
    Ok keyboard => run (keyboard, "")
  | Err _ => Log.line "no keyboard answers"
```

**Two boards send each other a word.** The same program is loaded onto both, and each logs what it hears.

```toml
libraries = ["lora"]

[devices]
radio = { at = "SPI", select = "RADIO_CS" }
busy = { at = "RADIO_BUSY", pull = "none" }
told = { at = "RADIO_DIO1", pull = "none" }
reset = "RADIO_RESET"
```

```sml
(* Sends "ping" twice a minute and says every word that it hears. *)
datatype message = Tick | Heard

fun run (link, inbox) =
  ( case Process.receive inbox of
      Tick => (case Lora.send (link, "ping") of Ok () => () | Err _ => Log.line "not sent")
    | Heard =>
        ( case Lora.read link of
            Ok (SOME word) => Log.line ("heard " ^ word)
          | Ok NONE => ()
          | Err _ => Log.line "the radio failed" )
  ; run (link, inbox) )

fun main ({radio : Spi.device, busy : Pin.input, told : Pin.input, reset : Pin.output}, inbox) =
  case Lora.start ({radio = radio, busy = busy, reset = reset}, Lora.eu868) of
    Err _ => Log.line "no radio answers"
  | Ok link =>
      ( Process.watch (told, inbox, Heard)
      ; Process.sendEvery (inbox, Time.fromSeconds 30, Tick)
      ; run (link, inbox) )
```

The region is the one word that a person in another country changes, and the program does not build without it.

## What is on the board as delivered, and the way back

The board comes with a firmware of its maker's at the start of flash. Which one the owner's board has is seen when it is plugged in: the maker publishes a factory firmware of 16,711,680 bytes that is written at address 0, an earlier test firmware, and a build of a mesh radio program that some boards are sold with [H96, `firmware/README.MD`]. The keyboard's processor has a firmware of its own, which nothing of ours writes.

**Our firmware takes the start of flash, as section 33 has it, and replaces the maker's.** Whether it may is the owner's (tracker `esp32_s3_replaces_delivered_software`), and yes is recommended: the way back is one file, by a loader that no write of flash removes.

**The way back** is the maker's factory file, written at address 0 through the ROM's loader with the command line that the maker's page gives [H96, `firmware/README.MD:65-70`; the file's SHA-256 is in H96]. The board's page states it, and one step before the first installation: to read the board's flash out with Espressif's tool and keep the file, since the maker's published file may be another version than the one that the board came with. `smlm` has no command that copies a flash (section 33), so that step is a person's.

**The first installation** needs the loader by hand where the delivered firmware answers on the chip's other USB controller, which the maker's page says of the mesh radio program [H96, `firmware/README.MD:7`]: the trackball held while the board is switched on ("The strapping pads"). After it, no button is needed.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| No part of the board is driven while it has no supply, and no program orders the supply | The firmware's start turns the switch on before any device is configured, and no entry has pad 10 | An entry for the pad; a start that configures a bus first | A test of the board's table: no entry on pad 10. On a host, the start's order over recorded pads. Seed: an entry `POWER` on the pad, which the test refuses |
| At most one part of the SPI bus listens, whichever parts a program names | Section 38 for the bound parts; the pad's pull for the others | A select with no pull; a pull turned off by a pin's configuration | On a host, the bus's cases over this table with one part bound: the other two selects read high at every edge of the clock. Seed: the pull of the screen's select left out |
| No program sends by radio without a region, outside the region's channels, above its band's power, or sooner than its band's pause | The value that `send` takes comes from `start` with a region; a channel is one of the region's; one function computes the pause | A `send` that takes a frequency; a pause computed from a shorter packet | The library's cases over a scripted radio: every command that sets a frequency or a power, and every command to send, against the region's rows. A program that calls `send` without `start` does not build. Seeds: the pause halved; a channel outside its band in the table |
| A program reaches the keyboard on the bus inside the board, and no other part there | The entry admits 0x55 alone, and the loader judges it | A wider range in the table | The table's test, and a load that asks for 0x40, refused |

## Concurrency and failure

Nothing here adds a context to section 33's. The keyboard's process and the program's are processes of section 12, and the radio's interrupt reaches a program as a watch's message.

| Failure | What happens | What the program or the person sees |
|---|---|---|
| No keyboard answers at 0x55 | `Keyboard.start` answers so | The program's own line; on a Pro, the installation's page |
| The keyboard is reset under a program, or answers late | A read answers the bus's failure, or `NONE` | The program starts the keyboard again, as section 37 has it for any part |
| A key comes while the program's mailbox is full | The key is dropped by the keyboard's process | Nothing, unless the program counts; the mailbox's size is the project file's |
| The board has no radio, or the radio does not lower its busy line | `Lora.start` or the call answers that the radio does not respond | The program's own line |
| A `send` comes before the band's pause is over | Nothing is sent | The call answers how long is left |
| A packet is damaged on the air | The radio's own check drops it | Nothing arrives |
| The program ends while a packet is on the air | The exchange on the wire finishes (section 38); the radio ends the packet by itself and is reset by the next `start` | Nothing |
| RST is pressed while the radio's interrupt stands | The chip may read the wrong voltage for its flash | The board may need RST once more ("The strapping pads") |

## Security

Section 33's holds: whoever may open the serial port has the whole chip.

**A program can do to the keyboard what the bus lets it say.** It can set the light and the mode, which the next `start` sets back. The maker's firmware of 7 December 2026 also takes a new firmware for the keyboard over the bus, checked against a digest that the sender supplies, and only within two minutes of a start of the keyboard at which a key was held down [H96, `Keyboard_ESP32C3.ino:14-30`]. Under this firmware the keyboard starts whenever the board does. So a program that a person loaded can replace the keyboard's firmware if a key was held while the board started, and the keyboard is then mended through its six contacts beside the RST button, with a serial adapter. The table cannot narrow this: it admits an address and not the bytes sent to it. It is a residual (tracker `tdeck_keyboard_update_window`), and the board's page says not to hold a key while the board starts. A keyboard with the maker's firmware of June 2025, the one published as a file, has no such command.

**A program can send by radio whatever the library lets it**, and a program that uses `Spi` itself, without the library, can command the radio as it likes: the region's table binds the library's caller and nobody else. That is section 37's layering, in which a kind gives raw access, and the law's terms stay the sender's own.

**What comes by radio is untrusted bytes.** `Lora.read` hands a program a packet that anyone in range may have sent, and what a program logs of it reaches a terminal through the escaping funnel (section 39).

## What the emulator shows, and what only the board does

Espressif's emulator runs the chip's ROM and has no model of this board: no keyboard, no radio, no switch, and no USB (section 33).

| Shown | Where |
|---|---|
| The firmware's start, the loader's dialogue with a flash of this board's size, `smlm run` and `smlm stop` | The emulator, by section 33's rows |
| The board's table, the start's order of supply and buses, the selects' pulls | A host, over recorded pads |
| The keyboard's library and the example | A host, over section 13's fake, with a part at 0x55 that answers as the maker's source has it: one character once, then zero |
| The radio's library, the regions and the pauses | A host, over section 38's fake, with a scripted radio that takes the commands and moves the busy line; the table and the time on the air as pure functions |
| The chip's I2C and SPI controllers | A host, over a model of each block written from the chip's manual, as sections 36 and 38 do |
| Which T-Deck it is, and what it was delivered with | The board |
| Each way into the loader by hand, and what RST does with the parts' supply up | The board |
| What a reset does to the parts' supply and to each part's state | The board |
| That the keyboard answers as its source reads, at the pace of the library | The board |
| That the radio starts with the oscillator's and the antenna's settings, and that two boards hear each other | Two boards |
| A card in the socket while the radio works | The board |
| The parts' current with the supply on | The board |

## Verification

Each passing case is paired with a seeded fault that proves the code under test ran. The rows of "Invariants" name theirs; these are the cases that no row has.

- **The table**, on a host: each entry against the pad of the maker's table of pins; the pulls that each input admits; the firmware's pads refused to every request. Seed: the trackball's press admitted as an output.
- **The keyboard**, on a host: the example's image over the fake. Keys typed at the scripted part appear as the line at Enter; a part that answers nothing is reported once; a key behind a full mailbox is dropped and the next one arrives. Seed: a read that takes zero for a character.
- **The radio**, on a host: `start` against a scripted radio that is absent, one that never lowers its busy line, and one that answers; a packet longer than the room, in two exchanges at the right offsets; the example's two images against each other through a scripted air. Seeds: the busy line not awaited; the second exchange at offset zero.
- **The regions**: each row of the library's table against the figures of this section's table, by a test that reads both from one place in the library's source; the pause for the shortest and the longest packet of each band. Seed: a band's share changed from a hundredth to a tenth.
- **On the board alone**: the list of "What the emulator shows", which tracker `tdeck_first_run` has.

## Costs

| Path | Work | Least possible | Counting test |
|---|---|---|---|
| A key read | One exchange of one byte on I2C, and one sleep where the outcome is not there yet | The same; an interrupt line would spare the exchanges that find nothing, and the keyboard's firmware drives none | The exchanges of the example over the fake, for ten keys: one for each poll and none more |
| A packet sent | The commands that set the channel only where it changed; the packet in one exchange for each room; one command to send | The same | The exchanges of a `send` over the scripted radio, for a packet of one room and of two |
| The parts' supply on | The parts' current for as long as the board is on. Unmeasured | The supply on only while a part is in use | The board's record |
| A program that names no part | Nothing of the keyboard, the radio or their libraries in its image or its memory (sections 37 and 38) | The same | Section 37's and section 38's counting tests |

## Alternatives considered

- **The supply as a pin of the program's.** It saves the parts' current while no program wants them. Rejected: a pin has one holder, so two libraries could not both have it, and every program would have to turn it on before its bus is configured, which the engine does before any program runs.
- **The supply turned on by the first device that needs it and off by the last.** A count across kinds, in the board's file or the engine, for a saving that nobody asked for on a chip that never sleeps.
- **The three selects driven high by the firmware as outputs**, as the maker's software does. It holds harder than a pull. Rejected for the first build: a pad that the firmware drives is a unit of the firmware's, which admits no binding, and the radio's select must be bindable. It comes back for the screen's and the card's selects alone if the board shows that a pull does not hold them.
- **A binding of policy for each select** (section 38). It keeps other apps off a pad and touches nothing, so it does not hold a select high, and the ready-made firmware has no policy of a maker's.
- **A kind for the keyboard, with its poll in the firmware.** One kind and one driver for one board's part, where a process of the program does the same. It comes back if the board shows that the process misses keys beside one that computes.
- **A bus named `I2C`.** The maker's own table of pins calls these two pads the board's I2C. Rejected by section 13's rule for a bus that reaches no contact: its range of addresses is what keeps programs from the parts that no design covers, and a name of the board's own says that nothing can be wired there.
- **A default region**, or a region that sends at the least power of every table. The first sends unlawfully somewhere. The second is no rule's row: the bands differ, so there is no channel that every region admits.
- **The share kept as a sum over the last hour.** It lets a program send a burst and then rest. Rejected for the first library: a list of packets to remember where one time is enough, and an interval that the unread part of the standard states.
- **The radio's library in C**, or the published one linked in. It knows a part's data sheet and needs no deadline shorter than a process's turn, so it is a library by section 37's rule, and the runtime links no library of another's.

## Risks and open questions

- **The owner's:**
  1. *Whether SMLMicro's firmware may replace the maker's on this board* (tracker `esp32_s3_replaces_delivered_software`). Recommended: yes.
  2. *The names* of this board's entries (tracker `tdeck_names`). Recommended: those of "The pads".
  3. *Where the board's radio is to send*, which names the region of the examples and of the test on the air, and which of the maker's two radios the board has (tracker `tdeck_radio_region`).
- **Nothing here was seen on a board.** The first day settles which T-Deck it is, the ways into the loader, the strapping pads under RST, what a reset does to the parts, and whether the selects' pulls hold (tracker `tdeck_first_run`).
- **The parts' data sheets are unread** but for the chip's: the radio's commands, the time that its busy line may last and its formula for the time on the air are taken from a published library, and the module's oscillator and antenna switch from the maker's use of it (tracker `tdeck_parts_unread`). The library `lora` is written only against the radio's data sheet.
- **The regions are two**, and the European one is read in an edition of 2018. Every other country's rule is read before its row exists; the decision in force in the European Union and the first part of the standard, with the interval of a share, are read before the library is written (tracker `tdeck_parts_unread`).
- **The keyboard's firmware may differ from the source that was read.** A board made before that source's last change answers the same reads; what else it does is seen on the board.
- **A second board for the test on the air** is not at hand: any board with the same radio in the same band serves.
