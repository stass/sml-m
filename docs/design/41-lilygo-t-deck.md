# 41 LilyGO T-Deck

## Decisions every reader needs

- **The board is section 33's chip and port, and the first ESP32-S3 board that SML/M runs on.** The loader, the slot, the watchdog, the stack and the installation are section 33's. This section has the board: its pads, its parts, and what a program can do with them.
- **The first version is small.** A program says lines on the computer, reads the trackball, the battery and the keyboard, draws on the screen, plays tones, and records speech and plays it; that much is in 0.1. It hears the radio, which follows 0.1. It does not send by radio. The card, whose socket is empty here, and the receiver of positions of the Plus follow 0.1 too, and this section leaves them out.
- **One function of the board's file, its start, runs before the engine exists and returns with the parts supplied and the bus's selects in place.** No entry of the table reaches the supply's pad, so no program orders power. What the pads do before that function runs is the board's own circuit, of which this section claims nothing: each such matter is a named case of the board's first day.
- **Every select that is wired to the SPI bus is driven high from the start on, whichever parts a program names**, and low only in an exchange of its own part. The start drives all three; the bus's driver takes over the select of a part that a program names; and an entry of a select is a part's select and nothing else, so no program can hold one low. Nothing rests on the strength of a pad's own pull.
- **Nothing is written to the board before a full copy of its flash is on the owner's computer and the loader has been entered by hand.** The first day has two parts, and the first only reads.
- **The board has two radios.** `RADIO` is the chip's own Bluetooth, for messages and voices between boards ("Bluetooth"). The other is for a long way, has no name of its own in the table, and is what "the radio" means in the rest of this section.
- **The radio listens in one region, `us915`, and the library has no function that sends.** A region is what the library asks of its caller, and no wall of the system. Sending comes when its signal has evidence under the rule.
- **The keyboard is a second processor that answers one character at an I2C address, and it loses keys.** No program can replace its firmware, because an exchange on its bus has less room than the frame that opens such an update.
- **The screen has three entries here, and its library is section 44's**: its select as a part's, its data or command line, and the backlight, which is on at full or off. It is dark until a program lights it. Section 20 has the owner's answers of 26 and 28 December 2026 on graphics.
- **The speaker is one entry, `SPEAKER`, of section 49's kind, and no program makes it louder than its port allows.** The port holds every level to a quarter of the full scale, since the loudspeaker's power is stated nowhere and no pad turns the amplifier down.
- **The microphones are one entry, `MICROPHONE`, of section 53's kind.** One of them is heard. No light shows that the board listens, so a program says it on the screen: that is a rule for who writes one, and nothing enforces it.
- **This section is written for the plain T-Deck.** The Plus is the same board with a receiver for satellite positions; the Pro is another board.

## Context and requirements

The project owner has a T-Deck Plus and no Matrix Portal S3 (section 20), so this is the board on which section 33 is first seen. The owner's answers: SML/M's firmware may replace the delivered one; the radio is for the United States; there is no second board with such a radio for now.

**Evidence, and its limit.** What this section claims was not seen on a board; the few things that the owner's board has shown are in tracker `tdeck_first_run`. The pads and parts are read from the maker's schematic of 1 June 2023, its table of pins, its examples and the source of the keyboard's firmware [H96]; the chip's pads at a reset from its data sheet and manual [H10; H60]; the module's flash voltage from the module's data sheet [H101]; the rule for a sender in the United States from its text [H99]. Unread: the data sheets of the radio chip and its module, which their publishers' pages do not give to a plain request, and those of the trackball's sensors, the touch panel and the microphones themselves, of which a sister type's was read (tracker `tdeck_parts_unread`). What rests on those says so.

**Requirements.** A person with this board types on it and sees the keys on the computer, reads the trackball and the battery, and, after 0.1, hears a packet by radio, each with a program of some ten lines and no C. Nothing that a program does keeps `smlm` from the board (section 33). Nothing replaces what the board is delivered with before a copy exists that puts it back.

Left out: the screen's touch panel; the card (section 38); the chip's own radio (section 33); the receiver of the Plus; sending by radio, every region but one, and a sender that changes its channel (trackers `lora_send_us915`, `lora_regions_not_built`).

## Which T-Deck

The plain T-Deck has a color screen above a keyboard, with a trackball between them. The Plus is the same board with a receiver for satellite positions on the two pads of the plain board's socket [H96, `README.MD`, "News"], and takes the same firmware, since the table leaves those pads out. The Pro has a screen of electronic paper and no trackball, and is another board: its pads have other parts, and its address 0x55 is a battery gauge [H97, `examples/factory/utilities.h`; `README.md`]. A Pro takes none of this section's, since the T-Deck's firmware would drive pads that are wired otherwise.

Over USB nothing tells the three apart: each shows the chip's own USB device, and the ROM's loader names the chip and no board. Nothing checks the model. The installation's page says which board the file is for, and the first day begins with the model, by the eye.

## The board

The chip is in a module, an ESP32-S3-WROOM-1, with 16 MB of flash and 8 MB of RAM outside the chip [H96, `schematic/schematic.pdf`; `boards/T-Deck.json`]. That RAM takes pads 35 to 37 and is not used (section 33). The USB socket is wired straight to the chip's two USB pads, so the console and the two lines of section 33 are this board's as they stand. A button, RST, is on the chip's enable pad. A slide switch joins the cell or the USB supply to the board's supply, from which a converter makes the chip's 3.3 V. The board has no light that a program can set.

`spec/slot` and the installation take from this board a flash of 16 MB and the mode in which the ROM reads it. The maker's command line and the maker's board file state different modes [H96, `firmware/README.MD:68`; `boards/T-Deck.json`], so the row has the one with address and data on two lines, which a part with four lines reads in as well.

### The parts' supply

One transistor switches two supplies at once [H96, the schematic, Q7, Q4 and Q6]:

| Supply | What it feeds |
|---|---|
| 3.3 V for the parts, behind the switch | The keyboard's processor; the radio's module; the card; the trackball's sensors; the microphones' converter; the backlight's driver; the resistors at the keyboard's line to pad 46, at the parts' side of the I2C bus, and at the clock and the two data lines of the SPI bus |
| The board's supply, behind the switch | The speaker's amplifier, and the divider at which the chip measures the battery |
| 3.3 V, always | The chip's module; the screen's logic; the touch panel |

**Pad 10 is one of the switch's inputs, and not the only one.** A second net, `TP_EN`, turns the same transistor on. Capacitors raise it for a time when the chip's 3.3 V rises and when the parts' supply rises, and a transistor raises it at an edge of the touch panel's interrupt line [H96, the schematic, the boxes marked as changes]. So the parts can have supply before any firmware runs, and may keep it for a time after pad 10 is let go. For how long is not on the schematic.

**The start.** The board's file has one function that runs before the engine exists. When it returns:

- pad 10 is driven high, and stays so for as long as the firmware runs;
- the parts' supply has had the time to settle that the board's file states;
- the selects of the screen, the radio and the card are driven high, and the backlight's pad low, which is how the maker's software turns the backlight off [H96, `examples/UnitTest/UnitTest.ino:276-300`];
- the microphones' converter has been told to rest, over the two lines of the bus inside the board, which are let go again. No other pad of a bus has been configured or moved.

Zephyr's driver of the pads turns an output on before it sets its level [H62, `drivers/gpio/gpio_esp32.c`, `gpio_esp32_config`], so the port sets the level first, for every pad on this chip.

Its order follows two rules. A pad is driven high only toward a part that has supply, since a pad that is driven into a part without supply feeds that part through its input; so the selects of the radio and the card wait for the settling time. And a bus is configured or moved only after the parts have supply: the start's own word to the converter waits for the settling time, and the engine, which configures devices, does not exist until the start has returned.

**No entry of the table names pad 10**: the table has the firmware's pads as a unit of the firmware's, whose pads no program is given (section 13). A pad that a program held would be a pin with one holder (section 13), which the keyboard's program and the radio's would both need, and whose order against a bus's configuration every program would have to get right. With the start none of that can be written. Its cost is the parts' current whenever the board is on, unmeasured; the chip never sleeps on this port (section 33), so the saving that the switch was made for is not taken in any case.

**What the start does not reach.** From the moment that power comes up or the chip is reset until the start runs, the pads are as the chip's reset leaves them: the selects of the radio and the screen have no pull, each with a low glitch of some 60 microseconds while power comes up [H10, tables 2-1 and 2-2], and the parts may have supply through `TP_EN`. A select can be low in that time. No clock moves then, so no part is given a whole command, and `Lora.start` resets the radio by its own line before its first command. What the board does in that time is a case of the first day and no claim here.

**A reset lets pad 10 go.** The supply does not fall far enough to restart the keyboard's processor at a reset by the port's lines: it acknowledged at once after each of twelve (`records:measurements/2026-12-31-loads-resets-and-the-watchdog-on-a-t-deck.md@5561176`), where by its maker's source a start of its own keeps it silent for half a second ("The keyboard"). What the supply does, and at the other resets, is not seen. A library assumes neither a part that was reset nor one that was not: `Lora.start` resets the radio, and `Keyboard.start` sets the keyboard's mode.

### The strapping pads

The chip reads four pads at a reset of the whole chip, and at no other: when power comes up, when the RST button is let go, at a reset by its super watchdog, and at one by its detector of a low supply where that is set to reset the whole chip [H10, 3; H60, table 7.1-1 with its notes, and 8]. On this board each of the four has a part [H96, the schematic]:

| Pad | The chip reads | The board's part there | What follows |
|---|---|---|---|
| 0 | Low: no start from flash | The trackball's press, with 100 kilohms to the supply | It is the board's BOOT button |
| 46 | With pad 0 low. Low: the ROM's loader over USB or UART. High: no loader over USB, and a download over SPI where pad 1 is high and pad 2 low [H60, table 8.2-1] | A line of the keyboard's processor, with 4.7 kilohms to the parts' supply | While the parts have supply, that resistor overrules the chip's own pull of some 45 kilohms, the pad reads high, and the trackball held at a reset does not give the loader [H96, issue 62 of the maker's repository]. Pads 1 and 2 are sensors of the trackball |
| 45 | The flash's voltage, on a chip whose eFuse leaves that to the pad | The radio's interrupt line | Nothing, on the module that the maker's files state: a WROOM-1 with RAM beside its flash has the voltage fixed by an eFuse from the factory [H101, 8]. The first day confirms the module; on another, RST while the radio holds its interrupt could select the wrong voltage |
| 3 | The source of the debug port's signals, on a chip whose eFuse asks for that | A sensor of the trackball | Nothing, since no eFuse of ours is programmed (section 33) |

**The two lines of the USB port do not read the pads**, and neither does the firmware's watchdog: both are resets of the chip's digital part [H60, table 7.1-1] (section 33). So `smlm` reaches the loader whatever the keyboard and the radio do, and section 33's first requirement holds here as on any board.

**By hand, no way into the loader is known to work every time.** When the board is switched on, `TP_EN` gives the parts supply before any firmware runs, so pad 46 can be high at the moment that the chip reads it. The maker gives two procedures, the trackball held while USB is plugged in and the trackball held while RST is pressed, and for a board on which they fail, the removal of the resistor at pad 46 [H96, `README.MD`, "Tips", 2 and 4; issue 62]. The person who reported the failure got in by holding pad 46 to ground with a wire. Which of these works on the owner's board, and how often, is the first thing that the first day settles, and nothing is written before one has worked.

## The pads

Every pad of the module that the board uses [H96, the schematic; `examples/UnitTest/utilities.h`].

| Pad | The board's part | As the table offers it |
|---|---|---|
| 0 | The trackball's press, low when pressed; BOOT | `TRACKBALL_PRESS`, an input with the pull `up` alone |
| 3, 15, 1, 2 | The trackball's sensors for up, down, left and right | `TRACKBALL_UP`, `TRACKBALL_DOWN`, `TRACKBALL_LEFT`, `TRACKBALL_RIGHT`, inputs |
| 4 | Half of the board's supply behind the switch | `BATTERY`, an analog input |
| 18, 8 | The I2C bus inside the board, data and clock | `INTERNAL`, a bus that admits the keyboard's address alone |
| 41, 38, 40 | The SPI bus: data out, data in, clock | `SPI` |
| 9 | The radio's select | `RADIO_CS`, a part's select alone |
| 13, 45, 17 | The radio's busy line, its interrupt line and its reset | `RADIO_BUSY` and `RADIO_DIO1`, inputs with the pull `none`; `RADIO_RESET`, an output |
| 12 | The screen's select | `SCREEN_CS`, a part's select alone |
| 11 | The screen's line for data or command | `SCREEN_DC`, an output with the end `hold` |
| 42 | The backlight | `BACKLIGHT`, an output with the end `low` |
| 39 | The card's select | The firmware's, driven high |
| 7, 5, 6 | The amplifier's clock of the bits, its clock of the words, and its data | `SPEAKER`, an output of samples |
| 10; 19, 20 | The parts' supply; USB | The firmware's |
| 48, 47, 21, 14 | The microphones' converter: the clock that it works by, the bits' clock, the words' clock, and its data | `MICROPHONE`, an input of samples |
| 46; 16; 43, 44 | The keyboard's line; the touch panel's interrupt; the socket, which on a Plus has the receiver | Left out |
| 35, 36, 37 | The RAM outside the chip | Nobody's |

**The trackball** is four sensors of a magnetic field, one for each direction, and a contact under the ball. A sensor's output changes its level, either way, at each step of the ball in its direction [H96, `examples/UnitTest/UnitTest.ino:1131-1175`], and the press shorts pad 0 to ground. The four are inputs of section 13, with its watch: a message says that a pin changed, never how often, so a program counts one step for each change that it reads. Steps that come faster than it reads are merged: an odd number of them reads as one step, and an even number as none, since the level is then what it was. The sensors' pads admit the pulls `up`, which the maker's software states, and `none`; which is right is in the sensor's data sheet, unread.

**The battery.** Two resistors of 100 kilohms halve the board's supply behind the switch at pad 4 [H96, the schematic, `BAT_ADC`]. That supply is the cell's voltage while the board runs from the cell, and the USB supply less a diode's drop while a cable is plugged in. A program doubles what `Analog.microvolts` answers (section 29) and knows the cell's voltage only without a cable.

**The screen** is an ST7789 on the SPI bus with a glass of 240 columns and 320 rows, all of the chip's memory, mounted on its side, so it is 320 dots wide and 240 high after a quarter turn. Its reset has a resistor and a capacitor of its own and no pad, and its touch panel is on the I2C bus [H96, the schematic]. The maker's setup of its display library states the clock, 40 MHz, the order of red, green, blue, and colors that are inverted, the last with a note that a first series of the board needed it [H96, `lib/TFT_eSPI/User_Setups/Setup210_LilyGo_T_Deck.h`; `lib/TFT_eSPI/TFT_Drivers/ST7789_Init.h:213`; `examples/UnitTest/UnitTest.ino`, `setRotation( 1 )`]. CircuitPython's file for the board has the same but for the order, which it states as blue first [D3]. The maker's is right: on a T-Deck Plus a picture with a named color in each corner stands upright with every color its own, at 40 MHz and with no stripe at an edge. Each figure is one word of `Screen.tdeck` (section 44), for a series that differs.

**The backlight** has a driver that holds each of the panel's four rows of LEDs at one current. Its input takes pulses, each a step down of sixteen, and *a level that stays high is the highest step*: 20 mA a row, 23.5 at most, for as long as it stays [D4, "Detailed Functional Description", table of electrical characteristics]. Low for 2.5 ms turns it off, and it has a resistor of its own to low, so a pad that is let go is dark. So an output that is high or low is the whole screen lit at full, or dark, as the maker's own programs have it by default, and nothing is driven wrongly. What the other fifteen steps need, pulses under half a millisecond, no kind makes, and a PWM wave on this pad would be read as steps, so the entry is a plain output. At full the light takes at most 94 mA from the parts' 3.3 V, which with the chip at work is under half of the 500 mA that a USB port gives; what the board's charger takes beside it is its maker's figure and unread.

## The I2C bus

The bus joins three parts of the board and reaches no contact, so it has a name of the board's own and admits only the addresses that a program may ask (section 13, "The board's side"): `INTERNAL`, and 0x55. A program that names `I2C`, for a part that a person wires, is refused as on any board without such a bus, which is right: nothing can be wired to this one.

The keyboard and the microphones' converter lie behind two transistors that join them to the chip's side of the bus only while the parts have supply. The chip's side has one resistor of 4.7 kilohms at each line and the parts' side two, some 2.35 kilohms together where both are fitted [H96, the schematic]. The controller is this chip's, with section 33's driver, and the bus runs at 100 kHz, the rate that the keyboard's firmware states for its side [H96, `Keyboard_ESP32C3.ino:297`].

**The lines hold to the bus's figures at 100 kHz.** Whoever pulls a line low sinks what all three resistors give, 1.9 mA at 0.4 V, where every part on such a bus sinks 3 [H86, table 10] and the chip 28 [H10, table 5-4]. Once a line has risen so far that its transistor no longer joins the two sides, each side rises by its own resistors: within the 1 µs that the bus allows [H86, table 11] the chip's side may have 250 pF and the parts' side 500. Each has two or three parts and some centimeters of trace. What the transistors add, a few ohms, is of a data sheet that was not read.

**An exchange on this bus has room for 8 bytes**, where the controller would have 30 (section 33). The keyboard takes two and gives five. "Security" says why the room is no larger, which the build checks.

### The keyboard

A second processor, an ESP32-C3 with a flash of its own, scans a matrix of five columns and seven rows and is a part on the bus at 0x55. Its firmware is the maker's, published in source [H96, `examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino`], and what follows is read from that source. Which firmware the owner's keyboard has is not known, and nothing here rests on it.

| The chip does | The keyboard |
|---|---|
| Reads one byte | Answers the character that it holds, or zero. It holds one character |
| Writes 0x01 or 0x02, and a byte | Sets the brightness of the keys' own light, or the brightness that a pair of keys turns it on with |
| Writes 0x03, or 0x04 | Answers from then on five bytes, a column each with a bit for each row that is held; or characters again |
| Writes 0x20 to 0x23 with their frames | Takes a new firmware for itself, where it allows that. The frame that opens it is 41 bytes in one write |

A character is the keyboard's own choice: the key's letter, in capitals with a shift key, its symbol with the symbol key, 0x0D for Enter, 0x08 for the key that deletes, 0x0C for one pair of keys, and a space.

**It loses keys, and no library mends that.** The keyboard has one place for a character: of two keys that one round of its scan finds it keeps the later, a space with a shift key held is the zero that says no key, and a key that comes before the last was read replaces it. A round takes at least 35 ms, and a program's turn and the bus add their own delays.

**It needs time after it gets supply.** Its firmware reads its keys for half a second at its start, and the maker's own program waits that long before it first asks [H96, `Keyboard_ESP32C3.ino:318`; `examples/Keyboard_T_Deck_Master/Keyboard_T_Deck_Master.ino:57-58`].

**The library is `keyboard`**, with no C, on the vocabulary of section 37 and in the two layers of section 45. The part is `Keyboard.tdeck`, a second name of `I2c.device`. The first program is section 45's, over `Keyboard.key` alone.

- `Keyboard.key : tdeck -> char` waits for the next character, without end, and gives it. It starts the keyboard at every call, by `start`, so what mode another program left does not count, and then asks by `read` every 20 ms. At an `Err` of either it says what `explain` makes of it, once in the call, sleeps a second and begins again at the start; so a keyboard that is silent or loses its supply costs one line, and the call goes on when it is there. The command leaves the character that the keyboard holds [H96, `Keyboard_ESP32C3.ino:163-167`], so one that was typed between two calls, or before the program, is the next one given. One in an exchange that failed is lost.
- `Keyboard.start : tdeck -> (started, error) result` writes the command for characters, which sets the mode and whose acknowledgment is the keyboard's answer, since an exchange of no bytes is no exchange (section 13). `Ok`: the keyboard has acknowledged it. It repeats a write that failed, 20 ms later, until two seconds have passed, since a keyboard that is starting is silent or holds the bus; a bus that never lets go holds it longer (section 37). How long a keyboard takes to answer after a cold start is not measured (tracker `tdeck_first_run`). `Err NoAnswer`: at the last write the keyboard did not acknowledge. `Err Bus`: the bus failed, or did not end the exchange in its time.
- `Keyboard.read : started -> (char option, error) result` asks once. `Ok (SOME key)`: the character that the keyboard held, which it holds no longer. `Ok NONE`: it held none, or a byte above 127, which no text takes. Such a byte is a press and no failure: for a capital the maker's source takes 32 from the key's character without asking whether it has one, so a shift key with the microphone's key gives 0xE0 [H96, `Keyboard_ESP32C3.ino:527-555`]. An error for it would tell a person whose keyboard works to switch the board off and on, and would have the keyboard started again for one press; as `NONE` the press does nothing, as a space with a shift key held does. `Err Unexpected`: the reply was not one byte. The other errors are `start`'s. With `Bus` a key can be lost. After each the keyboard is started again.
- `Keyboard.explain : error -> string` says what a person can do about a failure, as `Screen.explain` does (section 44).

The errors are `Registers.error`, section 37's for a part on an I2C bus. A key that was typed before `start` is the first that `read` gives. The byte 0x04 is the only one that the library sends, so none of its writes begins with 0x20 to 0x23 ("Security").

**`key` waits for a person, which no driver bounds**, so it is for a program whose one job is the keys (section 45). A program with other work asks by `read`, which never waits for a key.

Either asks every 20 ms, which is faster than the scan, and gets what the keyboard still holds. What that loses at the pace of typing is counted on the board and stated on the board's page. A process that asks for a program and sends each key as a message (section 37) is written when an example has other work beside reading keys.

## The SPI bus

`SPI` is on the three pads that the maker's software takes (section 38, "The line of the project file"). Three parts are on it, each with a select: the radio, the screen and the card. The entry has a place for each, and a room of 256 bytes, as every board's. The maker wired a resistor to the parts' supply at the clock and at each data line, and none at any select [H96, the schematic, R3 to R5].

**Each select is driven, at every edge of the clock, whoever is bound.** The start drives all three high, once the parts have supply, and nothing lets one go after that:

- *A part that a program names.* The bus's driver takes its select with the level high, lowers it for the part's own exchange, and leaves it high at the end (section 38, "The select pad").
- *A part that no program names.* Its select stays as the start left it. A pad that no app is bound to is touched by nothing in the engine.
- *A program that asks for a select as a plain output*, with which it could hold it low under another part's exchange, is refused. `SCREEN_CS` and `RADIO_CS` admit every end, `high` among them, which is what admits a pad as a select, and whatever end the program states, the check of the entry's own unit (section 13, "A unit's check") refuses every binding at the entry itself. A select that a part's line names is no such binding, so it passes. `smlm` says that the pad is a part's select and how a line names it.

The card's select has no entry, so it is the firmware's.

**The driver takes a select without a low level**: the pad is an output already, and high.

**The card's socket is empty.** A card that has supply and was never addressed is still in its native mode, in which it may answer into any exchange of the bus although its select is high [H63, `docs/en/api-reference/peripherals/sdspi_share.rst:72`]. The maker's software speaks to the card before it uses the radio [H96, `examples/UnitTest/UnitTest.ino:965-967`]; nothing of ours speaks to a card. So the board's page says to take the card out, and a radio or a screen that fails beside a card is that page's first question. A card is admitted with the design that addresses it.

The rest is section 38's: the radio's rate and mode are its line's; its busy line is the program's pin; a packet of at most 255 bytes need not fit one room, since the radio gives its bytes from an offset that the command states. The controller is this chip's, read with its row for what could keep a transfer from its end (section 38, "What a controller supplies"), and the entry's figures are section 33's: 40 MHz at most, which is the rate of the maker's own setup of the screen, and 125 kHz at least.

## The speaker

`SPEAKER` is a `Samples.output` (section 49) over section 33's transmitter. Behind it is a MAX98357A, an amplifier for one loudspeaker that takes I2S at 16,000 frames a second, and the board's own loudspeaker, whose power and impedance stand neither on the schematic nor in the maker's text [H96, the schematic, U6 and P1; Q8]. A program hears nothing of the parts: an unplugged loudspeaker is silence.

**No pad turns the amplifier off or down.** Its gain is wired to 12 dB, and the line that would shut it down has a resistor to the parts' supply and reaches no pad of the chip [H96, the schematic, R20 and R22]. It sleeps when its bit clock stands still and wakes within 7.5 ms of clocks [Q8], which is why the port asks the driver for one run of zeros, 8 ms, before every sound that finds the clocks still. Its supply comes by pad 10 with that of every other part, so that switch cannot silence it alone.

**The port holds every level to a quarter of the full scale, in the one place where it writes the frames that go out.** At full scale the amplifier would give all that its supply has: by its sheet a square wave is then some 1.7 W at 8 ohms from a cell, and twice that at 4 (`records:research/2027-01-01-sound-on-the-t-deck.md@b18469e`). At a quarter it is 1.8 V, 0.4 W at 8 ohms and 0.8 W at 4, whether the level alternates or stands. The library's effects are at an eighth and pass unchanged, and so does every sample below the bound; what is above it, which only a program of its own samples or a sound file sends, is cut flat. A level is held and not scaled, so that a tone is as loud as the library makes it. Recorded speech reaches three quarters of the full scale, so the driver plays it here at a third of its level (section 49), which brings its loudest to the bound and cuts nothing. Whether a quarter is too much or too little is for the first ear and the loudspeaker's marking (tracker `tones_on_the_t_deck`), and it is one number of the board's file.

**The pads.** Before the first sound of a program they are let go, as section 49 has it, and behind the last one they are low. The bit clock is the first to stop and the last to begin, since the amplifier's sheet warns of a large standing voltage where it runs without the word clock. Between a reset and a program's first sound the amplifier sleeps, unless an open line makes clocks for it, which the board has to show.

## The microphones

`MICROPHONE` is a `Samples.input` (section 53) over section 33's receiver: it says how loud it is, and records by either codec. Beside it `SPEAKER` may play, since each has a unit of its own.

**The parts.** The schematic has places for four microphones, MSM381A3729H9CP, at the four inputs of a converter, an ES7210, which the chip sets up over the bus `INTERNAL` at the address 0x40 and which sends its samples by I2S [H96, the schematic, U2 and MIC1 to MIC4; H110]. The maker sells the board with two. Which two are fitted is on no paper that was read, so a board has to say. The converter's two outputs are joined on the board by a resistor each, so only one may speak: in the form that puts all four inputs behind each other on the first output, the second one is an input [H110, register 0x12].

**One microphone is heard**, the same one always. The mean of two would take 3 dB from their own noise, which a voice at half a meter does not need, and two that lie apart weaken what comes from the side. It would ask for a second buffer and a pass over every run.

**The converter amplifies by 30 dB**, of the 37.5 that it has. By the sheet of a sister type, the microphone gives 12.6 mV at 94 decibels of sound [H112], and the converter's full scale is 2 V [H110, "Analog Input"]. Full scale is then some 108 decibels, one step 21, and a voice at half a meter some hundreds of steps, which the greatest factor of a recording, 29, brings to where section 53 wants it. All of it is computed, and for the board and an ear to change.

**The converter is set up when a program names the microphone**, once, before the program runs, and the start of every firmware first turns it off. It cannot be left to the chip's reset, since the parts keep their supply through one ("The parts' supply"). Both are written by the port itself, on the pads of `INTERNAL`, at a time when no exchange of a program's can be under way: some twenty writes, 8 ms, in the configuration of the program's devices. No program reaches the converter, since the bus admits the keyboard's address alone.

**At rest the converter has no clock**, and so takes no sample and sends none: the three clocks are this chip's, and the driver starts them only while a program listens. The microphones keep their supply while the program runs, which the micro:bit's does not. To take it needs an exchange on the bus that the keyboard's program uses, in the order of its own, at each `listen`, which is a second user of a bus that has one. What it costs is the converter's current in a program that names the microphone: at work some 20 mA, computed from the power in its sheet [H110, "DC Characteristics"], and without clocks unstated. The clocks' first milliseconds are heard by nobody, as many runs as the board's file states.

**A converter that does not answer is silence**: the library says the least loudness, and a recording is quiet. It is soldered to the board, as the loudspeaker's amplifier is, and the driver tells of neither.

### That it listens

The micro:bit has a red light that the microphone's own supply feeds, so no program can listen unseen. Here nothing of the kind exists: no light, and a screen that belongs to the program. **So it is the program's to say, in words on the screen, for as long as it listens**, which the page asks and the example does. What the system could do beyond that, and does not:

| What | What it would give | Why it is not done |
|---|---|---|
| A program with `MICROPHONE` is refused at its load unless it names the screen and its light too | No program could listen that has no means to say so | It would not see whether it is said. A sound meter that says its figure on USB would need lines for a screen |
| `smlm run` says that the program listens | Whoever loads it knows | It tells nobody who stands beside the board later |
| The firmware turns the screen's light on while it listens | A dark screen could not hide it | The light is a program's pin, which two would then drive, and a lit screen says nothing of a microphone |
| The firmware writes a mark on the screen | What the red light is | The bus and the glass are the program's. The firmware would need a driver of the screen and a place that no program draws over |

The first two are cheap; whether either is wanted is the owner's (tracker `tdeck_says_that_it_listens`).

## The radio

The radio follows 0.1, with its library and its example. In 0.1 no library and no example uses it.

The radio is an SX1262 in a module, an HPD16A [H96, the schematic]. It has four lines beside the bus: the select; `BUSY`, high while the radio cannot take a command; `DIO1`, which rises when something that the program asked to be told has happened; and a reset. The maker's software sets it up through a library whose defaults feed the radio's oscillator from the chip's third line and have its second line switch the antenna [H96, `lib/RadioLib/src/modules/SX126x/SX1262.h:47`; `SX126x.cpp:56`]; whether this module needs both is in its data sheet, unread. The maker has the board for 433 MHz, for 868 to 915 MHz, and without a radio. Which module and antenna the owner's board has is read from their labels on the first day, and a radio for 433 MHz gets no library here.

**The library is `lora`**, with no C. It is handed the part on `SPI` and three pins:

- `Lora.start (devices, region)` resets the radio, sets it up for the region's channel and leaves it listening. It answers the value that `read` takes, or that no radio answers, which is also what a board without one says.
- `Lora.read link` answers the packet that came, as bytes, or `NONE`, and clears the radio's interrupt.
- The program is told of a packet by the watch of the interrupt's pin. A watch tells once for each read of its pin (section 13), so the program reads the pin at every message and reads the radio where the pin is high. A program that does not read the pin hears one packet and no more.

**No wait of the library is without an end.** An exchange ends by section 38. The wait for the busy line is the one that no driver ends: beyond a time well above what the radio's data sheet allows the line, the library answers that the radio does not respond.

**A region is what the library asks of its caller, and no wall of the system.** The value that `read` takes comes from `start` alone and `start` takes a region, so a program that uses the library has written down where it is. There is one region, `Lora.us915`, and no default: a program for another country does not build until that country's rule has been read and its row exists. That binds the library's caller and nobody else. A program that uses `Spi` itself commands the radio as it likes, a carrier without end among the radio's commands [H96, `lib/RadioLib/src/modules/SX126x/SX126x.cpp:328-337`], and a radio that was told to send goes on when its program ends, since the end of a device ends an exchange and not what the part does (section 38). That is section 37's layering, in which a kind gives raw access, and whoever writes such a program is the sender that the law binds.

### Why nothing is sent

A sender in the band of 902 to 928 MHz needs no license on one of two ways [H99]:

| Way | What the rule asks | Shown without a measurement |
|---|---|---|
| A fixed channel with digital modulation | A bandwidth of at least 500 kHz, measured 6 dB under the signal's top; at most 1 W at the antenna's socket, less where the antenna gains more than 6 dBi; at most 8 dBm in any 3 kHz; outside the band, 20 dB under the signal in any 100 kHz [H99, (a)(2), (b)(3), (b)(4), (d), (e)] | The power and the density, by a sender that gives at most 8 dBm in all: no 3 kHz can then hold more. Not the bandwidth |
| A sender that changes its channel | Twenty-five channels or fifty by the signal's width, a time on each, an order among them, and a receiver that follows [H99, (a)(1)] | Nothing of it is built (tracker `lora_regions_not_built`) |

The first way needs no hopping, and its profile is one channel in the middle of the band, with the radio's setting of 500 kHz, at most 8 dBm at the chip's output, an antenna that gains no more than 6 dBi, and no limit of time, since the rule has none. `Lora.us915` is that channel, and the first version listens on it.

**The profile's bandwidth has no evidence, so the first version does not send.** The rule's figure is a measured width of the signal. The radio's setting names 500 kHz, and no text that was read says what the signal of that setting measures; the radio's data sheet, which states the power that the chip gives, is unread as well. So `lora` has no `send`, and no command of the library makes the radio send. Sending opens with one of three: the chip maker's published measurement of this signal, the test report of the board's or the module's own approval, or a measurement on the owner's board (tracker `lora_send_us915`). With no second board at hand, nobody would hear a packet in the meantime.

## Bluetooth

`RADIO` takes the two kinds of section 53, `Packet.messages` and `Packet.voice`, over the chip's own radio and the controller of section 33. The table states no service and no advertisement of a program's (section 31), so no phone can connect to a T-Deck. That is a limit of what was built and not of the chip.

Beside it the screen, the keyboard and the loudspeaker go on: listening gives way to them by section 53's bound. The loudspeaker's runs are 8 ms of sound that the DMA controller plays by itself, which is longer than that bound lets the radio keep the engine at once.

The emulator has no radio, and the controller's start faults in it. So no case there names `RADIO`, and what the board's messages do is shown by the host's tests of the driver and by the board.

## Two programs

**What is typed appears on the computer**, a line at each Enter, of at most eighty characters: [`examples/keyboard`](../../examples/keyboard/keyboard.sml). The key that deletes takes the last character of the line away.

The names of the other program are this section's proposal, and its library's row settles its signatures against section 37's vocabulary.

**The board says every packet that it hears.** The read of the pin at each message is what asks for the next one, and a packet becomes a string only where its bytes are text.

```toml
libraries = ["lora"]

[devices]
radio = { at = "SPI", select = "RADIO_CS" }
busy = { at = "RADIO_BUSY", pull = "none" }
told = { at = "RADIO_DIO1", pull = "none" }
reset = "RADIO_RESET"
```

```sml
(* Says every packet that the radio hears. *)
datatype message = Changed

fun say link =
  case Lora.read link of
    Ok (SOME packet) =>
      ( case String.fromBytes packet of
          SOME word => Log.line ("heard " ^ word)
        | NONE => Log.line "heard a packet that is no text"
      ; say link )
  | Ok NONE => ()
  | Err _ => Log.line "the radio failed"

fun run (link, told, inbox) =
  case Process.receive inbox of
    Changed =>
      ( if Pin.read told then say link else ()
      ; run (link, told, inbox) )

fun main ({radio : Spi.device, busy : Pin.input, told : Pin.input, reset : Pin.output}, inbox) =
  case Lora.start ({radio = radio, busy = busy, reset = reset}, Lora.us915) of
    Err _ => Log.line "no radio answers"
  | Ok link =>
      ( Process.watch (told, inbox, Changed)
      ; run (link, told, inbox) )
```

## The first day, and the way back

The board comes with a firmware of its maker's at the start of flash: a factory firmware, an earlier test firmware, or a build of a mesh radio program that some boards are sold with [H96, `firmware/README.MD`]. Our firmware takes the start of flash, as section 33 has it, and replaces it, which the owner allows. The keyboard's processor has a firmware of its own, which nothing of ours writes.

**The first part only reads** (plan E1.9a), and ends with three things in hand:

- *Which board it is*: the model, by the eye; the chip's module, the radio's module and the antenna, by their labels.
- *A way into the loader by hand that works*, written down and repeated. A delivered firmware that answers on the chip's other USB controller, as the maker says of the mesh radio program [H96, `firmware/README.MD:7`], is reached in no other way.
- *A full copy of the flash*, all 16 MiB, read through the loader by the commands of Espressif's tool that only read, taken twice with equal digests, with the chip's identity, its eFuses as the tool lists them, and the ROM's report of a start.

The copy stays on the owner's computer and is private: it holds whatever the delivered software stored, settings and a mesh program's identity and keys among them. It goes into no repository and no record; a record states its length and its digest.

**The second part writes** (plan E1.9b), and begins only when the board is a plain T-Deck or a Plus, the way into the loader has worked each time, and the copy exists. Its first write is the board's own copy, written back and read again, which proves the way back before anything else is written. Then come the port's two lines against firmwares that run, hang and halt, the watchdog, the time that the ROM takes to write, and what each reset does to the parts' supply. The installation follows it (plan E1.10b).

**The way back** is Espressif's tool through the ROM's loader, by hand, since `smlm` has no command that copies a flash (section 33). No write of flash removes that loader.

| | Brings back | Does not bring back |
|---|---|---|
| First: the board's own copy, written whole at address 0 | The chip's flash as it was: the firmware in the version that the board came with, its settings, its identity, its files | |
| Second: the maker's factory file, `firmware/tdeck-sx1262-factory-20261103-0x0.bin`, 16,711,680 bytes, written at address 0 [H96, with its SHA-256] | A firmware of the maker's that works | The version that the board came with, where that was another; settings, identity and files; the last 64 KiB of flash, which the file does not cover and which its table gives to the records of a crash |
| Neither | | The keyboard's firmware and the chip's eFuses, which nothing of ours changes |

The board's page gives the file's name as above, since the command line of the maker's page names a file that the repository does not have. The maker's files that repair a touch panel are no part of any way back: the maker warns that one of them on the wrong screen ends its touch [H96, `firmware/README.MD`].

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| No program orders the parts' supply, and no bus is configured before the parts have supply | No entry has pad 10; the engine, which configures devices, exists only after the start has returned | An entry for the pad; a start that drives a part before its supply | The table's test: no entry on pads 10 and 39. On a host, the start over recorded pads, held to its two rules. Seeds: an entry `POWER` on pad 10; the card's select driven before pad 10 |
| At every edge of the SPI clock each of the three selects is driven, and high but for the part whose exchange it is | The start drives all three; the bus's driver alone moves the select of a part that is bound (section 38); an entry of a select refuses every binding of its own | A start that leaves a select as an input; an entry of a select that a program can hold as an output | On a host, a program that draws, over this table, the start and a model of the controller, with every select read at each edge: the screen alone, and with the radio's entry the radio alone and both. A line `{ at = "SCREEN_CS", end = "high" }`, refused. Seeds: a select that the start leaves; the entry without its check |
| No call of `Lora` makes the radio send | The library has no such function and gives no such command | A command to send in the library | Over a scripted radio, every command that the library gives, in `start`, in `read` and in each failure, is of a list that holds no command to send. Seed: such a command in `start`'s sequence |
| No program opens an update of the keyboard's firmware | The frame that opens one is 41 bytes in one write, and an exchange on `INTERNAL` has room for fewer, even behind the 32 bytes that the keyboard may still hold | A larger room in the entry | A check at the build that the entry's room and 32 are below 41 together. A program that writes 41 bytes to 0x55 finds the room full in its callback, and one that asks for 41 gets `TooLarge`; the scripted keyboard sees neither. Seed: the room raised to 64, which does not build |
| No level beyond a quarter of the full scale reaches the amplifier, whatever a program sends | The port writes the frames from the driver's levels in one function, which holds each, and nothing else gives the transmitter a run | A second way to the transmitter; a bound in the library | On a host, a wave and a level that stands at full scale, down to the frames that a model of the chip sends. Seeds: no bound above, and none below |
| A program reaches the keyboard on the bus inside the board, and no other part there | The entry admits 0x55 alone, and the loader judges it | A wider range in the table | The table's test, and a load that asks for 0x40, refused. Seed: the range widened |
| The converter of the microphones has a clock only while a program listens | The driver alone starts the receiver, and its stop leaves the three clocks low | A stop that leaves a clock to the unit; a receiver that the configuration starts | On a host, the three pads in a model of the chip, at rest, while listening, and behind a rest, a recording's end and the end of a holder. Seed: a stop that leaves the clocks |
| The port writes to the converter only while nobody else uses the bus | The firmware's start, before an engine exists, and the configuration, before a program runs, are the only two that do | A write at a `listen` | On a host, every write against a model of the converter: both sequences, each register with its value, the lines let go behind them, and the keyboard's exchange after them |

## Concurrency and failure

Nothing here adds a context to section 33's. The radio's interrupt reaches a program as a watch's message, and a program that reads the keyboard is a process of section 12.

| Failure | What happens | What the program or the person sees |
|---|---|---|
| The keyboard has not started yet, or none answers at 0x55 | `Keyboard.start` repeats its write for two seconds, then answers that nothing does | What `Keyboard.explain` says: once from `Keyboard.key`, which goes on when the keyboard answers, or where the program logs it; on a Pro, the installation's page |
| A key comes while the last one is unread, or two in one round of the scan | The keyboard keeps one | A key is missing |
| The board has no radio, or the radio does not lower its busy line | `Lora.start` or the call answers that the radio does not respond | The program's own line |
| A card is in the socket | It may answer into the radio's exchanges | `Lora.start` or a read fails; the page says to take the card out |
| A packet is damaged on the air, or comes while the last is unread | The radio's own check drops the first; the radio keeps the later of two | A packet is missing |

## Security

Section 33's holds: whoever may open the serial port has the whole chip.

**A program that names the microphone can listen without a sign**, as "That it listens" states. What bounds it is the project file: only a program with the line `"MICROPHONE"` can, and a program without it finds the converter turned off.

**A program cannot replace the keyboard's firmware.** The maker's source takes a new firmware for the keyboard over the bus, checked against a digest that the sender supplies, which authorizes nothing, and begun only within two minutes of a start of the keyboard at which a key was held [H96, `Keyboard_ESP32C3.ino:14-30`]. The frame that begins it is 41 bytes and is refused at any other length [H96, `Keyboard_ESP32C3.ino:65-66`, `:132-190` and `:337-353`]. An exchange carries at most its entry's room, so one write never holds the frame, whatever was held when the board started. One write is not all that counts. The library under the keyboard's firmware hands over what came since the last end of a write that its interrupt handler saw [H105, `i2c_slave_isr_handler`]. A handler that is late takes several writes for one: at most what it had of a write before, and the 32 bytes that its controller's memory holds. **So the room is 8 bytes**, which with those 32 make 40, and the build refuses a larger one. This rests on that library, of which two releases were read and neither is known to be the one in a given keyboard (tracker `tdeck_keyboard_update_window`).

**What a program can still do to the keyboard**: set its light and its mode, which the next `Keyboard.start` sets back; and, where a key was held when the keyboard started, send a short frame, one byte of 0x20 being enough, that stops its scan until the program ends the update or the keyboard gives it up, thirty seconds later. Nothing of that outlasts the keyboard's supply.

**A program reaches no pad of the firmware's**, the supply and the card's select, and no interface of the chip that writes its flash or its eFuses (section 33). A program that uses `Spi` itself commands the radio as it likes, as "The radio" states.

**No program overloads the loudspeaker**, by mistake or on purpose: the bound above is the port's and no word of a program or of its project file moves it.

**What comes by radio is untrusted bytes.** `Lora.read` hands a program a packet that anyone in range may have sent; `String.fromBytes` refuses what is no text, and what a program logs reaches a terminal through the escaping funnel (section 39).

## Verification

Each passing case is paired with a seeded fault that proves the code under test ran. The rows of "Invariants" name theirs; these are the cases that no row has.

- **The screen**, on a host: a program that shows a picture, over the board's start, its table and models of the controller and of the glass: what the glass holds is what `Screen.dot` says, turned as the glass is mounted; the data or command line at every byte; the backlight low before the program lights it and behind its end.
- **The table**, on a host: each entry against the pad of the maker's table of pins; the pulls that each input admits; the firmware's pads refused to every request. Seed: the trackball's press admitted as an output.
- **The speaker**, on a host: a program that plays 440 Hz for a second at three levels, over the board's table and section 33's model: every frame that goes out, the edges counted, the pads behind each tone; and the same program given up within a tone, whose memory is free only once nothing reads it. Seed: a port that is quiet while the speaker plays.
- **The microphone**, on a host: a wave that the model of the receiver sends is recorded and measured, over the board's table, its start and the model of the converter; the example's image listens while its screen says so. Speech that is played stays below the speaker's bound with no level cut. Seed: speech at its full level.
- **The keyboard**, on a host: the example's image over the fake. Keys typed at the scripted part appear as the line at Enter; a line of more than eighty keys stays at eighty; a part that answers after 600 ms is found, and one that never answers is reported once, after the bound; two keys in one round of the scripted scan arrive as one. The first program over the same fake says each key; passes over the byte of a press that has no character and says nothing of it; says one line for a keyboard that is silent for longer than a start asks, and the key that comes after; and loses the key of an exchange that failed and gives the next. All that any of them writes is the byte 0x04. The library's functions meet each failure of the bus over the runners' part. Seeds: a read that takes zero for a character; a `start` that writes once; a `key` that reads without a start, that says a line at every try, that tries again without a pause, and that takes a press without a character for a failure.
- **The radio**, on a host: `start` against a scripted radio that is absent, one that never lowers its busy line, and one that answers; two packets that arrive a while apart, each said; a packet whose bytes are no text, said as such; a packet longer than the room, read in two exchanges at the right offsets. Seeds: the example without its read of the pin, which says the first packet alone; the busy line not awaited; the second exchange at offset zero.
- **The region**: the channel's frequency and width that `start` gives the scripted radio, against figures that the test states from the rule's text and does not read from the library. Seed: a channel whose edge lies outside the band.
- **On the board alone**, since Espressif's emulator has no model of this board (section 33), each as a case of tracker `tdeck_first_run`: the model and its modules; the way into the loader by hand; the supply, pad 10, pad 46 and the selects from switch-on to the start and at each kind of reset; the screen's colors, its turn and its corners; what a reset does to each part's state; the keys lost at the pace of typing; the battery's reading against a meter; how loud a tone at an eighth and at a quarter is, whether it begins and ends without a click, and the three pads low behind it; which microphones are fitted, how loud a voice at half a meter is there and how long the converter takes from the start of its clocks; that the radio starts and hears; the parts' current.

## Costs

| Path | Work | Least possible | Counting test |
|---|---|---|---|
| A key read | One exchange of one byte on I2C, and one sleep where it finds nothing; by `key`, one write of a byte more for each key | The same; an interrupt line would spare the exchanges that find nothing, and the keyboard's firmware drives none | The exchanges of the example over the fake: one for each poll, one for each start and none more. A look allocates nothing (the counting test of the libraries' calls) |
| A packet heard | One read of the pin; the exchanges that ask what happened and how long the packet is; the packet in one exchange for each room; one that clears the interrupt | The same | The exchanges of a `read` over the scripted radio, for a packet of one room and of two |
| A run of the speaker, 128 samples | One pass that makes its levels and one that writes the frames over them, from the last; no copy beside them, and one interrupt | One pass, if the driver of every board knew the form of each | `zephyr_speaker`: one report for each run |

## Alternatives considered

- **The converter set up by a driver that shares the bus with programs**, so that the microphones have no supply at rest. Rejected for now: a queue before the bus, for two users, in every firmware with a keyboard, for 20 mA at the most in the programs that name the microphone.
- **All four inputs recorded**, and the best taken. Rejected: four times the memory and a pass over it, to learn what the board can say once.
- **The supply as a pin of the program's**, or turned on by the first device that needs it. Either saves the parts' current while no program wants them. Rejected: a pin has one holder, a count across kinds is a mechanism for a saving that nobody asked for on a chip that never sleeps, and every program would have to order power before its bus.
- **The selects held by the pad's own pull.** Rejected: the pull is some 45 kilohms, is absent at a reset, and no source states its margin against what hangs on the line; Espressif's own note on such a bus advises against it [H10, tables 2-1 and 5-4; H63, `sdspi_share.rst:68`]. No select is left to its pull.
- **A select left to its pull until its part is named**, which was right while the radio was the only part with an entry: a program that names the screen alone moves the clock, and the radio would hang on a pull of some 45 kilohms.
- **A program that has to name every part of the bus**, or a binding of policy for the parts that it leaves out. The first makes everyone write lines for parts that they do not use; the second is a second way for the firmware to hold a pad.
- **The backlight's sixteen steps**, by pulses of the driver's own, or by a kind for them. No program asks yet, and full light is what the maker's software shows.
- **The loudspeaker protected by the library alone**, or by a word of the project file. A program can name the kind and not the library, and a wrong word would be a broken part. Scaling every level in the port: then the library's eighth would be less here than on other boards, and a fade's step with it.
- **A kind for the keyboard, with its poll in the firmware, or a table that judges the first byte of a write.** Either would keep a program from the keyboard's update. The room of an exchange already does, with nothing added.
- **A press without a character as an error of `read`**, or as a line of `key`. Rejected: it is no failure, the keyboard answers as well as before, and there is nothing that a person could look at.
- **A bus named `I2C`**, the maker's own word for the two pads. Rejected by section 13's rule for a bus that reaches no contact: its range of addresses is what keeps programs from the parts that no design covers.
- **Sending on the setting's name.** The radio's setting says 500 kHz and the rule asks 500 kHz. Rejected: the rule's figure is measured on the signal, and a library that sends on an unchecked figure sends unlawfully if the figure is short.
- **Sending under the rule for weak senders in the same band**, which asks no bandwidth and no hopping and bounds the field at 3 m to 50 millivolts a meter [H102], about three quarters of a milliwatt radiated by the arithmetic of free space. It needs the chip's least power and the antenna's gain, both in sheets that are unread, and is an idea of tracker `lora_send_us915`.

## Risks and open questions

- **The loader may not be reached by hand without a wire at pad 46.** Then the first day stops before anything is written, and whether the board is opened is the owner's.
- **The radio does not send** until its profile has evidence (tracker `lora_send_us915`), and a test on the air needs a second board, which is not at hand.
- **The parts' data sheets are unread** but for the chip's, its module's and the backlight driver's: the radio's commands, the time that its busy line may last and its module's oscillator and antenna switch are taken from a published library and the maker's use of it (tracker `tdeck_parts_unread`). The library `lora` is written only against the radio's data sheet.
- **One region.** The European Union's rows and a sender that changes its channel are not built, and what a reading of them found is kept for whoever builds them (trackers `lora_regions_not_built`, `lora_share_over_a_restart`).
