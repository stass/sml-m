# 40 Bangle.js 2

## Decisions every reader needs

- **The watch has no cable, no debugger and no reset button. Its maker's loader is the only way back, and nothing of ours can shut it.** The loader takes a firmware over Bluetooth when a person holds the button through a reset. Two things would lose it: a firmware that keeps the chip's watchdog fed while the button is held, and a write to the loader, to the Bluetooth stack that the loader uses, or to the chip's configuration memory. The first is one function and the second is closed by the chip, before the rest of the firmware runs.
- **The watchdog is the loader's, and our firmware never owns it.** The loader starts it before our first instruction, and the chip lets nobody stop it or change it. One function of ours feeds it, from the firmware's loop on the lowest thread, and only when the chip's own registers say that the button's pad is an input with its pull-up and reads high. Everything else counts as a held button. So a hang, a halt, a starved loop and a held button all end in the same reset, after which the loader reads the button itself.
- **Flash that a start will not write is closed by the chip before the start can go wrong.** The first instructions of every start close everything but the app slot with the chip's access control, which holds until the next reset. A start that makes an engine closes the slot too. The chip's configuration memory is outside that control: the firmware has one driver that can reach the flash controller at all, built without its way to that memory, and a check of the linked file and of Zephyr's resolved configuration holds both.
- **The firmware is the ready-made firmware of section 28 under Zephyr (section 30), with a console that is a Bluetooth service.** The frames, the numbers, the report and the load mode are section 28's, unchanged. What a cable is to a board on a desk nobody holds here, so the firmware reads its console only in a load mode, and only the button opens one: a start that finds the button held. That weakens what section 31 promises of the radio and waits for the owner ("Risks and open questions").
- **The maker's Bluetooth stack stays in flash and is never called.** Zephyr's controller and host run the radio, as on the nRF52840 Dongle (section 32), whose chip this is.
- **A program gets the button, the vibration motor, the backlight, the charging sign, the battery's voltage and Bluetooth.** No screen: the firmware switches it off. The external flash, with the maker's files, is never touched. Two sensors on I2C come next.
- **Nothing has run on a watch.** What a host, a model and the Dongle can show is shown there first; "Risks and open questions" lists what only the watch can. The owner is asked again before each firmware that is loaded onto it.

## Context and requirements

The Bangle.js 2 is a watch by Espruino's maker, with an nRF52840, sealed, and with four contacts on its back for charging. Its flash begins with Nordic's boot record (the MBR) and Nordic's Bluetooth stack (the SoftDevice S140), which the maker's loader and the maker's firmware both use. The project owner has one and decided on 25 December 2026 that work on it starts beside 0.1 and that firmware may be loaded without a debug probe; confirmed that on 26 December against a review that asked for a probe; and said on 27 December to do what can be done without the watch (section 20). No release names the board.

**The one requirement above the others** is that the watch can always be given another firmware over Bluetooth, the maker's own among them. Everything in "Never lost" serves it, and each later feature is held to it.

**The scope** is a ready-made firmware (section 28) whose programs use the button, the vibration motor, the backlight, the charging sign, the battery's voltage and Bluetooth (section 31), loaded over Bluetooth, since a closed watch has no other way in. Left out: the screen and anything drawn on it, which the owner has put off; touch; the heart rate sensor, the compass and the satellite receiver; sleep modes beyond the kernel's idle; and the external flash.

**Sources.** Everything here is read from files pinned in appendix C and nothing was tried on a watch: the maker's firmware and loader source [H91], its documents with the chip's product specification and the screen's data sheet [H92], Nordic's SDK that the loader is built from [H93], the loaders that the maker publishes, as binaries [H94], CircuitPython's port to this watch [H95], and Zephyr v4.5.0 with Nordic's module [H53]. The maker's files are under MPL-2.0: they are read for facts, and nothing of them is copied or generated from. Two reports of owners who got a watch back, in the maker's discussions 5337 and 5788, were read by the research and their text is not kept. What was not read is marked where it stands.

**What the loader does** [H91, `targets/nrf5x_dfu/main.c`; H93, `components/libraries/bootloader`]:

- *At every reset it runs first.* After a start by power it switches the watch off again unless the button is held [`main.c:375-389`]. Otherwise, with the button released, it looks for a firmware file in the external flash [`main.c:429-431`], and then decides [`main.c:139-226`]: with the button held it shows a bar for about two and a half seconds; a release during the bar is update mode, in which it advertises and takes a package; a button held through the bar, or released from the start, starts the application.
- *Before it starts the application it starts the watchdog*: five seconds, one reload register, counting through sleep [`main.c:213-222`]. A started watchdog cannot be stopped or set anew, and a reset by software or a lockup leaves it counting; the watchdog's own reset, the reset pin and a loss of power end it [H92, the product specification, 6.36 and 5.3.6.8].
- *Software cannot ask for update mode.* The maker replaced the SDK's entry check by the one above, which looks at the button and at whether an application is installed, and at nothing that an application can set.
- *A package is checked* for a signature, a digest, the hardware's number, the Bluetooth stack it needs, and a version that is not below the installed one. The signing key is published on purpose, "so that anyone can upload their own" firmware [H91, `targets/nrf5x_dfu/README.md`], so the signature keeps nobody out: whoever is in range while the watch is in update mode installs what they like.
- *It protects nothing.* The maker builds it without the SDK's write protection [H91, `boards/BANGLEJS2.py:98`].

**Requirements**, each with what breaks without it:

| Requirement | Without it |
|---|---|
| The button reaches the loader from every state of our firmware | A watch that only a flat battery or a probe brings back |
| The loader, the stack it uses, its settings and the chip's configuration memory are never written | A watch that only a probe brings back, with a file that nobody has |
| A package of ours leaves the loader willing to take the maker's | Espruino cannot be put back |
| A program can do none of the above, whatever it does | The first wrong program costs the watch |
| A program is loaded without opening the watch | No programs at all |
| Nobody loads a program without a hand on the watch | Anyone in a room replaces the program on every watch in it |

## Overview

### The layout

The chip's flash is 1 MiB, in pages of 4 KiB. What the maker's loader may write in an update is the application's range and nothing else, and the firmware lives wholly inside it:

| Range | Holds | Who writes it |
|---|---|---|
| 0x00000 to 0x25FFF | Nordic's boot record and Bluetooth stack | Nobody |
| 0x26000 to 0x75FFF, 320 KiB | The firmware | The loader, in an update |
| 0x76000 to 0xB5FFF, 256 KiB | The app slot: the header's unit and the image | The load mode |
| 0xB6000 to 0xEBFFF | Nothing | Nobody |
| 0xEC000 to 0xF3FFF, 32 KiB | Kept for Zephyr's storage, where Zephyr's own layout for this arrangement has it | Nobody in this firmware, which stores nothing |
| 0xF4000 to 0xF6FFF | The maker's small store | Nobody |
| 0xF7000 to 0xFFFFF | The loader, the boot record's parameters, the loader's settings | The loader |
| Configuration memory (UICR) | The loader's address among other words | Nobody |

The application's range and the loader's place are the maker's [H91, `targetlibs/nrf5x_15/nrf5x_linkers/`; H93, `dfu/nrf_dfu_types.h:134-139`]; the maker's own link script claims flash up to its end, and the loader's limit of 0xF4000 is the one that counts. Zephyr ships the same arrangement, an application at 0x26000 above a Bluetooth stack that it does not use, for other boards [H53, `dts/vendor/nordic/nrf52840_partition_uf2_sdv6.dtsi`]. `spec/slot` states the slot's place and capacity; the firmware's link fails when it reaches the slot.

**An update can leave anything in the slot.** The loader knows no slot: it receives a new firmware beside the installed one where both fit, and over it where they do not, anywhere in the application's range. So after an installation the slot holds the earlier program whole or bytes that are no program, and the start's two judgments, the header's and the digest's, tell them apart as they tell a cut write (section 28). No start is taken for an installation's, and nothing is cleared: the Dongle's way rests on the chip's record of the reset, which this loader erases before it starts the application, in the one version whose binary was read [H94, the loader 2v25, the store at offset 0x4C6C of its image]. An earlier program that an update left whole runs under the new firmware, if the new firmware admits it. A watch's pins are not wired anew, which is what that rule guards against elsewhere.

**The firmware's size.** Where the firmware and the installed one fit together into the application's range, the loader keeps the installed one until the new one is whole, and a transfer that breaks off leaves the watch as it was. Beside Espruino 2v29 that is a firmware of at most 232 KiB (the research's sum, from the package's size; not read again). The trial firmwares of "Before the watch" are held to it by the package's check. The ready-made firmware may pass it: a transfer that breaks off then leaves no firmware, and the loader waits for one.

### The package

A firmware reaches the watch as a package for the maker's loader: an archive with the firmware's bytes, a statement of its fields and their signature. A tool of the build makes it from the linked firmware and refuses to make any other than this:

| Field | Value | Why |
|---|---|---|
| Version | 255, exactly | The loader refuses a version below the installed one, and the maker's packages say 255 [H91, `boards/BANGLEJS2.py:96`]. Below it ours is refused; above it every package of the maker's would be |
| Hardware | 52 | The loader's own number |
| Bluetooth stack needed | The three that the maker's packages name | The loader compares them with the one installed |
| Kind | One application, and no loader or stack beside it | A package that holds either would have the loader replace itself |
| Digest | SHA-256 of the bytes | The loader compares it after the transfer |
| Bytes | The firmware's range alone, beginning with a vector table whose stack lies in RAM and whose entry lies in the range | The loader computes the address; a byte for another range has no place in it |

The tool then reads the finished package back by a second reading that shares no code with the first, and verifies the signature with the public half of the key, which the loader holds. A package of the maker's own, taken apart and made again by the tool, must state the same fields over the same bytes.

**The key** is a file of the maker's source, at the pinned commit, named by its SHA-256. The fetch step takes that source as it takes Zephyr, into the build's directory of pinned inputs, and the tool reads the key from there. No byte of it enters the tree, and none enters a package: a package holds a signature, which is 64 bytes made with the key and not the key. So a package of ours carries no text under MPL-2.0. Whether the project signs with a key that is another project's, and offers such a package for download, is the owner's to say (tracker `bangle_package_signed_with_the_makers_key`).

### Never lost

**What is left to us at the loader's jump**, by the sources named above:

| | State | What the firmware does with it |
|---|---|---|
| The watchdog | Running, five seconds, one reload register, through sleep | Feeds it by one function and changes nothing. A start that finds it otherwise is "A watchdog that is not the one we know" |
| Interrupts | Every external one disabled and cleared [H93, `nrf_bootloader_app_start.c:58-66`] | Zephyr enables its own |
| The vector table | The boot record's, which forwards to the Bluetooth stack's, which starts the application | Zephyr points the core at its own table, and from then on nothing is forwarded. The Bluetooth stack's start code is closed and was not read |
| The radio | Never started on this path: the loader starts its stack only where it stays in update mode, and leaves that mode by a reset alone [H93, `nrf_bootloader.c:108-126` and `:351-376`] | Zephyr's controller takes a radio that a reset left |
| The slow clock | The chip's own oscillator runs, since the watchdog counts on it. Whether the loader left the slow clock started, and from which source, was not read | The kernel counts on the chip's own oscillator, as on the micro:bit (section 36), so that no start waits for a crystal. If the loader left the clock running from the crystal, Zephyr's start changes the source of a running clock, which the watch has to show; a start that hangs there is reset. The watch has a crystal, and using it is a later measurement |
| The pads | The button's an input with its pull-up; the screen's and the external flash's as the loader used them | The first code sets the button's pad and the screen's switch; the external flash's are never configured |
| Flash protection | None | "Flash that is closed" |
| The record of the reset | Erased by the loader 2v25; kept by the source at the pinned commit | Nothing rests on it |
| RAM | The loader's link claims all of it above the Bluetooth stack's part [H91, `targetlibs/nrf5x_15/nrf5x_linkers/secure_bootloader_gcc_nrf52.ld`]; what it leaves alone is not known | Section 28's mark lies in the middle, as on the Dongle, and passes its own check or is dropped |

**One function feeds.** The firmware's loop, on the engine thread, calls it on each pass and at the latest every quarter of the watchdog's period, in both modes (section 30). The function reads the button's pad in the chip's registers: its direction, its input buffer, its pull and its level. It writes the reload register only when the pad is an input with its pull-up that reads high. Nothing else in the firmware writes that register: Zephyr's watchdog driver and its task watchdog are not built in, and the check of the linked file finds one reference.

What follows from it, with no case of its own:

- *A held button.* The function stops, and the watchdog resets the chip within its period. The loader then finds the button held and shows its bar.
- *A pad that anything has changed.* A program, a driver or a stray write that makes the pad an output, disconnects it or takes its pull away stops the feed as a held button does. The table's entry for the button admits the pull up alone and no output, and on this board letting the pin go leaves the pad as it is; a firmware that got that wrong would restart every five seconds, and nothing worse.
- *A firmware that fails.* A hang, the halt after a fatal error, interrupts masked for good and a thread that starves the engine thread each keep the loop from the function.
- *A start that never comes to the loop.* No code before the loop feeds, so each stage has what is left of five seconds: the stack's start code, the first instructions, Nordic's start code, the kernel's start with the clock, the drivers, the start's decision and the radio.
- *A program.* It cannot reach the function, the register or the pad's configuration: no instruction names an address and no entry of the table has them (section 3). A program that never yields is stopped by fuel and the loop goes on feeding; that is the board working, and the button still stops it.

**It does not wait, and it does not remember.** CircuitPython feeds for five seconds more after a press [H95, `board.c:56-83`], which rests on a clock; a press that is remembered would restart the watch after every press of a program's user. A held button is one that reads low at every feed.

**A press of about five seconds restarts the watch.** That is the maker's design and the watch's limit: a program has the button for shorter presses.

**The first firmwares feed a stated number of times.** The function counts its feeds, at most one in each second of the kernel's clock, and stops at a number that the build states. A feed buys five seconds at the most, so a start ends within five times that number of seconds whatever the clock does, and the loader reads the button, with its own code, at least that often. This covers what no source can show: that the pad reads low on this watch when the button is held. The three sources that read it agree [H91, `boards/BANGLEJS2.py:135`; H92, `info/Bangle.js2 Technical.md`; H95, `board.c`]. The number is lifted by the owner's word, when the watch has shown the button stop the feed.

**A watchdog that is not the one we know.** The loader's path through an error of its own can reach the application without starting the watchdog, and an unknown loader could leave another configuration. The first code reads the watchdog's registers. One that does not run is started with the loader's values. One that runs with more reload registers, or that pauses in sleep, cannot be changed: the start goes no further and spins awake without feeding, so that this watchdog, which counts while the processor runs, resets the chip, and the loader reads the button at each such reset.

**Flash that is closed.** The chip's access control makes a range of flash unwritable until the next reset; its regions are set once, are enforced two processor cycles later, and a write or an erase into one is a bus fault [H92, the product specification, 6.3]. The firmware's first instructions, in Zephyr's hook for code that runs before anything else of a firmware [H53, `arch/arm/core/cortex_m/reset.S`, lines 107 to 110], close three ranges: below the firmware, the firmware itself, and everything above the slot. They read the regions back and go no further where one differs. The slot stays open for the load mode. A start that decides to make an engine closes the slot as well, before the engine exists. So:

- the loader, its settings, the boot record, the Bluetooth stack and the maker's store cannot be written by any code of the firmware, a defect's included, in any start;
- no image changes under an engine, by the chip and not only by the order of the starts (section 28);
- what section 30 has as a premise, that Zephyr's own code writes its storage alone, is here a fact of the chip: this firmware stores nothing, and a write is a fault, outside the slot in every start and anywhere at all in a start with an engine; the fault halts the firmware and ends in the watchdog's reset.

Every way into the loader is a reset, and a reset opens the regions, so the loader is never kept from its own settings.

**The configuration memory is outside the access control**, which covers flash alone. It is written through the flash controller, with that controller's write or erase enabled. Three things together keep it:

- *One driver reaches the flash controller*, Zephyr's, for the slot's writer, which the load mode alone calls (section 30, "Flash"). It is built without its option for the configuration memory [H53, `drivers/flash/Kconfig.nrf`, line 89] and then refuses an address outside flash.
- *Nordic's start code writes it for two requests and no other*: the antenna's pads as pins, and the reset pin, each a property of the devicetree [H53, `modules/hal_nordic/nrfx/mdk_config.h`, lines 489 to 497; Nordic's module, `nrfx/bsp/stable/mdk/nrf52/system_nrf52.c`, lines 330 to 353]. What it does for the debug port reads that memory and writes none of it [the same module, `system_nrf52_approtect.h`]. The Dongle's board files ask for both and write the regulator's voltage too (section 32), so the watch's board is described from the chip upward and takes no file of another board's.
- *A check of the linked file and of the resolved configuration*, with a seed for each line: the flash controller is referenced by the flash driver's functions alone; the functions that form an address in the configuration memory are a list of the check's own, each of which only reads; the controller's registers that erase everything, or that memory, are referenced nowhere; the devicetree states neither property; and the options above are as stated.

This is a check and not a wall: a defect in native code that ran the flash driver's own instructions with a wild address, in any start, could write that memory. The chip has nothing that closes it short of a reset, so this is the one part of the way back that rests on the firmware's own code being right. Whether the access control also holds against the erase of everything is not stated by the specification, and nothing rests on it.

**No deep power-off.** The chip's deepest sleep stops the watchdog, and only a pad's level or a reset ends it [H92, the product specification, 5.3.3]. The firmware never enters it: Zephyr's support for it is not built in, and the check of the linked file finds no reference to its register.

**Other things the first code does.** It switches the screen off by the screen's own switch, in which state the screen needs no signal to keep it from harm [H92, the screen's data sheet, on its power-on sequence]. The regulators stay as a reset leaves them; the maker runs the chip's converter, and whether to is a later measurement.

### Loading a program

The firmware is section 28's with a load mode, and `smlm run` and `smlm stop` do what they do on every board. Three things are the watch's.

**The console is a service of the firmware's own.** It has two characteristics: one by which the firmware tells its lines to whoever asked to be told, and one that takes bytes for the firmware. Bytes are a stream, as on a UART, and a line is what stands between two newlines, whatever a packet holds. Everything on it is section 28's: the report and a program's text lines out, the frames and their answers, the number of a command. A subscription counts as the console's opening, so a report goes out at each one. The service's identifiers are the project's own and stand in `spec/slot` with the rest of a console; they are none of a serial service that a terminal app or the maker's tools know, so that neither takes the watch for a board of theirs. `spec/bluetooth` keeps them from an image (section 31, "What the radio is allowed"). So this firmware starts the radio in every start, also for a program that asks for nothing of `BLUETOOTH`.

**Only the button opens the load mode.** The start's decision reads the button once, by the feed's own reading, before anything that can fail. A pad that is an input with its pull-up and reads low is a held button, and the start is a load mode; one that reads high makes a normal start; a pad that is anything else opens nothing and feeds nothing. A person gets there by the maker's own motion, the button held until the loader's bar has passed. The firmware then buzzes twice, and the person lets go, within the watchdog's period; one who holds on is taken round by the watchdog, to the loader's bar again. The load mode is one that was asked for: it ends at a deadline counted from its start, which no traffic moves, and resets into a normal start (section 28, "How a load mode ends"). The rest follows:

- *The request of section 28 does not exist here.* The characteristic that takes bytes is a row of the load mode's table and of no other, so a normal start has nothing to read from the air and nothing to refuse.
- *A failure opens nothing.* On a board with a cable the start after the watchdog's reset is a load mode. Here it would hand the watch to whoever is near, each time a defect is reached over the air, so that start is a normal one: a firmware or a program that fails at every start starts again and again until a person holds the button. The loop writes nothing. A load mode makes no engine, so no program can fail in it; a firmware that fails in its load mode too is replaced through the maker's loader.
- *A mark has one kind*, the one that says that a command is done and carries its number through the reset, so that the next start's report names the command. It is taken on its own check alone, since the chip's record may be gone; a mark that outlived its purpose labels a report with a number that no command waits for.

**A write meets the radio.** Elsewhere the load mode opens no radio, so that no write of flash has to be placed (section 28). Here the radio is the console. Zephyr's flash driver has the controller place each erase and write between the radio's events, which is what that driver does wherever the controller runs (section 30, "Flash"); this firmware builds it so, where the Dongle's builds it without. What a load takes, and whether a link keeps its service across the erases of a large image, is measured on the Dongle.

**Who may do what**, if the owner accepts it:

| | Who | When |
|---|---|---|
| Install a firmware | Anybody in range, by the maker's design | While a hand on the watch has it in update mode |
| Load, replace or remove a program | Anybody in range | In a load mode, which a hand on the watch opened, until its deadline |
| Hear the report and what the program says with `Log.line` | Anybody in range | Always |
| Read and write a program's characteristics | Anybody in range (section 31) | While a program serves them |

**`smlm` reaches the watch through a helper program** that it starts as it starts `picotool`, from an argument vector, and whose output it reads as untrusted input: `smlm` itself has no Bluetooth. It finds a watch by the console's service in its advertisement, writes nothing before the firmware has said its identity line, and holds a command to the address that said it. Which program that is on each host is the owner's choice (tracker `bangle_bluetooth_helper_of_smlm`).

### The table

A watch prints nothing, so a name is the one that its maker's programmers write: a pad is `D` and its number, the button is `BTN` or `BTN1` [H92, `info/Bangle.js2 Technical.md`; `boards/Bangle.js2.md`]. A part that their code reaches through a library has the part's name.

| Name | Pad | Kind | What a program sees |
|---|---|---|---|
| `BTN`, `BTN1`, `D17` | 17 | `Pin.input`, with the pull up alone | Low while pressed, as every button of the project (section 32) |
| `VIBRATE`, `D19` | 19 | `Pin.output` | `true` runs the motor |
| `BACKLIGHT`, `D8` | 8 | `Pin.output` and `Pwm.output` | `true` lights it; a wave's high time is its brightness (section 29) |
| `CHARGING`, `D23` | 23 | `Pin.input`, with the pull up alone | Low while the watch charges |
| `BATTERY`, `D3` | 3 | `Analog.input` | `Analog.microvolts` answers the battery's voltage: the entry's full scale stands for the battery, the board's divider of four included |
| `TEMPERATURE` | none | `Temperature.sensor` | The chip's own, as on the Dongle |
| `BLUETOOTH` | none | Section 31's two | As on the Dongle |

A program for the micro:bit's button reads here as it does there: its project file says `BTN` where it said `A`, and asks for the same pull. The examples `button`, `lamp`, `battery`, `thermometer`, `remote` and `beacon` are the ones to run first, the lamp on the backlight.

**Two names on one pad** are two entries of one unit, so a program that asks for both is refused with both named (section 13).

**The motor and the backlight stop with their holder.** Their entries stand for the part, as the Dongle's LEDs do (section 32): the ends `release` and `low` both leave it off, by a pad that is driven low, since no source says what an undriven pad does to the motor; the motor's entry admits no end that leaves it running. So a program that ends, or is stopped, leaves the watch quiet. A firmware that fails leaves both as they were until the watchdog's reset, at most five seconds.

**Left out of the table**, and so out of every program's reach: the screen's five pads; the external flash's four; the touch panel's, the sensors' and the receiver's; the two contacts of the back that are the debug port; the antenna's two pads; the pad that the chip can take for a reset pin; and the crystal's.

**What the firmware says without a console.** It buzzes once, briefly, as a normal start begins, before a program has the motor, and twice as a load mode begins. A watch that buzzes once every few seconds is failing at each start; one that never buzzes did not come to the firmware's loop.

**Two sensors come next**, as one row of the plan: the motion sensor and the pressure sensor, each on a pair of pads of its own, as buses of section 13's kind by the driver that the micro:bit has (section 36), one on each of the chip's two controllers. Each bus has a name of the board's own and admits its part's address alone. They are the two whose parts are known: the compass's part is not, the heart rate sensor's use rests on code that is not open, and touch belongs to the screen. The maker's own two files disagree on which of the motion sensor's pads is the data line, which the watch settles.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| The watchdog is fed only while the button's pad is an input with its pull-up and reads high | One function writes the reload register, and reads the chip's registers itself | A second feeder; a reading through a driver's state | The check of the linked file, with a seeded second write; the function's host test over the chip's registers, with a seed that reads the level alone |
| No start of ours runs without a watchdog of the known configuration | The first code reads it, starts one that does not run, and spins where it differs | A start that goes on under a watchdog that pauses in sleep | Host test over the registers; seed: the comparison left out |
| Outside the slot no byte of flash changes while our firmware runs, and none at all in a start with an engine | The chip's access control, set by the first instructions and before an engine | A region left out; a start decision that makes an engine before it closes the slot | Host test of the regions against the layout; on the Dongle, a write into a closed, unused page of the test's own range faults. Seed: the slot's region left out, and a write under an engine passes |
| The configuration memory is never written | One driver at the flash controller, without its way there; no request of the devicetree; no other reference | A board file taken from another board; an option that a later Zephyr turns on | The check of the linked file and of the resolved configuration, a seed for each line |
| A package of ours states version 255 and holds one application for the firmware's range | The tool builds no other and reads its own package back | A version taken from the project's release number | The tool's tests, a refusal for each field; the maker's package made again |
| Only a start with the button held reads the console | The characteristic that takes bytes is a row of the load mode's table alone | A request line carried over from a board with a cable | Host test of the two tables; seed: the row in the normal table, and a frame is answered |
| A program reaches nothing of the above | The table is all that a program can name, and it has no such entry | An entry for a pad of the screen's or the flash's "for a test" | The table's host test holds its names to the list above |

## Interfaces

- **`spec/slot`** gains this chip's slot, the console as a service with its identifiers, the load mode's deadline for a console in the air, and the fact that this board has no request.
- **Section 28**, when the owner has answered: "Only the console can ask for a load" holds with the console being this service; its paragraph on loading over the air names this section as the design it asks for; a third way to open a load mode stands beside the request and the watchdog.
- **Section 30** gains a firmware that builds the flash driver with the controller's placing of writes, and one whose watchdog is not Zephyr's driver.
- **Section 31** gains a firmware that starts the radio for no program, and its list of what anybody in range can do gains this board's rows.
- **The build** gains the packaging tool, the fetch of the maker's source as a pinned input, and the check of the linked file.
- **`smlm`** gains a board that is reached through a helper program.

## Failure handling

| Failure | What happens | What the person does |
|---|---|---|
| The firmware hangs, halts, is starved, or never starts | The watchdog resets the chip within five seconds, and the firmware starts again | Holds the button: through the bar for a load mode, or lets go during it for the maker's loader |
| A program makes the firmware fail at every start | As above, again and again; nothing is written | Holds the button through the bar, and runs `smlm stop` or another program |
| The button is held for five seconds | The watchdog's reset; the loader's bar | Lets go in the bar for update mode, which ends by itself after 30 seconds with nothing sent [H91, `targets/nrf5x_dfu/sdk15/sdk_config.h:180`]; holds on for a load mode, which ends at its deadline |
| A transfer of a firmware breaks off | The installed firmware whole, where both fitted; else none, and the loader says so and waits | Sends it again |
| A load breaks off | The earlier program, none, or the new one, by section 28's rule; the load mode ends at its deadline | Runs it again |
| A write reaches closed flash | A bus fault; the firmware halts; the watchdog's reset | Reports it |
| The first code finds a watchdog or a region that is not as expected | It spins without feeding; a reset every five seconds | Enters the maker's loader and installs another firmware |
| The battery runs flat | The loader switches the watch off at the next power | Charges it and holds the button |
| The loader, the Bluetooth stack or the configuration memory is damaged | Not recoverable over Bluetooth | A probe on the back's two middle contacts, with a whole image that the maker does not publish |

## Security

Section 3's model holds: the image is untrusted, and the loader's checks, quotas and isolation are those of every board. Three things are this board's.

**The maker's loader authenticates nobody**, and nothing of ours changes that: a person who holds the button long enough opens the watch to any firmware from anybody in range, for as long as update mode lasts. A firmware is native code with the whole watch.

**A load mode gives less than that to the same reach.** Whoever is in range while it is open can replace or remove the program: an image that the board's loader judges as every image, in an engine that cannot reach the watchdog, the flash or the loader. No write from the air is read at any other time, by a table that has no row for one. The command's number gives freshness and no authority, as on a cable. A hand that meant only to switch the watch on, and held the button through the loader's bar, opens a load mode too; the two buzzes say so, and it ends at its deadline. This is new against section 31, which says of 0.1 that nobody in range can load a program, and against section 28, which keeps loading to the console's cable; it is the owner's to accept, with the choices in tracker `bangle_who_may_load_and_listen`.

**What the watch says, anybody hears.** The report holds the firmware's words and numbers, the digest of the program and its faults' places; a program's `Log.line` text goes out beside it. On a cable only its holder reads them. The same tracker item has the choice of saying them only in the start that a load ended.

The bytes of the console are untrusted input to section 28's reader, bounded before they are stored, and reach it in pieces of any size; its fuzz target cuts lines at every byte. What a stranger can make the firmware spend is section 31's table, with one row more: a load mode's time, which its deadline bounds. The firmware has one link, so a stranger who connects first keeps the person's computer out for as long as they stay: from a load for one load mode's length, and from listening for good, as section 31 says of the owner's phone.

## Verification

Each case is paired with the seed that shows the code under test ran.

**Before the watch**, on a host:

- *The feed* over the chip's registers as plain memory: it feeds for an input with its pull-up that reads high, and for nothing else, each field wrong in turn; it stops at its number. Seeds: the level read alone; the count left out.
- *The first code*: the three regions against the layout, read back; a watchdog that does not run is started, and one of another configuration is not gone on from. Seeds: a region one page short; the comparison left out.
- *The start's decision and the two tables*: a held button makes a load mode with no engine; a normal start has no row that takes bytes; the slot is closed before an engine. Seeds: the row in both tables; an engine made before the slot is closed.
- *The ready-made firmware* by section 32's host test over a stand-in for the glue, with the console in pieces of every size, loads, a stop, a deadline, and a start after a watchdog's reset, which is a normal one. Seed: that start taken for a load mode.
- *The package*: each field, with a refusal for each wrong one; version 254 and 256; a byte outside the firmware's range; a loader's part; a signature that the public half verifies; and the maker's own package made again with the same fields over the same bytes. Seed: the version taken from an argument.
- *The linked file*: the checks of "Never lost" over the trial firmwares and the ready-made one, with a seed for each: a second write of the reload register, a write of another reload register, a change of the watchdog's configuration, an erase of a page outside the driver, the erase of everything, the erase of the configuration memory, an address formed in that memory, the deepest sleep, a call into the Bluetooth stack, and each of the devicetree's two requests.
- *The table*: each name against its pad; no output at the button; the pulls that each input admits; the motor and the backlight low after their holder's end; and that letting the button go leaves its pad. Seed: a release that disconnects the pad, and the feed's test stops.
- *A model of the way back*, in TLA+: a finger, the watchdog, the loader and a firmware with one feeder that may fail in any way but by feeding from elsewhere. It holds that a button held for the watchdog's period is followed by the loader's reading of it. Broken variants, each failing that property alone: a second feeder; a feed that reads no button; a pad that a program's end disconnects and a reading that takes that for released.

**Before the watch, on the Dongle**, which has the chip and none of the watch's parts, with its own button standing for the watch's and a first stage of the same firmware standing for the maker's loader: it starts the watchdog with the loader's values and resets by software, which leaves it counting.

- A hang seeded at each stage of the start, a halt, masked interrupts and a starved engine thread each come back within the period. Seed: a feed placed before the loop. The time from the first instruction to the first feed is recorded, and a start that takes more than half the period fails the case.
- The button held stops the feed; the feeds' number ends a start.
- A write and an erase into a closed page fault, and one into the slot passes in a load mode alone. The pages tried are unused ones of the test's own range, which the test's build closes: no test writes toward a loader, the Dongle's or the watch's, to see whether it is kept.
- The load mode over Bluetooth, against the computer's own: loads of about 10 and 100 KB, a stop, a link that breaks at each step, and a deadline; the times, and the link's service across the erases.

The Dongle's own loader and its configuration memory are never written by any of this, by section 32's rule.

**On the watch**, each step after the owner has been asked, in the order that the owner confirmed: the loader identified from the running Espruino; update mode entered five times with nothing sent; the watchdog seen under Espruino; Espruino put over itself; a first program that writes no flash and never feeds; a firmware under Zephyr that never feeds; then one that feeds its number of times; then the ready-made firmware. After each, update mode is entered again and Espruino put back once.

## Costs

- **A feed** is two reads of registers and one write. The loop comes to it at the latest every second and a quarter, so the chip wakes that often, with or without a program.
- **Every reset passes the maker's loader**, which takes more than half a second and writes on the screen before our first instruction [H91, `targets/nrf5x_dfu/main.c:416-435`]. A load ends in one such reset.
- **A load** copies each byte as section 28's does. Its time is the radio's and is measured on the Dongle.
- **The radio runs in every start**, for the console. Its power is not measured.
- **The slow clock is the chip's own**, corrected against the fast crystal, as on the micro:bit (section 36): as good as the firmware's configuration states for that oscillator, and at a cost in power that the crystal would not have.

## Alternatives considered

- **A program inside the firmware's package**, sent through the maker's loader, and no load mode. It needs no protocol and no decision on who may load. Rejected as the way programs travel: each change of a program is a button held, a minute's transfer and a firmware installed, by a phone app; and a firmware that holds its program has no report. It stays the fallback if the owner refuses loading over the air.
- **The image received whole into RAM, the radio closed, and then written.** No write would meet the radio, and the earlier program would stay until the new one is whole. Rejected: it is a second loader beside section 28's, with an order of calls to keep right, and it bounds an image by RAM. Zephyr's own placing of writes needs neither.
- **A request from the air that opens the load mode**, as the console's line does on a cable. Rejected: anybody in range could stop the program and open the watch.
- **A load mode after the watchdog's reset.** Rejected in "Only the button opens the load mode".
- **A window for loading after every start.** Rejected: every restart, and so every failure that somebody can cause, would open the watch.
- **A number shown on the watch to pair with**, which would let the person say who loads. It needs the screen, which is put off; it fits behind the button when the screen comes.
- **Zephyr's watchdog driver.** It sets up and starts a watchdog, which here is running and cannot be set; and it feeds without the button.
- **A protection region of the kernel's over the flash controller**, so that a stray access faults. The kernel's regions are not a firmware's to extend (section 30), and any code can lift them, where the access control holds until a reset.
- **The Dongle's board files with the watch's pins.** Rejected: they write the configuration memory three times at the first start.
- **The crystal for the slow clock from the first firmware on.** Rejected for now: a start would wait for a crystal that no source shows starting under this loader, in a start that nobody can watch.

## Risks and open questions

**For the owner**, each as a tracker item with its choices:

- **Who may load a program over Bluetooth, and who may hear the watch** (`bangle_who_may_load_and_listen`). Recommended: loading in a load mode that the button opened, by anybody in range until its deadline; the report and a program's text to anybody, always; and a page that says both.
- **The maker's key** (`bangle_package_signed_with_the_makers_key`). Recommended: the build fetches the maker's source as a pinned input and signs with the key from there, and a release offers the package, with a notice of whose key it is; CircuitPython publishes such a package for this watch.
- **The helper program of `smlm`** (`bangle_bluetooth_helper_of_smlm`). Recommended: one small helper for each host, started by `smlm`, beginning with the tool that the board tests already drive on macOS.

**Unproven until the watch** (tracker `bangle_first_contact`):

- which loader the owner's watch has, and that it is one whose source or binary was read;
- that the Bluetooth stack's start code, which is closed, reaches our vector table, and that Zephyr starts behind it;
- what the loader leaves of the clocks, the pads and RAM, and so whether a mark passes it;
- that the button's pad reads low when held and high when not, on this watch, with our reading;
- that the maker's loader takes a package of ours, takes the maker's after ours, and takes ours over ours;
- the battery's scale, the charging sign's level, which level lights the backlight, and whether it shows with the screen off;
- that a watch whose battery ran flat charges and starts with no firmware of the maker's in it.

**Unproven until the Dongle**: that a link keeps its service across the erases of a load, and what a load takes.

**A firmware that fails at every start restarts until a person holds the button**, and uses the battery meanwhile. A count of starts would end it, and has no place to live: RAM is not sure to outlast the watchdog's reset, the chip's record is erased by the loader, and flash is closed (tracker `bangle_restarts_until_the_button`).

**A newer loader of the maker's** may check the application at each start. A program loaded into the slot changes no byte that a package held, so such a check would pass; a later firmware that keeps its header inside its own range would not.
