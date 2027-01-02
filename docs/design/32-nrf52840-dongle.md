# 32 nRF52840 Dongle

## Decisions every reader needs

- **The board has no debugger and no serial line, so its firmware is one file that its owner loads over USB, and its LEDs are all it says.** Nordic's Programmer application sends the file to the loader that the board is delivered with. There are two sorts of file. One holds a program, runs it from power-up, and shows a failure as a count of red flashes. The other is the ready-made firmware of section 28: loaded once, it takes programs over the board's own USB from `smlm run`, and says there how they fare.
- **It runs under Zephyr alone.** There is no bare-metal port of this chip: the glue of section 30, a table of the board's pins and a build of the runtime for the core are all that the board adds.
- **The core is a Cortex-M4 with an FPU of single precision, and its build belongs to the core and not to the board.** Any other board with such a core links the same archive.
- **The core has no stack limit register.** What bounds the engine's stack is the bound that the build computes, as everywhere; what catches a mistake in it, or Zephyr's own code, is a guard that the kernel places below the stack with the memory protection unit.
- **`true` lights an LED that has a name of its own, and the high time of a wave is the time that it is lit.** The board's LEDs are lit by a low pad, and the board's table hides that.
- **The clock counts 32,768 times a second, so a tick is 30.5 µs.** It is the counter that runs while the chip sleeps, and the only one the kernel uses.
- **The delivered loader is never written.** The firmware's file has no byte below the application's range or above it, which the build checks, and the firmware writes no flash but a loaded program's range.

## Context and requirements

The project owner decided on 25 December 2026 that the nRF52840 Dongle (PCA10059) is a supported board (section 20). Its first purpose is the lamp of section 31 on the board's own LED of three colors, set from a phone, with nothing to wire. Its owner has the board and a USB port and no debugger; the debug contacts are pads on its back.

**The board** [H56]: LD1, a green LED; LD2, an LED of three colors; the button SW1 and a reset button; 15 GPIOs at its edge and nine more on test points of its back, each with its port and number printed beside it; a 32.768 kHz crystal; and the chip's own regulator behind the USB plug.

**The core** is an Armv7E-M Cortex-M4 r0p1 with the FPv4-SP extension, a memory protection unit and priorities of three bits [H57, sections 2 and 7; nrfx's `nrf52840.h:137-144`]. Beside the Cortex-M33 of section 24, for the runtime:

| | Cortex-M4 | What follows |
|---|---|---|
| Thumb-2, division, `CLZ`, unaligned loads, exclusive access | the same | The same options of the runtime, lock-free shared words among them |
| FPU | single precision, as there, but FPv4 and not FPv5 | An `f32` step is an FPU instruction; a `real` step calls a helper, and a real's square root is the runtime's |
| Stack limit registers | none: they come with Armv8-M [H53, `arch/arm/core/cortex_m/Kconfig:156`; H58 has none] | "The engine's stack" |
| TrustZone | none | Zephyr and the engine have the one state there is |
| Memory protection unit | regions of a power of two, at least 32 bytes, aligned to their size [H58, section B3.5] | The guard, and the kernel's region for code in RAM, are padded to such a size |

## The engine's stack

Section 30 rests on two things, and the first does not change: the build computes the deepest path that the engine thread's entry reaches in the firmware as linked, with one exception frame, and fails when the stack is smaller. The computation takes off what the kernel does.

The second is the limit that turns an overrun into a fatal error. On an Armv8-M core it is a register that every push is compared with. Here the kernel makes the lowest bytes of the running thread's stack a region that nothing may write, and moves the region at each switch [H53, `arch/arm/core/mpu/arm_core_mpu.c:133`; `arch/arm/core/cortex_m/thread.c`]. It differs in two ways, both of which the build accounts for:

- *It takes stack.* For a thread that uses the FPU part of the guard lies inside the thread's own size, so the computed bound is held to what is left, whose size the firmware's build itself gives.
- *It catches a write into the guard and not a stack pointer below it.* A function whose frame is larger than the guard could step over it. The engine thread's functions are all in the computed bound, so none reaches the guard at all; of a thread of Zephyr's own nothing more is claimed than Zephyr does.

A build whose resolved configuration has neither the register nor the guard is refused.

## The build for the core

`runtime/ports/cortex-m4f` is a build of the runtime and no port: the archive under each dispatch strategy, the link check, the check of the steps' code and the qualification of the floating-point helpers on QEMU's `mps2-an386`, a Cortex-M4 with this FPU. It has no board and no firmware of its own.

**Defaults without a measurement.** The dispatch strategy and its layout are those that the Cortex-M33 measured best, and the interpreter's loop runs from flash, behind the cache that Zephyr turns on, since code in RAM costs RAM and nothing shows that it is faster on this chip. Each is a guess, and the first measurement on the board decides them (tracker `nrf52840_loop_and_dispatch`).

**Evidence without the board.** The cases of section 30's port run in Zephyr's firmware for the board `mps2/an386` under QEMU: the same archive, the same glue, the kernel's guard and memory map of an Armv7-M core. They show what the code does and nothing about time; and nothing about the nRF52840's peripherals, which QEMU does not have.

## The clock

The kernel counts the ticks of the chip's low-power counter, which the board's crystal drives at 32,768 Hz [H53, `soc/nordic/nrf52/Kconfig.defconfig:10`; `soc/nordic/Kconfig.defconfig:16`], and `tick_hz` is that rate (section 30, "Clock, alarm and idle"). The firmware's configuration states it and the build refuses another: a faster kernel tick would be a number that the counter cannot tell apart, and a faster counter one that keeps the chip awake. So a program that only waits lets the chip sleep between its wakes.

What a program sees of it:

- *A duration is rounded up to whole ticks* (section 14, "The clock"), so on the program's clock no timer is early. A millisecond is 33 ticks, 1.007 ms: a program that counts ticks of a 1 ms timer as time runs 0.7 percent slow, and one that computes instants does not. A quarter of a second is 8,192 ticks, exact, and a sleep of it ends one or two ticks after, by the engine's own rounding.
- *A wake is at least three ticks away.* Zephyr's driver of the counter sets no nearer alarm [H53, `drivers/timer/nrf_rtc_timer.c:271`], so a timer due within the next 92 µs is served then: late, and never early.
- *An instant is known to a tick.* A duration counts from the engine's clock value, which is the last whole tick at or before its reading. So the time on the wall between a call and its timer can be shorter than the duration by less than one tick, beside the age of the clock value that section 30 names. That is so on every port; here a tick is thirty times that of the nRF54L15's (tracker `timer_early_by_part_of_a_tick`).

Nothing in the engine needs a finer clock. Fuel is counted in units and not in time, a call's price is in those units, and a figure in microseconds of the board is taken with the core's cycle counter, by a test and not by the engine.

## The board's table

A contact has the name printed beside it, `0.13`, without the `P` that Nordic's documents write. An LED has the letters printed at it, and each color of LD2 the color's letter behind them, as on the Alif DevKit: `LD1`, `LD2R`, `LD2G`, `LD2B`. The button is `SW1`.

**An LED that a low pad lights.** `Pin.output` sets a level, and on this board a low level lights each LED [H56, section 6.4]. A program that says `Pin.set (led, true)` to light an LED would then be right on every other board of the project and wrong here, and so would each program that a person copies. So under an LED's own name the table's entry stands for the light: `true` lights it, `false` and the end `low` leave it dark, `high` lit, and `release` leaves the pad undriven, which is dark too. The contacts' entries stand for the pad, as everywhere. No pad of this board has names of both sorts, since no LED's pad reaches a contact; a board with such a pad lists the two names in opposite senses, and its driver then has the sense by the entry and not by the pad.

**A wave stands for the light as a level does.** Each color of LD2 is a `Pwm.output` too: the high time of section 29 is the part of the period in which the color is lit, so 0 is dark and the whole period lit throughout, and an end `low` leaves it dark. Each color has a PWM unit of its own, by section 29's rule that an output has its counter to itself, and its levels go through that unit as section 30 says. So where a plain pad is not driven, before the first `set` and after an end of `release`, a color's pad is held high, which is dark: the devicetree gives it that level from the pads' first configuration on. The units count as section 24's do, so a period is from 1 µs to 262 ms. The chip's fourth unit is free, and LD1 stays a plain pin.

**The sense is the pad's, for waves as for levels.** The driver would need it by the entry only on a board that has one pad under two names of opposite senses, which none of the project's boards under Zephyr has; so the table's rows have no field for it until one does.

**A serial line.** Each contact is a `Stream.reader` and a `Stream.writer` under its name too, `gps = "0.13"`, 22 contacts and 44 entries, over the second of the chip's two serial controllers. The driver, the speeds and what the line takes of the chip beside the radio are the micro:bit V2's (section 36, "The serial line"). The pads of the LEDs, the button and the reset carry none.

**The chip's temperature** is `TEMPERATURE`, a `Temperature.sensor` (section 29): the same sensor block as the nRF54L15's, by the same driver of Zephyr's [H53, `dts/arm/nordic/nrf52840.dtsi:294`] and the same code of the port (section 30), which gives a measurement 45 µs here too, for the 36 that the block takes on the nRF54L15. What a read costs on this chip is not measured. The crystal of the fast clock runs from boot on for it, in every firmware of the board. It is proved on a host and by the firmware's build; `examples/beacon` sends its reading by radio, and no reading of this board has been held to a thermometer.

**An SPI bus** is `SPI`, with its clock on `0.13`, its data out on `0.15` and its data in on `0.17`, and `0.20` beside them for a part's select. The board prints no pads for a bus, and those of Zephyr's file for it, `0.31`, `0.30` and `1.13`, are of no use: no contact reaches `0.30`, and the chip's document keeps all three to slow signals, for the radio's sake [H88, 7.1; H53, `boards/nordic/nrf52840dongle`]. The driver and its controller are section 30's. A color of LD2 is refused as a select, since its pad is a PWM channel's (section 30).

**Timed pulses** are `PULSES`, over any two of the contacts but the pads of LD2's colors. Section 43 has the recorder and what it takes of the chip.

**The radio** is `BLUETOOTH`, by section 31's driver and with its two entries, and `RADIO` for messages between boards (section 53), as on the nRF54L15 (section 24). The ready-made firmware has it; a firmware that holds its program has it only where that is built in.

Rejected: a name that says the sense, as `LD1_LOW`, which leaves each program to be changed for the board; and a parameter of the project file, which asks its author for a fact of the board that the table's author knows (section 13, "The board's side").

**A button is not turned around.** A pressed button reads low on every board of the project, and on this one: programs are written so, and the pull that they ask for says the same.

**Left out**: `0.09` and `0.10`, at the edge, which the chip has as its NFC antenna's until a word of its configuration memory says otherwise, and this firmware writes no such word; the reset button's pad and the four that the board joins to it, which Nordic asks to leave alone [H56, section 6.4]; and the pads of the crystal.

## Flash and the delivered loader

The chip's flash begins with Nordic's master boot record and ends with the board's USB loader and its settings; Zephyr's devicetree for the board gives an application what lies between [H53, `boards/nordic/nrf52840dongle/nrf52840dongle_nrf52840.dts`]. Of that the firmware has the lowest part, an app slot the next and Zephyr's storage the last, as section 30 has the three ranges. The build reads the file that is to be loaded and fails if one byte of it lies outside the firmware's range.

**The configuration memory** (UICR) is beside the flash, and holds the reset pin and the regulator's voltage. Zephyr's devicetree for the board asks for the reset pin and for the NFC pads as GPIOs, each a write at the first boot; the firmware's own devicetree takes both back, since RESET calls the loader on the board as delivered [H56, section 5], so its pin is set, and the table leaves the NFC pads out. One write remains in Zephyr's code: where the regulator's voltage is still the chip's own 1.8 V, too low for the green and the blue LED, the board's start raises it to 3.0 V and resets once [H53, `boards/nordic/nrf52840dongle/board.c`]. It is a write that Nordic's firmware for the board makes too, and without it those LEDs stay dark.

## The ready-made firmware

It is section 28's, with its load mode, over a USB serial device that the firmware itself is. What the board makes different:

**Its file ends below the slot.** The delivered loader keeps the length and a CRC-32 of what it wrote, compares them with the flash at every start, and starts no firmware that differs [H59, `components/libraries/bootloader/nrf_bootloader.c:287-312`; `dfu/nrf_dfu_validation.c:809`]. A file that held the slot's header would therefore make the board refuse its firmware from the first load on. The build refuses a file with a byte in the slot.

**So the firmware itself clears the slot after an installation.** The delivered loader writes a new firmware over the old one and nowhere else [H59, `examples/dfu/open_bootloader/pca10059_usb/config/sdk_config.h:1115`], so an earlier program is still in the slot when a firmware arrives. It then starts the firmware by a reset by software [the same `nrf_bootloader.c:467-476`]. Each reset that this firmware makes leaves a word in RAM, beside the mark and away from the RAM that the loader uses, and there is one function that makes them. The chip has a register for such a word, GPREGRET2, and it is no use here: on the board it comes through the delivered loader without the word, though the loader's source leaves it alone, and every program was then erased as soon as it was loaded. So a start that the chip records as a reset by software alone, and that finds no such word, was brought by the loader: the firmware erases the header's unit, unless it is erased, and resets; the start after that is a normal one. No start both writes flash and creates an engine, as section 28 has it. The board does as this says: a program stays over its load, and none is left after an installation. The loader makes the same reset when a tool ends a session without a new firmware, and the program is cleared then too; that fails on the safe side. Its limit: power that is lost in the moment between the loader's last write and the firmware's first instructions leaves the earlier program, which then runs at the next power-up.

**The mark's place.** Every start passes through the delivered loader, whose variables lie at the bottom of RAM and whose stack lies at its top [H59, `examples/dfu/open_bootloader/pca10059_usb/armgcc/`]. The mark lies behind the engine's arena, and the link holds it at least 32 KiB from each end. That the loader leaves those bytes alone is to be seen on the board; if it does not, a request ends in a plain restart and `smlm` says that nothing answers.

**A failure ends in the load mode.** The firmware runs the chip's watchdog, with a period of eight seconds, in both modes; the counter goes on through a reset by software, and the delivered loader feeds it when it stays [H59, `nrf_bootloader_wdt.c`]. A firmware that hangs or halts is reset, and the start that the watchdog brought is a load mode, in which `smlm run` works. A lockup of the core, which the chip resets at once and records by itself, counts as the same failure. Either counts only where it stands alone in the chip's record (section 36, "Starts"). One that another firmware left there beside the loader's reset is none, nor is that start then an installation's by the test above, so an earlier program is kept and runs; the loader clears the record when the reset pin opened it, so this takes another way in. The red flashes are the other firmware's; this one lights nothing of its own.

**The radio starts with a program that asks for it, and in no other start.** The firmware starts it behind the engine's start, and its driver starts nothing where the program binds nothing of `BLUETOOTH` or `RADIO`. The load mode never reaches it, nor does the start that clears the slot, so no erase or write of flash meets the radio, and the flash driver is built without its way of asking the radio's controller for time. The restart into the load mode drops a phone's link without a farewell (section 31, "When another program is loaded"). The radio takes 29 KB of RAM that nothing used before, so the engine's arena is as large with it as without. A controller that fails stops the firmware, and the watchdog brings the load mode.

**The reset button does not start the program.** It opens the delivered loader, as in "What a person sees". To start the program again the board is unplugged and plugged in; `smlm run` needs no button.

**A computer opens the delivered loader without the button.** Every new firmware goes through that loader, and a board may stand where nobody can press RESET. So the firmware takes one request for it: the computer sets the console's speed to 1200 baud. Arduino's boards take the same request, so people and tools know it, and on macOS and Linux it is one command of the system's own, `stty`. The speed alone counts, and not that the port is closed afterwards, since a system may leave the line held when a program closes the port. A fifth of a second later, when the computer has its answer and the port may be closed, the firmware drives P0.19 low. The board joins that pad to its reset pad, and Nordic's own code does the same [H59, `components/boards/pca10059.h:87`], so the loader sees the reset that the button makes. Another way, a value in a retained register, is off in the loader's source [the same `sdk_config.h:199`], and on the board it does nothing.

- *The stored program stays* while nothing is installed. The loader writes nothing before a tool sends it a firmware, and waits without a limit [the same `sdk_config.h:233`]; a board that is unplugged and plugged in then runs its program again. An installation clears the slot, as it does after the button, and so does a tool's session that ends without one. A request in the middle of a load cuts the load as a pulled plug does (section 28).
- *What it gives to whoever holds the cable.* Any program on the computer that may open the serial port can now replace the firmware, for which it took a hand on the board before: the delivered loader asks for no signature [the same `sdk_config.h:1104`]. That is more than the stored program, which such a program could replace already: a program is held by the engine and the board's table, while a firmware is native code that stays and can show itself to the computer as any USB device. Without installing anything it can also take the board out of service until somebody unplugs it, or until a tool ends a session with the loader. This firmware authenticates nothing, as section 28 says of every ready-made one, and a firmware that holds its program has no console and takes no such request. By accident, a terminal program that is set to 1200 baud stops the program until the board is unplugged and plugged in; nothing is lost.
- *A program on the board can neither ask for it nor keep it out.* The speed comes from the computer alone, beside the console's bytes and not among them, and no entry of the board's table reaches USB. Five pads are joined to the reset pad or are that pad, and the build refuses a table that has one of them. The request is taken in a thread above the engine's, in both modes.
- *The console hears the speed, and the board opens its loader*, by one function of the board's glue, beside the one that says why the board started; a board whose loader listens for something else gives that function another body. The function writes the pad's registers itself. Zephyr's GPIO driver keeps nothing else out while it configures a pin, and the engine, which the request interrupts, may be in the middle of that; the writes here touch nothing that is shared, and none can fail.
- *`smlm` does not offer it.* Its commands put programs on a board, and a firmware is installed by Nordic's program. A command that only opens the loader would leave the person without a program, half way through another tool's job.

**What it says on the bus.** The device has Zephyr's numbers for its own samples, 0x2FE3 and 0x0004, with SML/M's name in its texts. Zephyr asks that they be used for nothing else [H53, `subsys/usb/device_next/app/Kconfig.cdc_acm_serial:38-49`], so they serve until the owner has numbers of the project's, and no release goes out with them (tracker `usb_numbers_of_smlmicro`). Any board that runs such a sample has them, so they make a port a candidate and no more: `smlm` opens it, listens, and writes to it only once it has said the identity line.

**A start behind another** (section 14, "Quiescence"). Every reset of this chip resets its peripherals, so no transfer of one start reaches into the next, and the firmware has nothing to stop when it starts. A place of a kind may lie in the arena on this board.

- *What follows memory by itself* is a peripheral with EasyDMA: the nRF52833's list (section 36) with the external flash's controller, and beside them the cipher block CryptoCell [H88, 4.7, Table 5].
- *The ways this board starts again*: it is plugged in, or its supply was too low; the button, or the request that opens the delivered loader, which both assert the reset pin; the watchdog; a lockup of the core; and a reset by software, the firmware's own or the loader's. The specification's table has each of them reset the peripherals, and a wake from System OFF as well, which no firmware of ours enters [H88, 5.3.6.8].
- *The delivered loader stands between the reset and the firmware* and leaves nothing at work. It starts its USB, which transfers by itself, only where it stays, and it never goes from there into the firmware: it ends by a reset by software [H59, `components/libraries/bootloader/nrf_bootloader.c:482-507`, `:126`]. A start that runs the firmware takes the other branch [the same file, `:509-520`].
- *The errata take none of it away*, in the editions for Engineering C and D and Revisions 1 to 3; which of them a board carries is not known. Two come near: three registers of the clock keep their values, and none is an address; and behind a soft reset or a lockup the USB block may fail to come up, which is a start that fails and no transfer that goes on, and which Zephyr's driver works around [H90, errata 36 and 187; H53, `drivers/usb/udc/udc_nrf.c`].
- *Zephyr's start stops nothing by itself* and trusts the reset before it (section 24, "A start behind another"). Here it may.

## What a person sees

A firmware that holds its program shows it on the board alone. The program runs whenever the board gets power. The reset button does not start it again: it calls the delivered loader, which pulses LD2 red without a pause and waits for a file [H56, section 5]; the board then runs its program once it is plugged in anew. A failure ends in red flashes of LD2 too, but in groups with a pause of a second and a half between them, until the board loses power or is reset:

| Flashes | What happened |
|---|---|
| 1 | The program was refused at its load |
| 2 | The program ended: its last process returned, or faulted and is not started again |
| 3 | The firmware failed: a fatal error of the kernel's or the engine's |

The pattern is made by a loop that needs neither the kernel nor an interrupt, so it works in the kernel's hook for a fatal error. It begins with the pause: a color of LD2 may have a wave, whose unit it stops first, and a unit stops at the end of its period, a quarter of a second at the longest. From then on the other LEDs are dark, whatever the program had lit. A board that stays dark tells less: the program lights nothing, no code of ours ran, a fault came before the GPIO driver was ready, or the core locked up, which resets the chip.

## Verification

- **The core's archive**: the link check, the steps' code and the helpers' vectors, each with the seeds that the other cores have.
- **The port on QEMU**: the clock, the alarm, the idle, posts, floating point across switches, faults, the scripted schedules and compiled programs, by the run format of section 23; a stack that overruns ends in the kernel's own reason for it; a seed that turns the memory protection off lets a store into the loop pass where the loop is in RAM.
- **The clock's rate**: QEMU's firmware runs its kernel at 32,768 ticks a second too, so the port's cases hold at the board's resolution.
- **The table**: a host test over a stand-in for Zephyr's GPIO holds the sense of an LED's entry against a contact's, with a seed that forgets it.
- **The waves**: the host cases of the nRF54L15's outputs pass over this board's table, against a stand-in for the driver of a unit that stops for a level, and count the time that a color is lit. Seeds: a sense forgotten, and no second channel, whose unit the driver then stops for a level.
- **The ready-made firmware**, on a host: the same source over a stand-in for the glue, with the memory's rules, the registers across a reset and a console that opens and closes. A load, a stop, a program that has the radio started and one that has not, a start after the watchdog, an installation over a program, and power lost at each write. The console's glue has a test of its own, over a stand-in for Zephyr's class: a line that stays held between two programs, and a computer that sleeps while output waits, each with its seed; and a speed of 1200 baud, which opens the loader once after the computer has its answer and while the line is still held, with a seed that takes any speed for it. A table that has a pad of the reset's does not compile, which a test holds. Seeds of the firmware: an installation that is not noticed, and a reset of the firmware's own that leaves no word, where a load would clear itself.
- **The file**: the range check accepts the firmware's file and refuses one with a byte in the loader's range.
- **On the board alone**: everything that is the chip's, from the loader's start of the firmware to the LEDs. What has been seen and what has not is in tracker `nrf52840_dongle_usb_programs`.

## Risks and open questions

- **The delivered loader's version.** Its source was read in one release of Nordic's SDK, and which release a board was delivered with is not known. The check at each start, the reset after an installation and the RAM that it leaves alone are each to be seen on the board (tracker `nrf52840_dongle_usb_programs`).
- **The radio on this board** has served a laptop, which found the board, connected more than once, and read and wrote a characteristic of two programs, each loaded over USB. Not seen: a phone, a connection that lasts, the watchdog and the stop of a program with a connection held, and an update of the advertised data beside one (tracker `nrf52840_dongle_radio`).
- **Time under the radio.** Nothing of section 30's measurements on the nRF54L15 is carried over: this chip's clock is half as fast.
