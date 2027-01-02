# 36 BBC micro:bit V2

## Decisions every reader needs

- **The board is the nRF52840 Dongle's core with the nRF54L15-PDK's way in.** It runs under Zephyr alone (section 30), links the archive for the Cortex-M4F (section 32), and is loaded by `smlm run` over the serial port of its second chip (section 28).
- **Its 128 KB of RAM decide everything else.** A program that states no memory of its own takes about 100 KB where a board has them, and Zephyr's Bluetooth takes about 30. They do not fit together, so beside the radio such a program runs with the heap that the board has left, about 68 KB of 84 (section 12, "What a board gives a shared heap"). The board has one firmware all the same, with the phone and the messages between boards in it, so that nobody has to choose a file before the first program ("Memory").
- **A firmware is a file that a person drags onto the board's drive.** The second chip erases the whole flash and writes it. No tool is needed, and nothing of ours can shut that way.
- **A pin has the name of the board's published pinout**, `P0` to `P20`, and a button the letter beside it, `A` or `B`.
- **The board has two I2C buses**, each with a controller of its own: `I2C` on the two contacts that its pinout gives to one, and the one inside the board, with the motion sensor, under a name of its own that admits the sensors' addresses alone ("The I2C buses").
- **Every contact is either half of one serial line**, over the controller that the console does not have ("The serial line").
- **The speaker and the three rings make waves**, three at once: a tone, a servo, a light that dims. `SPEAKER` is a `Pwm.output` like the others ("The waves and the speaker").
- **`SPEAKER` plays sounds too**, sample by sample, as a `Samples.output` of the same name: 16,000 samples a second in 500 steps, on pulses that nobody hears ("Sounds, sample by sample").
- **Six contacts measure a voltage**, as a part of the supply or in microvolts, and each of the two is measured against what makes it true ("The contacts that measure a voltage").
- **The 25 LEDs are ten pads**, five rows and five columns, and the table offers them as that. What makes a screen of them is a library in the language: a process of the program that scans the rows ("The LEDs").

## Context and requirements

The project owner has the board and wants it supported after the RP2350 (section 20). It is the V2, in any of its revisions 2.00 to 2.21. The V1 has another chip and 16 KB of RAM, and is out of the question.

**The board** [H79, H80; the pads also in H53, `boards/bbc/microbit_v2/bbc_microbit_v2.dts`]: an nRF52833, which is a Cortex-M4 with an FPU of single precision at 64 MHz, 128 KB of RAM and 512 KB of flash; 19 pads on the edge connector; two buttons and a logo that senses touch; 25 red LEDs; a speaker, a microphone and a chip that senses motion and the magnetic field. It has no crystal for the slow clock, whose two pads are a contact and the speaker.

**The interface chip** is a second microcontroller behind the USB plug, with a firmware named DAPLink. It gives the computer a drive, a serial port and a debug port, resets the nRF52833 at a press of the button on the back, and carries the console's two lines.

## The pins

| Contact | Pad | What else the board has there | As the table offers it |
|---|---|---|---|
| `P0`, `P1`, `P2`, the rings | 0.02, 0.03, 0.04 | A resistor of 10 megohms to the supply | Output, input, wave and analog input |
| `P3`, `P4`, `P10` | 0.31, 0.28, 0.30 | A column of the LEDs | Output, input and analog input |
| `P6`, `P7` | 1.05, 0.11 | A column of the LEDs | Output and input |
| `P5`, `P11` | 0.14, 0.23 | The buttons `A` and `B`, each with a resistor to the supply | Input with the pull up alone |
| `P8`, `P9` | 0.10, 0.09 | The pads of an NFC antenna, which the board has not | Output and input |
| `P12` to `P16` | 0.12, 0.17, 0.01, 0.13, 1.02 | Nothing; the makers keep `P12` for accessibility | Output and input; and together `P13`, `P15` and `P14` the bus `SPI`, its clock, its data out and its data in |
| `P19`, `P20` | 0.26, 1.00 | A resistor of 4.7 kilohms to the supply | Output, input without the pull down, and together the bus `I2C`, `P20` its data line |

**The names.** The board prints 0, 1 and 2 at its rings and nothing at the narrow contacts. The published pinout, and every breakout board made for it, call them `P0` to `P20`, so the table does too. `P17` and `P18` are the supply.

**A button's pad is no output**, though it is a contact: a press would join a high pad to ground. A button has two names, its letter and its contact's, on one pad, so a program that asks for both is refused as for any pad asked for twice.

**A serial line.** Every contact that the table offers as an output and as an input is a `Stream.reader` and a `Stream.writer` under its name (section 13, "The name of a serial line"): 17 contacts and 34 entries, where a name for each pair of them would take 272. How the controller serves them is in "The serial line" below.

**The columns of the LEDs are safe to use.** An LED lights only between a row and a column, and the firmware drives no row. So no level on a column lights anything in a program that asks for no row.

**The antenna's pads** become pins by a word of the chip's configuration memory, which the first start after an installation writes before it resets once. The Dongle leaves such pads out, because there nothing erases that memory; here the interface chip erases it with the flash at each installation, and the makers' own programs write the same word.

**The chip's temperature** is `TEMPERATURE` (section 29), by the same sensor and driver as on the Dongle. Zephyr reads the same sensor every few seconds to correct the slow clock. A program whose read meets that one is told that there is no reading.

**`MICROPHONE` is the board's own microphone**, a `Samples.input` at the pad 0.05 (section 53). The pad that feeds it and lights the red LED beside it is the driver's, and no entry names it.

**`LOGO`, `TOUCH0`, `TOUCH1` and `TOUCH2` feel a finger**, each a `Touch.pad` (sections 13 and 53): the logo at the pad 1.04, which no contact has, and the three rings. The board has a resistor of 10 megohms to the supply at each of the four, and at no other contact [H80], so no other is one. Each is one pad and no more, so that the table refuses a ring's touch beside whatever else is bound there, with both names, and nothing else beside it: no look takes the converter, a unit of waves or one of the five timers. The touch has the third counter of the slow clock, which neither the kernel nor the radio's controller has [H53, `dts/arm/nordic/nrf52833.dtsi`, `rtc2`], one wire inside the chip and one of its eight watchers of a pad's edge. The measurement of light has them in turn with it ("The LEDs").

## The I2C buses

**The one inside the board** is on the pads 0.16, data, and 0.08, clock, with resistors of 1 kilohm [H80, the V2.2.1 schematic, page 3; H53, `boards/bbc/microbit_v2`]. On it are the chip that senses motion and the magnetic field, and the interface chip [H83]:

| Part | Addresses |
|---|---|
| LSM303AGR, the sensor on both schematics | 0x19 for motion, 0x1E for the magnetic field |
| FXOS8700CQ, the sensor that the makers may fit in its place | 0x1F for both |
| The interface chip | 0x70 and 0x72, with 0x71 kept free |

**The bus inside the board has the name `INTERNAL`** and admits the addresses 0x19 to 0x1F alone. It is the word for such a bus on every board; the T-Deck's keyboard is on one. `I2C` it cannot be: that name is the bus at the edge, on this board as on every other (section 13). The addresses are bounded because the interface chip takes commands there: at 0x72 to erase and write the part of its flash that shows as a file on the drive, and at 0x70 to put the board to sleep [H83]. The range has none of its three, so a program that asks for one is refused at its load, and no exchange of ours is ever addressed to that chip. Its own exchanges are with whoever asks first, so it sends nothing on the bus that we did not ask for.

**The library `lsm303agr`** reads the first (section 37), at 0x19. On a board with the other nobody has that address, so each of its calls says so: `start` answers `NoAnswer`, and `acceleration` says the line of `explain` and goes on asking. No library reads the other. The library `compass` reads the magnetic field at 0x1E beside it (section 53). A V2 that has it would not run those of its makers' programs that use the sensor: their runtime looks for the LSM303AGR alone, and stops with an error where such a program asks for one that is not there [H85].

**How the sensor lies**, by the axes that its sheet draws on it [H85, figure 2] and the turn that the makers' runtime gives them. At rest an axis that points up reads one g [H85, 3.2]:

| The board, held still | What reads one g |
|---|---|
| Its right edge straight down, the LEDs toward the viewer | `x`, above 0 |
| Its bottom edge down, where the contacts are | `y`, below 0 |
| Flat, the LEDs up | `z`, below 0 |

So a program that rolls something to the lowest edge moves it right by `x` and down by `~y`. That is read in their code and was not seen on a board (tracker `microbit_i2c_first_run`).

**The magnetic field is counted along the same axes**, above 0 where it goes the way of the axis [H85, figure 2, its lower half], and the makers' code turns both in the same way [H85]. So on the board `x` points to the left edge, `y` to the bottom edge and `z` out of the back, for both. These three are left-handed, in the sheet's figure as on the board. The schematic has the part with both of its addresses and says nothing of how it lies [H80, the V2.2.1 schematic, page 2].

The sensors' line that tells of a new reading, pad 0.25, is shared with the interface chip and is not offered; a program asks by a timer.

**The one at the edge is `I2C`**, data on `P20` and clock on `P19`, by the published pinout [H79]. It is offered at once, though nothing is wired there on the owner's board: the board has the resistors for it, the driver is the same code with another controller, and the name is what lets a program that names `I2C` move here from a Pico. It admits every address. The firmware pays some 140 bytes of RAM for it, the state of the bus and of its controller, and a program 88 bytes and a row for each part that it names there (section 13, "A place's storage").

**The driver is ours, over the controller's registers** and not Zephyr's I2C driver. Section 13's unit starts an exchange from the engine's thread and is told of its end once, and it can give one up:

- *Zephyr's driver waits.* `i2c_transfer` holds its caller until the transfer has ended or 500 ms have passed [H53, `drivers/i2c/i2c_nrfx_twim.c`, `Kconfig.nrfx`]. The engine's thread may not wait, so each bus would need a thread with a stack, of which the firmware has no room for two.
- *It cannot be asked to stop*, so a program that ends would leave its exchange on the bus for as long as that bound.
- *What is left of the hardware is small.* The controller moves a whole exchange by DMA, with the repeated start and the stop made by its own shortcuts, and interrupts once more at its end, behind the interrupt that begins it (section 23). There is no queue to fill.

Nordic's functions for the controller's registers are used as the clock's and the reset's are, in one file of the glue. The devicetree marks both controllers as reserved, so no driver of Zephyr's takes them, and the build refuses one that is not.

**An exchange** has 50 ms at the hardware, as on the RP2040 (section 23), and each start has one report:

- *A controller is on for one exchange and off otherwise.* Off, it forgets whatever it was at [H53, `modules/hal/nordic`, `nrfx_twim.c`, which resets it in this way], and its pads are plain pins that nobody drives, whose levels the driver can read.
- *A refused address or byte* does not end the transfer by itself, but for the last byte of a write, behind which the stop is on its way: the controller holds the bus until it is asked to stop [H84]. The handler asks, and the stop is the report. Where a part holds the clock against it, the exchange ends after the 1 ms of the next item with the same answer, `NoAnswer`, unless its 50 ms are over first.
- *A stop in the middle*, when a program ends or the 50 ms are over, is the same request. The controller needs a clock that is free to make it. One that has not come after 1 ms means a part that holds the clock, and the controller is turned off, which is to take it from the bus and from the bytes. The exchange was answered `Timeout`, and the next one starts afresh.
- *A stop before every byte is through* that nobody asked for is `Unavailable`, never a short reply.
- *A clock line that is low before a start* is answered `Unavailable` at once. A data line that is low is a part that was cut off within a byte, as a reset of the board in the middle of a reading leaves it: the driver gives up to nine clocks, each half some 150 µs long, since the kernel's timer can be late by three of its ticks of 31 µs. The exchange then begins, within its 50 ms, and answers `Unavailable` only where the line is still low, as on the RP2040 (section 23).

**Priorities.** The controllers' interrupts and the kernel's clock, in whose handler the bus's alarm runs, have one priority, which the build checks. So neither finds the other's work half done, and only the engine's thread takes the lock. It is the default of Zephyr's devices, one below the radio's, so the radio's handler interrupts both. The lock masks interrupts for a call of the bus's unit, some hundreds of instructions at most, as other calls of the port do. A handler that comes late costs time on the wire and no byte, since DMA moves them.

**The rate** is 100 kHz, or 400 on the bus at the edge where its bound parts bear it (section 13, "An exchange on I2C"); the edge's resistors of 4.7 kilohms bring a line of 75 pF up in the 0.3 µs that it has there. `INTERNAL` admits 100000 alone: the interface chip hears that bus too, and what it bears is not in what its makers publish [H83]. For the fast rate the controller is given its maker's value for 390 kHz, since at the one for 400 its clock is low for 1.25 µs and the bus asks for 1.3 [H89, anomaly 219]. An exchange of a register's number and six bytes takes 0.9 ms of the wire at 100 kHz, and an interrupt.

## The serial line

What is said here holds for the nRF52840 Dongle too, whose chip has the same blocks and whose console, over USB, takes none of them (section 32).

**The controller** is a UARTE, which moves bytes to and from RAM by DMA. The chip has two. The console keeps its own on this board, and a program's line has the other. It takes any pad for either signal, by a register that names the pad of each [H87, 6.32.8]. The driver is ours, over the registers, for the reasons that the I2C driver is ("The I2C buses") and one more: Zephyr's driver hands over what came by the wish of a caller who waits in a thread.

**A half has its pad while the controller is disabled**, and a receiver that is stopped says so after the time of up to four bytes [H87, 6.32.3, 6.32.7, 6.32.8]. So the port stops the controller and begins again where the second half is configured, before any process runs, as section 13's contract of a driver allows there and nowhere later. At 1,200 baud that wait is about 40 ms.

**The speeds.** The controller makes a list of them and none between, 18 from 1,200 to 1,000,000 baud [H87, 6.32.9.27; H88, 6.34.9.27], so each entry lists the 18 as what it admits of `baud` (section 13, "The board's side"). **1,000,000 is the highest**: the maker states no more for the block. What the chip makes lies within 0.5 % of each, but for 460,800, which is 0.8 % slow, 230,400, 0.6 % fast, and 921,600, which is 941,176 and so 2.1 % fast: a part whose own clock is as far off the other way does not understand it. The figures hold with the crystal, which the firmware keeps on for good.

**The receiver writes one ring**, 128 bytes behind the reader's room in the place of its device, for as long as it listens: at the ring's end the chip's own shortcut begins it again, with no handler between two bytes. A ring is one thing where two rooms in turn are two with an order, and nothing has to be handed to the controller in time. A byte is copied once, from the ring to the reader's room.

**How far the ring is written, the controller tells nobody** before its end. Two timers of the chip tell it, joined to the controller by the chip's own wires:

- *One counts the bytes that arrived.* A byte's number is its place in the ring, and the interrupts come at each 32 bytes.
- *One measures the silence.* Each byte sets it back, and three bytes' time behind the last one it interrupts. So a frame shorter than 32 bytes is handed over 30 bits behind its end. In a flow without a pause a byte waits for up to 32 others: 33 ms at 9,600 baud and 267 ms at 1,200.
- *A byte is counted before it is written* [H87, 6.32.3]. It is taken as written once another was counted behind it, or once the second timer says that a byte's time has passed since, and never sooner. The timer is read behind the count, so a byte that comes between the two only makes it say less.

**The timers beside the radio.** Zephyr's Bluetooth controller of the pinned version takes TIMER0 for the time of its events and TIMER1 for the turn from receiving to sending, in both boards' configurations, and says so in no devicetree [H53, `subsys/bluetooth/controller/ll_sw/nordic/hal/nrf5/radio/radio_nrf5_resources.h`, with `BT_CTLR_TIFS_HW` and `BT_CTLR_SW_SWITCH_SINGLE_TIMER` off]. The micro:bit's console counts with TIMER2. **The line has TIMER3 and TIMER4**, on both boards; the build refuses the radio's two. The wires are channels of the chip's PPI, of which 20 can be programmed: three for the line, drawn from Zephyr's allocator, which leaves out those that its controller names [H53, `soc/nordic/common/gppi_init.c:21`].

**What the count cannot vouch for is lost, and the receiver begins anew.** There are two cases, and one way out of both:

- *A damaged byte.* The controller tells of an error and does not write the byte, but the ones behind it [H87, 6.32.4]. Whether it counts the byte the specification does not say, and the nRF52833 was seen not to (the nRF52840 was not asked), so from there on a number may be another byte's place, and what the ring has there is old. Nor does it say which byte it was, where the handler comes late.
- *A handler that comes too late.* With more than 112 bytes waiting, the ring may be written over while it is copied. The handler has the time of 80 bytes behind an interrupt: 0.8 ms at 1,000,000 baud and 7 ms at 115,200.

In both, all that was not handed over is lost, at most what came since the last interrupt; the receiver is stopped, emptied of the up to four bytes that it holds, and started. What came is counted into the loss up to then. Behind a damaged byte that is up to 31 good ones in front of it, and those of about five bytes' time behind it; the count is short by the damaged byte itself where the chip does not count it, as the nRF52833 does not, and by what comes while the receiver stands still, which is nothing where the handler comes within a byte's time. To go on without the stop would keep them, and has to rest on what each chip was seen to do (tracker `uarte_damaged_byte_uncounted`). A start in the middle of a byte can take a part of it for another, as any receiver can behind an error.

A stop that the controller tells of and nobody asked for is passed over: Zephyr's driver of the same block has met one beside a room's end [H53, `drivers/serial/uart_nrfx_uarte.c`], and a receiver that runs is not emptied. A reader that ends while the receiver is being stopped, or with an error that the handler has not seen yet, takes the whole loss with it: what comes until the receiver has begun again is told to nobody, since the bytes of the two holders could be told apart only by their count, which comes as the receiver is emptied. The next holder's stream begins with the receiver's new start, some five bytes' time behind the end, and every loss behind that is told to it.

**A transfer** is one that the controller makes from the writer's room, which lies in RAM. Its end stops the transmitter, by a wire, and the transmitter's own word that it has stopped is the one report: the last bit has left then. A holder's end under `drop` asks for the same stop, behind the byte that is on the wire.

**What keeps an arena.** The ring and the writer's room are places of an app, and the controller follows them by itself (section 13, "A place's storage"):

- *A process ends, or faults*: what arrived is dropped by its count, and the controller goes on writing the same ring, which is still the place's.
- *An app is stopped*: the same, since what is bound stays bound.
- *The engine is given up*: the port's quiesce has the receiver stopped and emptied, which writes the ring for the last time, and leaves a transfer that is out to its end. The port is quiet when both have been told of by the controller, and no sooner.
- *The chip starts again*: its reset stops the controller ("Starts").
- *The firmware fails*: nothing is handed on. The kernel's handler ends in a halt, and the watchdog in a reset.

**Behind an engine's end** the controller is off, both timers are, and the pads are inputs with their pull-up, the level of a silent line.

**Priorities.** The three interrupts have one priority, that of Zephyr's devices, and one handler, which looks at all there is. The lock masks interrupts while at most 16 bytes are copied.

**What it costs.** A program that names a line pays for its places, a reader's 420 bytes and a writer's 292 or so; one that names none pays nothing. The firmware has 28 bytes of state and flags in RAM, and 7.5 KB of flash, most of it the entries.

**Rejected**: *two rooms in turn*, which need the next room named in time and an order kept between the two; *an interrupt for each byte*, 100,000 in a second at the highest speed, which also comes before the byte is written; *the kernel's timer in place of the second one*, which adds an alarm to the clock's queue at each frame, and time that no byte has set back; and *a stop of the receiver at each silence*, by which its own count is exact, and which loses what arrives meanwhile.

## The SPI bus

**`SPI` is at the edge**, on the contacts that the published pinout gives it [H79]: `P13` the clock, `P15` the data out and `P14` the data in. `P16`, which that pinout has beside them for a part's select, is the select of the examples, and any output of the table can be one. The driver and its controller are section 30's. The two I2C buses keep the controllers that they have, since this one shares its number with neither.

## Timed pulses

**`PULSES` times them on any two contacts** that the project file names, such as `P1` for the line and `P2` for the trigger, which are two of the large ones. Section 43 has the recorder and what it takes of the chip. The arena is as large as without it.

## The waves and the speaker

**A wave (`Pwm.output`, section 29) is made on the three rings, `P0`, `P1` and `P2`, and on `SPEAKER`**, the board's own loudspeaker. Three are made at once:

| Name | Pad | The unit that makes its wave |
|---|---|---|
| `P0` | 0.02 | PWM0 |
| `P1` | 0.03 | PWM1 |
| `P2` | 0.04 | PWM2 |
| `SPEAKER` | 0.00 [H80, the V2.2.1 schematic, pages 2 and 3] | PWM2 |

The chip has four units, each with four channels and one period for all of them [H87, 6.16], and section 29 gives an output its counter for itself. The fourth unit is the one of `PULSES` (section 43). So two of the four names have one unit, and a program that asks for a wave on `P2` and for `SPEAKER` is refused at its load with both names said, by section 29's rule. The two are these because of what people build: a distance sensor that beeps needs `PULSES` and the speaker, and a robot two servos and the speaker. Only the wave of `P2` is given up beside the speaker: as a pin, an analog input, a line of pulses or a serial line it works on.

**The LEDs need no unit.** They are scanned by a process over plain pads ("The LEDs"), and a tone sounds with no work of the processor, so neither disturbs the other.

**What is behind `SPEAKER`** [the same schematic, page 2; V2.0.0 has the same part values]: the pad leads through 4.7 kilohms and a capacitor of 100 nF to a transistor, which a resistor of 100 kilohms holds off, and the transistor switches the loudspeaker. So a level that stays, high as well as low, leaves the loudspeaker without current once the capacitor has charged, after some tens of milliseconds. No end policy and no program that stops in the middle of a tone can heat it, and the entry has every end of its kind. The interface chip can drive the same transistor, and in normal operation does not.

**`SPEAKER` is a wave**, where the T-Deck's entry of that name takes samples alone (section 41). There a converter and an amplifier take samples, and a wave could not be given to them; here a transistor takes edges, and a wave is exactly that. The library `tone` and every example that plays with it run with one line changed, `speaker = "SPEAKER"`, and a tone costs one call and no memory for samples. It takes samples too, by another entry ("Sounds, sample by sample").

**The driver is ours, over the unit's registers**, and not section 30's over Zephyr's driver. Four facts ask for it:

- *The rings are plain pins first.* Zephyr's driver takes a unit's pads when the firmware starts and holds them low from then on, and section 30 makes the levels of such a pad by the unit, where a level of less than 2.4 ms may never show. A select of a part, the trigger of a sensor or a serial line on a ring would not bear that. Here a pad is the unit's while it makes a wave and at no other time, and a program that asks for no wave has the pads as if there were no unit.
- *One unit serves two pads*, of which the other must not move. Zephyr's driver connects all that the devicetree gives it.
- *The unit tells of its stop*, in an interrupt, which Zephyr's interface does not pass on. So a new period begins some microseconds behind the old one, and not up to an eighth of it, which a row of notes lets one hear.
- *Memory.* Zephyr's driver, its timers and section 30's state take some 110 bytes for each output on the Dongle, and this one 14. The firmware has little left ("Memory").

**How a wave is given, changed and ended:**

- *From rest*, the pad is an output at low, the unit is given the pad, and is started.
- *A new high time* is one number in memory, which the unit reads for its next period. A high time of 0 or of the whole period is a number too, so the beat goes on under it. With no wave before it, it is a plain level of the pad, and the unit stays off.
- *A new period* asks the unit to stop, which it does at the end of its period [H87, 6.16.2]. Its interrupt then starts the new wave, or none if the last call was a level. Of several calls before that the last one counts. A call keeps interrupts out while it changes what the handler reads, some hundred instructions. Divider and period are written only to a unit that stands still, as the specification asks [H87, Table 26].
- *An end*, by any policy but `hold`, takes the pad from the unit at once and may cut a pulse, as section 29 allows. The unit runs out its period with no pad. A wave that is asked for meanwhile waits for that.

A wave that was left under `hold` goes on until the chip starts again. No engine follows another in one start of this board's firmware (section 28), so no later program meets it.

**What a pad gives**: 2 mA, and 1 mA at the least, with 0.4 V lost [H87, 6.8.3, standard drive]. That lights an LED with its resistor and steers a servo, whose supply is its own. It does not drive a motor or another loudspeaker.

**Rejected**: *waves on every contact*, which the chip could make in turns. Three at once would be the limit still, and which contacts exclude each other would be a table to learn; it comes back with a board for servos that has them elsewhere (tracker `microbit_waves_elsewhere`). *The speaker on the unit of `PULSES`*, which takes the beep from the distance sensor.

### Sounds, sample by sample

**`SPEAKER` is a `Samples.output` too** (section 49): a second entry of the same name, with the same pad and the same unit. The line of the project file stays as it is, and the type that the program states picks between the two, as `P0` is an output or an input. Each has what it is good for. A tone as a wave costs one call and no memory. A sweep, a mix or a voice is samples, 16,000 a second, which the unit takes from memory by itself. The loader refuses a program that asks for both, or for sounds and a wave on `P2`, and says both names.

**How a unit plays samples.** It makes pulses at one pace and takes the length of each from a list in RAM by its own DMA [H87, 6.16.2]. The transistor and the loudspeaker follow the mean of the pulses. What the unit's clock of 16 MHz gives:

| Samples a second | Pulses a second, the carrier | Lengths of a pulse | How a sample is played |
|---|---|---|---|
| 16,000, the rate of every sound | 32,000 | 500, close to 9 bits | Two pulses |
| 8,000, which a program makes of 16,000 by sending each sample twice | 32,000 | 500 | Four pulses |
| Rejected: 16,000 | 16,000 | 1,000 | One pulse, whose whistle young ears hear |
| Rejected: 16,000 | 64,000 | 250 | Four pulses, with half the lengths |

**The carrier cannot be heard**: it is at 32,000, and what the sound puts beside it begins at 24,000, where nobody hears. A rate of 16,000 leaves mirrors of its own between 8,000 and 16,000, as at every output of samples with no filter behind it. They are weak for a voice, whose strength lies far below. The pace is the unit's own, and no handler and no program has a part in it: 500 steps and two pulses are 16,000 as exactly as the board's crystal, which runs from the start of the firmware on.

**The two runs of section 49 are the unit's two sequences**, and each run always is the same one. The unit goes from one to the other by itself, between two pulses, and so around and around. What keeps it from playing a run twice is its own shortcut: it stops at the end of the newest run. The next run takes that order back and gives its own, by one register. So a handler that is late, or a processor that stands while the flash is written, is heard as silence and never as a buzz.

- *The stop comes one pulse into the last sample*, at most 31 microseconds after the unit has told of it. Whoever gives a run within that time has it begun by the handler of the stop, and not by a wait.
- *A run that is given in the moment in which the unit stops* does not join: the glue looks behind the change of the shortcut whether the newest run has ended, and if it has, the unit is stopped and begun anew. This is the one moment that section 49 allows a click: what the unit played of the new run until then, one pulse as a rule, is heard again, and more only where the giver was held up just there, at most the run once.
- *The unit counts its rounds*, 65,535 at most, which is 17 minutes of sound with no rest. There it is started again by its other shortcut. The sample before it is then half as long in the model; the specification does not say when such a start counts.

**Rest is low**, where the transistor is off. That is the port's word to the driver (section 49), and the way from there to the middle of a sound takes 8 ms and is heard, if at all, as a soft thump. No silence goes before a sound, since nothing has to wake. While a sound is silent within itself the pad has pulses of half the period and the transistor carries a current: the resistor of 100 kilohms bounds it, through the capacitor, to some milliamperes, whatever the samples are (computed from the part values above). So no level harms the loudspeaker, and the port plays each as it is.

**The lock keeps out the unit's own handler and no other**, for the radio must not wait for a run to be made. The handler makes one in each 8 ms, above the engine and below the radio's first handler, which keeps the times on the air. The radio's others have the same priority as this one, so each may wait for the other, at most for the two runs with which a sound begins.

**It costs** the program that names it the 5,180 bytes of section 49, out of the arena. Of one process that states no memory it takes 5 KB of its heap of about 68. A program that does not name it pays nothing. Half of the 1,024 bytes of its runs are unused, since a level here takes two bytes and not four; the plan has them go with the Pico's port (L5.5). The firmware keeps 22 bytes of its own, and its code is 4 KB longer.

**A firmware that fails** leaves the unit at most two runs, behind which it stops by itself. The failure stops it at once all the same.

**Rejected**: *the unit's shortcut from its second sequence to its first at each pair of runs*, as the makers' runtime has it: it cuts the last sample of each pair in half, and the sound is two parts in a thousand too fast, more than section 49 lets a port be. *A list that is filled behind the unit's back while it repeats*, which needs no order to stop and makes a late handler a buzz. *Rest in the middle*, which saves the two ways and leaves the transistor with a current between two sounds.

## The contacts that measure a voltage

**Six contacts are an `Analog.input` (section 29): `P0`, `P1`, `P2`, `P3`, `P4` and `P10`.** They are the contacts whose pads reach the chip's converter, its inputs 0, 1, 2, 7, 4 and 6. The chip has two more: the microphone is on one and nothing on the other [H80, the V2.2.1 schematic, page 3; H87, 7.1]. `P3`, `P4` and `P10` are columns of the LEDs too. With no row driven the LEDs draw nothing there, and a program that shows something on them is refused one of these as an input, since a pad has one holder.

**`read` is a part of the supply, and `microvolts` is measured against the chip's own reference.** The supply of this board is no constant: 3.3 V from the cable, and less from two batteries. The chip can hold a voltage against either [H87, 6.21.1], and each of the kind's two scales has the one that makes it true:

- *`read`* against the supply: a knob between `3V` and `GND` reads the same whatever feeds the board. The makers' own runtime measures so [H107].
- *`microvolts`* against the reference of 0.6 V inside the chip, with a full scale of 3.6 V, which no contact may reach. A sensor that answers in volts reads the same on a battery as on the cable. Against a supply that is taken for 3.3 V it would read a fifth too much on batteries that are half empty.

Both have an error of up to 3 % from the chip [H87, 6.21.8]: a knob at its end reads 65535, or up to three hundredths less. The offset at `GND` is stated for a converter that has calibrated itself, which this driver does not ask for: it would be a wait and a state at the start for what is expected to be a few counts of 4,096. The board's first run measures it (tracker `microbit_sound_first_run`). The answer has 12 bits, of which about 9 are steady.

**What may be joined.** The converter takes the voltage for 10 µs, which serves a source of up to 100 kilohms [H87, Table 42]. A ring has a resistor of 10 megohms to the supply, so an open ring reads some high number and not 0, and a source of 100 kilohms reads up to 1 % high. The other three have none, and read anything while nothing is joined.

**Several contacts are measured in one program, and none beside the microphone.** Each input of the converter is a pin of the table. A contact has its own beside its pad, and the microphone has all of them.

**The driver is ours here too.** Section 30's asks Zephyr for a conversion of a channel that was prepared at the start; six inputs, each against two references, are twelve, and the chip has eight channels [H87, 6.21]. With the registers a read prepares the one channel that it uses, starts the converter, looks for its events with a bound on them together, stops it, and turns it off. That is a wait for a time which the chip fixes, as sections 11 and 29 have it, about 14 µs, with no interrupt, no signal and two bytes of memory, where Zephyr's driver keeps about 300. A handler of the radio's only makes it longer: an event stays until it is looked at, and the bound counts looks and not time. A converter that has stopped answers 0 behind the bound, after some 200 µs, and is turned off as after any read.

## The LEDs

An LED stands between each of five rows and each of five columns, and is lit while its row is high and its column low. Each column has a resistor of 105 ohms, and a row none [H80, the V2.0.0 schematic, page 2]. The rows are pads 0.21, 0.22, 0.15, 0.24 and 0.19, which nothing else uses, and the columns are the pads of `P4`, `P7`, `P3`, `P6` and `P10`, in that order.

**The table offers the pads and no screen.** They are the outputs `ROW1` to `ROW5` from the top and `COL1` to `COL5` from the left, the names that CircuitPython gives them. That is the owner's decision of 26 December 2026: the base is the raw pads, and what makes a screen of them is a library.

**One pad has one holder, whatever its name.** `COL1` and `P4` are two entries on one pad, as a button's two are, so a program that asks for both is refused at its load, with both names said.

**`ROW1` is a `Light.row` too** (sections 13 and 53), and as one or the other a program has it. Its pad is no input of the converter, and none of the rows' is, while the columns 1, 3 and 5 are [H87, 7.1]. So light is not a voltage here: the pad's own edge stops the counter that times a touch, and a voltage, the microphone and its converter go on beside it. Before the row is let go of the processor waits twice 62 µs, two steps of the slow clock each, for a stop and a start of the counter to take effect, which is 124 µs at each measurement and 720 of its clocks for each unit of fuel that the call costs. The firmware keeps 12 bytes of RAM for it.

**A row is driven with the chip's greater strength.** It feeds up to five LEDs at a time, more than the ordinary strength gives, and a pad that gives less makes a full row darker than one with a single LED. With the greater strength some of that difference is left. Zephyr's own driver of these LEDs does the same [H53, `drivers/display/display_nrf_led_matrix.c:476`]. Which pads are strong is stated in the firmware's devicetree, beside its ports.

**A row that nobody drives is dark**, and nobody drives one unless a program does or asked for it:

- *From the reset on* the chip drives no pad, and the firmware none of these.
- *At a load* each device that the program asks for is let go before the program runs.
- *When the holder ends*, by its return, a fault, a stop or a halt, the engine resets each of its devices (section 13, "Ends"), which lets the pads go. The end policy `release` is the default, and the examples' project files state no other. A program that asks for `hold` or `high` on a row gets that, and the row can stay lit: the first of two exceptions.
- *When the firmware itself fails*, the second, nothing moves the pads until the watchdog resets the chip, within eight seconds, and the row that was lit then stays lit for so long.

**The library is `grid`**, with no C (section 37, "Work that goes on apart"). A process of the program holds the ten pins and shows one row for 3 ms, which is 66 pictures a second at the most. A row lasts its 3 ms from the engine's reading of the clock at its beginning, and longer by the turn of the engine that another process is having when they are over, or by a handler: the longest is that of a microphone that records by the denser codec, some 1.35 ms (section 53). The scan lets the row go dark, sets the columns and then lights the next row, so no LED shows what is meant for another row. A program names the library, and its project file has the ten lines of pins and the table of the process.

**Rejected**: a kind of device for the LEDs with a scan in the firmware, by a timer above the engine. It would be steady whatever the program does, but it is a kind, a driver and a board's timer for one part of one board. It comes back if the board shows that the process flickers beside one that computes (tracker `microbit_leds`). Also rejected: levels of brightness, which need a wave within a row's turn that no process can make.

## The clock

The kernel counts 32,768 ticks a second, as on the Dongle (section 32, "The clock"), and all that is said there holds. The oscillator is the chip's own and not a crystal. Zephyr corrects it against the fast crystal, which the board's description states as good to 250 parts in a million: 22 seconds a day.

## Memory

A firmware is linked with a fixed arena for the engine, which was the most that left 1.5 KiB for the board's next drivers (section 30, "Arenas"); of these the waves have taken 42 bytes, the converter two and the speaker's sounds 22. In KiB:

| | |
|---|---|
| RAM | 128 |
| Zephyr with its Bluetooth, the port and the console | 43.6 |
| The engine's arena | 82 |
| Nobody's | 2.4 |
| Flash of the firmware | 324 |
| A program's image, at most | 132 |

**The firmware hears and sends messages too** (section 53), which by themselves would take 8.2 KB of RAM and 28 KB of flash more than one that only serves a phone. Of that some 5 KB and 19 KB are paid by two things that this board's firmware does without:

- *The digest of Bluetooth's table*, which needs a cipher and a heap for it, as on the Bangle.js 2 (section 40). A phone that is not paired then reads the table anew at each connection, which Bluetooth asks of it where the table can change (section 31), in the place of a comparison.
- *The controller's code for speed.* It is built for size. Its turn-around is measured on this board before that is believed (tracker `radio_turnaround_on_nrf52`).

**The arena is 4 KiB smaller than without messages,** which is a second of a recording (section 53, "How long").

A program that states no size is given, for each heap, its share or what the arena has left (section 12, "What a board gives a shared heap"). The figures below follow from the sizes of section 16 and are replaced by the loader's own once the check on QEMU prints them ("Verification").

**A program of one process** gets a heap of about 68 KB, one of three about 17 KB each, and one of four about 11 KB each. Of the examples, by the load of each on a host, one of a single process is given 67 to 73 KB by the devices that it names, and one that lights the LEDs from a second process, which states its heap, 55 to 64. At about five the least heap of each no longer fits; it depends on their stacks and mailboxes, and the loader says it. Such a program states its heaps. `smlm run` says what the board gave when the program runs out of it.

**A stated heap** is reserved as stated or refused: up to about 68 KB for a program of one process.

**The least that runs** is small: `blink` runs in an arena of 8 KiB with a stack of 1 KB and a heap of 2 KB, both stated (section 16).

**A program that does not fit is refused at its load**, which for a program that leaves its heaps out happens only where the arena does not hold them at the least heap; `smlm run` says so, and what may help (section 28). Nothing on the board changes but the slot.

**What the radio costs a program that names nothing of it** is the memory and no power. The code, its storage and its stacks are the firmware's and take 28 KiB of RAM and 124 of flash, whatever a program names. But the controller starts when Zephyr's host is enabled and not before [H53, `subsys/bluetooth/controller/hci/hci_driver.c` lines 999 to 1008], and that is done by the driver's thread, which is made only for a program with a line of `BLUETOOTH` or `RADIO` (section 31). So nothing is on the air, no interrupt of the radio comes, and the chip's clocks run as they would without Bluetooth. Of time such a program pays what section 31 counts ("Costs"): a test in two places, and two short calls in each interrupt. That it takes no more current is concluded from this and was not measured.

Of the examples in the repository:

| Example | Runs |
|---|---|
| `heart`, `marble`, `thermometer`, `beacon`, `battery` | As they are |
| `blink`, `restart`, `remote`, `lamp` | With `led = "P0"` and an LED wired there |
| `button`, `candle`, `color_lamp` | No: they need a strip of color LEDs, whose driver this port does not have |
| `tune`, `melody` | With `SPEAKER` as their speaker; `melody` also wants a button and a lamp of its own, which are `A` and a wired LED |
| `rgb_lamp` | With an LED of three colors at `P0`, `P1` and `P2`, and no tune beside it |

**One firmware, with the radio.** It has everything that the board can do. A second one without Bluetooth would leave a program 29 KiB more: 16 KB of heap for a program of one process that states nothing, a stated heap of up to about 97 KB, some five to eight processes that state nothing, and fifteen seconds of speech in the place of ten. No example in the repository needs that. What it would cost is a choice before the first program, by a question that a person cannot answer yet, where whoever takes the wrong file is told that their board has no `BLUETOOTH`; and a second file to build, to try on the board and to offer at each release. The owner decided for one (1 January 2027).

**Rejected**: one firmware without the radio, which keeps Bluetooth from a board that has it; and a smaller default for all boards, which takes a heap away from programs on boards that have the room.

## Flash and installation

The firmware has the first 352 KiB, the slot the next 136, header's unit included, and Zephyr's storage the last 24, where the board's description has it. No image that the repository builds has 30 KB, so the room is the firmware's, which gains a microphone, recorded sound and messages. `spec/slot` states the slot's place. No loader stands before the firmware, as on the nRF54L15.

**A firmware is installed over the board's drive.** DAPLink erases the whole flash before it writes a dragged file [H81, `source/daplink/drag-n-drop/flash_manager.c:99`], so no program of an earlier firmware is left. The file holds the slot's header unit all the same, erased, for a tool that erases only what it writes. A debugger's tool can install it as well.

**The person's way back** is the same drag of any other file, such as the makers' own program. The interface chip is never written, and it needs nothing of the nRF52833's firmware for it.

## The console

It is section 24's, with this chip's peripheral: a UART with DMA to the interface chip, one interval of the report counted as one opening, and a reception that an error ends and the handler begins again. Four things are the board's:

- *The rate is 115,200 baud.* The makers warn that characters may be dropped toward the board above 9,600, for want of lines that hold a sender back. The interface chip takes from USB only what it has room for [H81, `source/daplink/usb2uart/usbd_user_cdc_acm.c`], so it drops nothing on that way; the nRF52833 receives by DMA in both modes; and a load sends one frame, waits for its answer, and sends a damaged one again. The largest program takes 18 s on the wire, and one of the examples well under a second. A faster rate is a measurement away (tracker `microbit_first_run`).
- *A timer of the chip counts what comes*, since the line has no wires for flow control. Without one, Zephyr's driver can lose count of a character that falls at the end of a silence [H53, `dts/bindings/serial/nordic,nrf-uarte.yaml:33`]. The build refuses a console without it.
- *The receive pad is held high.* Without a computer, on a battery, the interface chip sleeps and lets go of the line, and a floating pad would be heard as characters without end. The build refuses a console without a pull on the devicetree's second group of its pads, which is where each board has the receive pad.
- *`smlm` knows the port by DAPLink's numbers*, 0x0D28 and 0x0204, which other makers' boards have too. They make a port a candidate and no more: `smlm` opens it, listens, and writes to it only once it has said the identity line. The end of a break on the line resets the board, also where none began [H81, `source/daplink/usb2uart/usbd_user_cdc_acm.c`]. `smlm` sends none. On a Mac the board starts again all the same when the last program closes the port, as a V2 showed; that the Mac's driver sends such an end there is concluded, and was not seen on the bus. So a program that `smlm run` has just loaded starts twice, and a load mode that a stopped `smlm` leaves is over.

## Starts

**Why the board started** is read from the chip's record, as on the Dongle, and no start is taken for an installation's. The record adds up the reasons of every reset until a program clears it [H87, 5.3.7.11], and this firmware clears it in each start. So what fails behind that stands there alone, and a failure with another reason beside it is taken for one of a firmware that was on the board before: whoever installs this one resets the chip after it. It is then no failure, and the program runs. A mark in RAM that says whose failure it was is no alternative, since the chip vouches for no RAM behind its watchdog's reset [H87, 5.3.6.8], and a failure of the firmware's own could go unsaid. Two mistakes are left, each made once and then no more: a failure between a reset by software and the read of the record goes unsaid; and the other firmware's watchdog, which runs on through the installation, is told as a failure where this firmware cannot feed it, by its period or its number of registers. The button on the back, and an installation's end, reset the chip through its debug port [H81, `source/family/nordic/target_reset_nrf52.c:27`]. The specification calls such a reset a soft one [H87, 5.3.6.4], whose reason is the one of a reset by software; that the chip records it is to be seen on the board. A start is the load mode only after a failure, or by the mark that a load leaves with a reset by software, and every other start runs the program.

**A failure ends in the load mode**, by the watchdog of eight seconds, as on both other boards. The firmware shows nothing by itself: the board's lights are the LEDs, which only a program scans, and the lights of the interface chip.

**A start behind another** (section 14, "Quiescence"). Every reset of this chip resets its peripherals, so no transfer of one start reaches into the next, and the firmware has nothing to stop when it starts. A place of a kind may lie in the arena on this board.

- *What follows memory by itself* is a peripheral with EasyDMA: the serial controllers (UART, I2C, SPI), the radio and its ciphers, the converter, the PWM units, I2S, the microphone's, NFC's and USB's [H87, 4.7, Table 5].
- *The ways this board starts again*: the supply comes back or was too low; the watchdog; a lockup of the core; the firmware's own reset by software; and the button on the back or the end of an installation, for which the interface chip resets the chip through its debug port [H81, `source/family/nordic/target_reset_nrf52.c:27-61`], a soft reset like the firmware's own [H87, 5.3.6.4]. The specification's table has each of them reset the peripherals, and the two that this board does not use as well, the reset pin and a wake from System OFF [H87, 5.3.6.8].
- *The errata take none of it away*, in the three editions that there are for this chip. Two come near: three registers of the clock keep their values, none of which is an address, and the USB block may keep a state of its own, which no firmware of this board turns on [H89, errata 36 and 223].
- *Zephyr's start stops nothing by itself* and trusts the reset before it (section 24, "A start behind another"). Here it may.
- *Outside of this* is a reset of the core alone, which a debugger can ask for [H58, B1.5.16] and the specification's table does not have. The interface chip's own resets are not of that sort [the same H81 file, lines 63-68]. Whoever makes one resets the chip before the firmware runs on.

## Security

Whoever holds the cable may install any firmware, by the makers' design, and may load any program, by section 28's decision. Neither is more than on the nRF54L15-PDK. The image, the header and the frames are judged by the same code as there. The table offers no pad that reaches the interface chip but the speaker's, which that chip drives only when it speaks itself, through a resistor that bounds what the two can do to each other [H80]. The bus inside the board does reach the interface chip, which would erase its own flash and sleep on command, and there the entry's range of addresses is what keeps programs from it ("The I2C buses"). The range is the table's and is judged by the loader, so no program and no project file can widen it.

## Verification

- **The table**, on a host: each name against the pad of the published pinout; an output's levels and ends; the pulls that each input admits; and no output at a button.
- **The LEDs**, on a host: the image of `heart` runs over the board's table, and the test looks at the pads as an eye does. One row is lit at a time and each in its turn, for 3 ms and at most a third more; no column changes while a row is lit; and what the passes show is the heart, while a process computes beside it.
- **The buses**, on a host: the kind's conformance cases, on each of the two buses, over a model of the controller, its registers, its shortcuts and its interrupts; beside them a line that a part holds before and within an exchange, a stop that comes early, exchanges of one way behind those of the other, and one bus that a part holds while the other works. Seeds: a stop with no bound, an early stop taken for a reply, a free line that is clocked on, and the last exchange's count taken for this one's. In the table: the pads, and the addresses that each entry admits.
- **The serial line**, on a host: the cases of every driver of a stream and of a line's two halves, over a model of the controller with its timers and wires. Beside them: a flow with no silence, and its interrupts counted; a handler that is late by each number of bytes up to five rings; a damaged byte at each place of the ring, with a chip that counts it and one that does not; the bytes that a stopped receiver held; random runs whose numbered bytes are all taken or lost; the pads and the speeds; and an engine given up, whose memory is written no more once the port is quiet. Seeds: a byte taken as it is counted, a ring read that was written over, an error passed over, what the receiver held left there, a step of the count missed, the word of a stop that nobody asked for believed, a receiver that goes on, and one called quiet before it has stopped. On a board: the firmware `microbit_serial_line` with nothing wired, and `microbit_serial_wire` with a wire from `P1` to `P2`.
- **The waves**, on a host: every case of section 29's outputs, from the table through the driver, over a model of the unit's registers that stops at the end of a period and tells of it: every wave is whole; a new period follows the old within the handler's time; of several calls the last one's wave comes; each end, from a wave, a level and a start that waits; a pad that makes no wave is never the unit's, and the speaker's wave leaves `P2` alone; `P2` and `SPEAKER` as waves are refused together, and every other pair of the four is not. Seeds: a period written to a unit that runs, a pad left with the unit, and a handler that comes in the middle of a call. On a board: a tone, a servo and a dimmed light together, heard and seen.
- **The sounds**, on a host, from the table through the drivers, over a model of the unit that plays lists as the specification has it: what the pad's pulses are is what section 49's driver made, each sample for two pulses and with no gap between two runs, past the last round of the unit's count; a handler that is late by any time up to three runs, and a run that is given at each step around a stop; rest is low before, between and behind; each end, in the middle of a sound; the run that the unit reads is never written; and `SPEAKER` twice, or beside `P2` as a wave, refused with both names. Seeds: a list that is repeated, a stop that is not looked for, a sample for one pulse, and a port that is quiet while the unit reads. On a board, by ear: a tone, a sweep, a start and an end with no click, and a sentence.
- **The voltages**, on a host: each input against the pad of the pinout; both scales at their ends; the reference of each; a converter that never ends, which holds no read for longer than the bound; and the pad taken from everything digital. Seeds: one reference for both scales, and a wait with no bound. On a board: a wire from `P0` to `3V` and to `GND`, on the cable and on a battery.
- **The marble**, on a host: the image of `marble` runs over the board's table and a sensor that answers as the data sheet has it, once deaf to a first question, which the library `lsm303agr` starts and reads. The dot is seen in the middle, then rolling to the corner that is low, and then along the edge.
- **Whose failure it was**, on a host, over a model of the chip's record: a watchdog's reset and a lockup of this firmware's own, each held back with any bytes in RAM; the same two of another firmware's before an installation, which are not; a start by power; and a command's reset. Seed: a failure counted whatever stands beside it.
- **The firmware**, on a host, by the ready-made firmware's test: loads, a stop, the watchdog, power lost at each write, a program that a phone sees, for which the radio is started, and one that names nothing of the radio, for which it is not.
- **A failure, seen on a board**: a firmware that hangs a second after its start comes back in the load mode with no hand and takes the next `smlm run`; so does one that hangs with interrupts masked, one whose processor faults, and one that stops as a failed check of the controller stops it. Seed: the hung firmware with no watchdog started, which stays hung until the button on the back.
- **The memory**: on QEMU's Cortex-M4 a program that states no memory runs in the firmware's arena, beside a larger table, at every run of `make zephyr-qemu`, with a grant, which the check prints and holds to the largest heap that fits. `blink` with nothing stated runs in an arena that its demand at the least heap just fills, by the loader's own statement, and is refused for memory in one that is a word short of that. Seed: a loader that reserves every shared heap at its share; the program is refused in the firmware's arena. On a host each example that runs on this board as it is, and each program of its page and of the pages of its microphone and its recordings, is loaded over the board's table in an arena of that size, and the check names the one that does not fit. The steps of its tutorial run on the page's board, which has the same arena (section 51). Seed: a program that states a heap of 90 KB.
- **The builds**: the bound of the engine's stack, the range of each file, the slot's place and size, the pads of the ports and the console's timer are each checked. That `strong-gpios` names the rows' pads is checked nowhere, since no build has both the devicetree and the table: a pad left out there makes a row that is darker when full.
- **On the board alone**: everything that is the chip's and the interface chip's. Tracker `microbit_first_run` has the list.

## Risks and open questions

- **Of a board, exchanges with the motion sensor have been seen,** a thousand in a row, programs loaded over the cable, and the heart on the LEDs. A controller that is stopped in the middle of a read lets go of the lines and of the bytes, and starts afresh: 172 reads of 200 were stopped there, and the next engine read the sensor (`records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0`). Still to be seen, since the model cannot show it: that a bus is free for the 4.7 µs that a part may require at 100 kHz between two exchanges in a row; and which way the sensor lies, which the example takes from the makers' own code [H85]. Tracker `microbit_i2c_first_run`.
- **Of a board, a chime was heard, and no voltage has been read** (tracker `microbit_sound_first_run`). Of the chip's behavior two things are taken from its specification and from the makers' runtime, which does the same: that a pad leaves a running unit as its name is taken from it [H87, Table 26; H107], and that a stopped unit leaves the pad at its plain level [H87, 6.16.2].
- **Of sounds made of samples one sentence was heard on a board, beside the radio** (tracker `microbit_sounds_first_run`). How loud a sound is there, which the library makes at an eighth of full scale for every board, and whether the way from rest to the middle is heard, only an ear can say. Of the unit two things are taken from its specification: that its stop by the shortcut ends the list with no value of the next run [H87, 6.16.2 and 6.16.5], and that a length of 0 gives no pulse.
- **The microphone and a contact that measures a voltage are refused together**, since the converter does one of the two at a time (section 53, "The microphone"). What one voltage would take from a run of the microphone's is not measured.
- **A sensor that the makers fit in a later revision** with an address outside 0x19 to 0x1F would be refused until the table admits it.
- **The interface chip's firmware** was read in one release, 0257. A board of revision 2.00 has an earlier one and another chip, of which only the UART's source was read.
- **The radio with a clock that has no crystal.** Zephyr's controller allows for the stated error; a connection that lasts has not been seen on any board with such a clock.
- **The serial line has been seen on a board with nothing wired.** Its receiver hears a pad that its transmitter sends on, no byte of 1,280 was lost at any of the 18 speeds, beside the radio's advertising too, and the chip does not count a damaged byte (`records:measurements/2026-12-28-serial-lines-on-nordic-chips.md@f98df61`). What that leaves: two pads with a wire between them, a real part, and a damaged byte beside the radio (tracker `uarte_line_owed_on_boards`). Its failure cases passed: a lap of the ring, holders restarted and engines given up at the steps of a room (`records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0`).
- **2.4 KiB of RAM are left beside the arena.** What needs more, a newer Zephyr or a driver, fails the link, and the arena then shrinks by a KiB.
