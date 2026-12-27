# 36 BBC micro:bit V2

## Decisions every reader needs

- **The board is the nRF52840 Dongle's core with the nRF54L15-PDK's way in.** It runs under Zephyr alone (section 30), links the archive for the Cortex-M4F (section 32), and is loaded by `smlm run` over the serial port of its second chip (section 28).
- **Its 128 KB of RAM decide everything else.** A program that states no memory of its own takes about 100 KB where a board has them, and Zephyr's Bluetooth takes about 30. They do not fit together, so beside the radio such a program runs with the heap that the board has left, about 66 KB of 84 (section 12, "What a board gives a shared heap"). The board has two firmwares: one without the radio, in which such a program has all of its heap, and one with it.
- **A firmware is a file that a person drags onto the board's drive.** The second chip erases the whole flash and writes it. No tool is needed, and nothing of ours can shut that way.
- **A pin has the name of the board's published pinout**, `P0` to `P20`, and a button the letter beside it, `A` or `B`.
- **The 25 LEDs are ten pads**, five rows and five columns, and the table offers them as that. What makes a screen of them is a library in the language: a process of the program that scans the rows ("The LEDs").

## Context and requirements

The project owner has the board and wants it supported after the RP2350 (section 20). It is the V2, in any of its revisions 2.00 to 2.21. The V1 has another chip and 16 KB of RAM, and is out of the question.

**The board** [H79, H80; the pads also in H53, `boards/bbc/microbit_v2/bbc_microbit_v2.dts`]: an nRF52833, which is a Cortex-M4 with an FPU of single precision at 64 MHz, 128 KB of RAM and 512 KB of flash; 19 pads on the edge connector; two buttons and a logo that senses touch; 25 red LEDs; a speaker, a microphone and a chip that senses motion and the magnetic field. It has no crystal for the slow clock, whose two pads are a contact and the speaker.

**The interface chip** is a second microcontroller behind the USB plug, with a firmware named DAPLink. It gives the computer a drive, a serial port and a debug port, resets the nRF52833 at a press of the button on the back, and carries the console's two lines.

## The pins

| Contact | Pad | What else the board has there | As the table offers it |
|---|---|---|---|
| `P0`, `P1`, `P2`, the rings | 0.02, 0.03, 0.04 | A resistor of 10 megohms to the supply | Output and input |
| `P3`, `P4`, `P6`, `P7`, `P10` | 0.31, 0.28, 1.05, 0.11, 0.30 | A column of the LEDs | Output and input |
| `P5`, `P11` | 0.14, 0.23 | The buttons `A` and `B`, each with a resistor to the supply | Input with the pull up alone |
| `P8`, `P9` | 0.10, 0.09 | The pads of an NFC antenna, which the board has not | Output and input |
| `P12` to `P16` | 0.12, 0.17, 0.01, 0.13, 1.02 | Nothing; the makers keep `P12` for accessibility | Output and input |
| `P19`, `P20` | 0.26, 1.00 | A resistor of 4.7 kilohms to the supply | Output, and input without the pull down |

**The names.** The board prints 0, 1 and 2 at its rings and nothing at the narrow contacts. The published pinout, and every breakout board made for it, call them `P0` to `P20`, so the table does too. `P17` and `P18` are the supply.

**A button's pad is no output**, though it is a contact: a press would join a high pad to ground. A button has two names, its letter and its contact's, on one pad, so a program that asks for both is refused as for any pad asked for twice.

**The columns of the LEDs are safe to use.** An LED lights only between a row and a column, and the firmware drives no row. So no level on a column lights anything in a program that asks for no row.

**The antenna's pads** become pins by a word of the chip's configuration memory, which the first start after an installation writes before it resets once. The Dongle leaves such pads out, because there nothing erases that memory; here the interface chip erases it with the flash at each installation, and the makers' own programs write the same word.

**The chip's temperature** is `TEMPERATURE` (section 29), by the same sensor and driver as on the Dongle. Zephyr reads the same sensor every few seconds to correct the slow clock. A program whose read meets that one is told that there is no reading.

**Left out**: the logo, the speaker, the microphone and the sensors; and waves and analog inputs, which the chip makes on most of these pads and which this table does not have yet (tracker `microbit_waves_and_analog`).

## The LEDs

An LED stands between each of five rows and each of five columns, and is lit while its row is high and its column low. Each column has a resistor of 105 ohms, and a row none [H80, the V2.0.0 schematic, page 2]. The rows are pads 0.21, 0.22, 0.15, 0.24 and 0.19, which nothing else uses, and the columns are the pads of `P4`, `P7`, `P3`, `P6` and `P10`, in that order.

**The table offers the pads and no screen.** They are the outputs `ROW1` to `ROW5` from the top and `COL1` to `COL5` from the left, the names that CircuitPython gives them. That is the owner's decision of 26 December 2026: the base is the raw pads, and what makes a screen of them is a library.

**One pad has one holder, whatever its name.** `COL1` and `P4` are two entries on one pad, as a button's two are, so a program that asks for both is refused at its load, with both names said.

**A row is driven with the chip's greater strength.** It feeds up to five LEDs at a time, more than the ordinary strength gives, and a pad that gives less makes a full row darker than one with a single LED. With the greater strength some of that difference is left. Zephyr's own driver of these LEDs does the same [H53, `drivers/display/display_nrf_led_matrix.c:476`]. Which pads are strong is stated in the firmware's devicetree, beside its ports.

**A row that nobody drives is dark**, and nobody drives one unless a program does or asked for it:

- *From the reset on* the chip drives no pad, and the firmware none of these.
- *At a load* each device that the program asks for is let go before the program runs.
- *When the holder ends*, by its return, a fault, a stop or a halt, the engine resets each of its devices (section 13, "Ends"), which lets the pads go. The end policy `release` is the default, and the library's project file states no other. A program that asks for `hold` or `high` on a row gets that, and the row can stay lit: the first of two exceptions.
- *When the firmware itself fails*, the second, nothing moves the pads until the watchdog resets the chip, within eight seconds, and the row that was lit then stays lit for so long.

**The library is a structure of the program**, `LedGrid` in the `heart` example, with no C. A picture is one word, a bit for each LED, which a program draws from strings, changes by LEDs and hands over whole in a message. A process holds the ten pins and shows one row for 3 ms, which is 66 pictures a second. Its timer repeats from when it was due and not from when it was served, so the rhythm does not drift; what remains is that a turn comes late by the turn of the engine that another process is having. In each turn it lets the row go dark, sets the columns and then lights the next row, so no LED shows what is meant for another row. A program that shows a picture while the mailbox is full waits a millisecond and tries again, so the last picture arrives while the process runs, and once it has ended `show` does nothing. A new picture is taken between two rows, so for one pass of 15 ms the upper rows can still be the old picture's.

A program that uses it repeats its text, the ten lines of pins and the lines of its process, since a build takes one source file and one project file (tracker `library_in_a_program`).

**Rejected**: a kind of device for the LEDs with a scan in the firmware, by a timer above the engine. It would be steady whatever the program does, but it is a kind, a driver and a board's timer for one part of one board. It comes back if the board shows that the process flickers beside one that computes (tracker `microbit_leds`). Also rejected: levels of brightness, which need a wave within a row's turn that no process can make.

## The clock

The kernel counts 32,768 ticks a second, as on the Dongle (section 32, "The clock"), and all that is said there holds. The oscillator is the chip's own and not a crystal. Zephyr corrects it against the fast crystal, which the board's description states as good to 250 parts in a million: 22 seconds a day.

## Memory

A firmware is linked with a fixed arena for the engine, as large as the link lets it be. What the two leave, in KiB:

| | Without the radio | With it |
|---|---|---|
| RAM | 128 | 128 |
| Zephyr, the port and the console | 16 | 47 |
| The engine's arena | 110 | 80 |
| Flash of the firmware | 166 | 274 |
| A program's image, at most | 164 | 164 |

A program that states no size is given, for each heap, its share or what the arena has left (section 12, "What a board gives a shared heap"). The figures below follow from the sizes of section 16 and are replaced by the loader's own once the check on QEMU prints them ("Verification").

**In the 110 KiB.** A program of one process that states no size reserves 99,784 bytes and the engine's tables some 2 KB (section 16), which fits: it has its whole share, 84,480 bytes of heap. The largest program that states none, with nine processes, needs about 116 KB, and its shares are the least heap already, so it does not fit and states its heaps.

**In the 80 KiB.** A program of one process gets a heap of about 66 KB, one of three about 17 KB each, and one of four about 11 KB each. From five processes on the least heap of each does not fit, or barely, and the program states its heaps. `smlm run` says what the board gave when the program starts.

**A stated heap** is reserved as stated or refused: the firmware without the radio admits one of up to about 94 KB for a program of one process, and the one with it up to about 66 KB.

**The least that runs** is small: `blink` runs in an arena of 8 KiB with a stack of 1 KB and a heap of 2 KB, both stated (section 16).

**A program that does not fit is refused at its load**, which for a program that leaves its heaps out happens only where the arena does not hold them at the least heap; `smlm run` names the largest size in the project file, with the line where a smaller one goes (section 28). Nothing on the board changes but the slot.

**Which firmware is on the board** a program finds out by its needs. In the firmware without the radio, a program that asks for `BLUETOOTH` is refused as for any name that the board does not have.

Of the examples in the repository:

| Example | Runs |
|---|---|
| `heart` | In both, as it is |
| `blink`, `restart` | In both, with `led = "P0"` and an LED wired there |
| `remote`, `thermometer`, `beacon`, `battery` | With the radio |
| `button`, `candle`, `color_lamp` | No: they need a strip of color LEDs, whose driver this port does not have |
| `lamp`, `rgb_lamp` | No: they need a wave |

**What the firmware without the radio is for.** The firmware with the radio runs the examples and the programs of a few processes that state nothing, with less heap. It does not run everything that the other runs: a stated heap above about 66 KB and up to about 94, a program of more than about four processes that states nothing, and one whose sizes beside the heap pass what the 80 KiB hold fit the larger arena alone. To a program of one process that states nothing the other adds 18 KB of heap, and it has 108 KiB less flash, which no program sees. It costs a second file to build, test and offer, and a person's choice between two files before the first program. Whether one file, with the radio, is enough for this board is the owner's to decide, with the list of the programs that lose their admission by it, which the check below makes (tracker `microbit_one_firmware`); both are built until then.

**Rejected**: one firmware without the radio alone, which keeps Bluetooth from a board that has it; and a smaller default for all boards, which takes a heap away from programs on boards that have the room.

## Flash and installation

The firmware has the first 320 KiB, the slot the next 168, header's unit included, and Zephyr's storage the last 24, where the board's description has it. `spec/slot` states the slot's place. No loader stands before the firmware, as on the nRF54L15.

**A firmware is installed over the board's drive.** DAPLink erases the whole flash before it writes a dragged file [H81, `source/daplink/drag-n-drop/flash_manager.c:99`], so no program of an earlier firmware is left. The file holds the slot's header unit all the same, erased, for a tool that erases only what it writes. A debugger's tool can install it as well.

**The person's way back** is the same drag of any other file, such as the makers' own program. The interface chip is never written, and it needs nothing of the nRF52833's firmware for it.

## The console

It is section 24's, with this chip's peripheral: a UART with DMA to the interface chip, one interval of the report counted as one opening, and a reception that an error ends and the handler begins again. Four things are the board's:

- *The rate is 115,200 baud.* The makers warn that characters may be dropped toward the board above 9,600, for want of lines that hold a sender back. The interface chip takes from USB only what it has room for [H81, `source/daplink/usb2uart/usbd_user_cdc_acm.c`], so it drops nothing on that way; the nRF52833 receives by DMA in both modes; and a load sends one frame, waits for its answer, and sends a damaged one again. The largest program takes 22 s on the wire, and one of the examples well under a second. A faster rate is a measurement away (tracker `microbit_first_run`).
- *A timer of the chip counts what comes*, since the line has no wires for flow control. Without one, Zephyr's driver can lose count of a character that falls at the end of a silence [H53, `dts/bindings/serial/nordic,nrf-uarte.yaml:33`]. The build refuses a console without it.
- *The receive pad is held high.* Without a computer, on a battery, the interface chip sleeps and lets go of the line, and a floating pad would be heard as characters without end. The build refuses a console without a pull on the devicetree's second group of its pads, which is where each board has the receive pad.
- *`smlm` knows the port by DAPLink's numbers*, 0x0D28 and 0x0204, which other makers' boards have too. They make a port a candidate and no more: `smlm` opens it, listens, and writes to it only once it has said the identity line. A break on the line resets the board, and `smlm` sends none.

## Starts

**Why the board started** is read from the chip's record, as on the Dongle, and no start is taken for an installation's. The button on the back, and an installation's end, reset the chip through its debug port [H81, `source/family/nordic/target_reset_nrf52.c:27`]. Which reason the chip records for that is not known. It does not matter: a start is the load mode only after the watchdog, or by the mark that a load leaves with a reset by software, and every other start runs the program.

**A failure ends in the load mode**, by the watchdog of eight seconds, as on both other boards. The firmware shows nothing by itself: the board's lights are the LEDs, which only a program scans, and the lights of the interface chip.

## Security

Whoever holds the cable may install any firmware, by the makers' design, and may load any program, by section 28's decision. Neither is more than on the nRF54L15-PDK. The image, the header and the frames are judged by the same code as there. The table offers no pad that reaches the interface chip, the sensors or the speaker, so no program can.

## Verification

- **The table**, on a host: each name against the pad of the published pinout; an output's levels and ends; the pulls that each input admits; and no output at a button.
- **The LEDs**, on a host: the image of `heart` runs over the board's table, and the test looks at the pads as an eye does. One row is lit at a time and each in its turn, for 3 ms within a third; no column changes while a row is lit; and what the passes show is the text and then the heart, while a process computes beside them.
- **The firmware without the radio**, on a host, by the ready-made firmware's test: loads, a stop, the watchdog, power lost at each write, and a program that asks for the radio refused.
- **The memory**: on QEMU's Cortex-M4 a program that states no memory runs in the arena of each firmware, beside a larger table, at every run of `make zephyr-qemu`: in the larger it has its share, and in the smaller a grant, which the check prints and holds to the largest heap that fits. `blink` with nothing stated runs in an arena that its demand at the least heap just fills, by the loader's own statement, and is refused for memory in one that is a word short of that. The check lists the examples and the test programs that the smaller arena refuses and the larger admits. Seed: a loader that reserves every shared heap at its share; the program is refused in the smaller arena.
- **The builds**: the bound of the engine's stack, the range of each file, the slot's place and size, the pads of the ports and the console's timer are each checked. That `strong-gpios` names the rows' pads is checked nowhere, since no build has both the devicetree and the table: a pad left out there makes a row that is darker when full.
- **On the board alone**: everything that is the chip's and the interface chip's. Tracker `microbit_first_run` has the list.

## Risks and open questions

- **The interface chip's firmware** was read in one release, 0257. A board of revision 2.00 has an earlier one and another chip, of which only the UART's source was read.
- **The radio with a clock that has no crystal.** Zephyr's controller allows for the stated error; a connection that lasts has not been seen on any board with such a clock.
- **1 KB of RAM is left beside the 80 KiB arena.** A newer Zephyr that needs more fails the link, and the arena then shrinks.
