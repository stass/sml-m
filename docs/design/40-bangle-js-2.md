# 40 Bangle.js 2

## Decisions every reader needs

- **A hobby watch, and the one thing held is that it is not lost.** The watch has no cable, no debugger and no reset button. Its maker's loader, which takes a firmware over Bluetooth when a person has the button held at a reset, is the only way back. The owner builds no product on it (section 20): loading has no pairing and anybody near hears the console. Sections 28 and 31 keep their promises for every other board.
- **The firmware has no writer of flash**: no flash driver, no store of settings, no slot in flash. The first instructions of every start close all of flash with the chip's access control, and nothing linked refers to the flash controller. The loader, the Bluetooth stack that it uses and the chip's configuration memory are then out of reach of every program, and of every failure of the firmware but a wild write.
- **The watchdog is the loader's, and one function feeds it**, from the firmware's loop, and only when the chip's own registers say that the button's pad is an input with its pull-up and reads high. A hang, a halt, a starved loop and a held button end in the same reset, after which the loader reads the button.
- **A program lives in RAM, for one start.** Section 28's slot is here a range of RAM, and its console a Bluetooth service on Zephyr's controller and host, as on the nRF52840 Dongle (section 32), whose chip this is. A hold of the button of three seconds opens a load start; what is loaded runs in the start that its load ended, and every other start runs the program that is linked into the firmware. A program that brings the firmware down is gone with the restart it caused.
- **Nothing has run on a watch.** What a host and the Dongle can show is shown there first, and the owner is asked again before each firmware that is loaded onto it.

## Context and requirements

The Bangle.js 2 is a sealed watch by Espruino's maker, with an nRF52840 whose flash begins with Nordic's boot record and Bluetooth stack. The owner has one, lets firmware be loaded onto it without a debug probe, and said: "We are not building production watch fw". No release names the board.

**What is promised, and against what.** The watch can always be given another firmware over Bluetooth, the maker's own among them:

| Against | What holds | By what |
|---|---|---|
| Any SMLMicro program | The way back, whole | No instruction names an address, and the table has no entry for the watchdog, the flash or the button's configuration (section 3) |
| A failure of native code that stops progress: a hang, a halt, a fault, a starved loop, interrupts masked for good | The way back | The loader's watchdog and the one feeder |
| A wrong write by native code, ours, Zephyr's or the radio's | A write to flash faults. One to the configuration memory, to the watchdog's reload register, to the button's pad through a peripheral or to the register of the deepest sleep is not contained by the chip | The access control; for the rest, what is linked and checked makes it unlikely, and no more |

**The scope** is a ready-made firmware (section 28) whose programs use the button, the motor, the backlight, the charging sign, the battery's voltage and Bluetooth (section 31). Left out: the screen, which the firmware switches off; touch, the sensors and the satellite receiver; sleep beyond the kernel's idle; the external flash, with the maker's files; the maker's Bluetooth stack, which is never called; and a program that outlives a restart.

**Sources.** Everything is read from files pinned in appendix C: the maker's source, documents and published loaders [H91, H92, H94], Nordic's SDK [H93], CircuitPython's port [H95] and Zephyr v4.5.0 [H53]. The maker's files are under MPL-2.0: read for facts, never copied or generated from.

**What the loader does** [H91, `targets/nrf5x_dfu/`], first at every reset:

- *With the button released* after a start by power it switches the watch off [`main.c:375-389`]. After another reset it looks in the external flash for a firmware file, which the maker's update app leaves there, and writes one that differs from what is installed over the application's range itself [`flash.c:365-475`]. Then it starts an installed firmware that is whole, and stays in update mode where none is [`main.c:139-226`].
- *With the button held* it shows a bar for two and a half seconds. A release during the bar is update mode; a button held through the bar starts what is installed. The loader starts what its settings do not mark invalid, and never asks whether it is whole [`main.c:141-204`].
- *Update mode* takes a package signed with a key that the maker publishes, "so that anyone can upload their own" firmware [`README.md`]. It ends in a reset after 30 seconds without traffic [`sdk15/sdk_config.h:180`] and when the button is held for a second [`main.c:233-240`].
- *Before it starts a firmware it starts the watchdog*: five seconds, one reload register, counting through sleep [`main.c:213-222`]. A started watchdog cannot be stopped or set anew, and a reset by software leaves it counting [H92, the product specification, 6.36 and 5.3.6.8]. Software cannot ask for update mode, and the loader protects no flash [H91, `boards/BANGLEJS2.py:98`].

**The button at the loader has one rule: let go when the bar shows.** That is update mode whether the installed firmware is whole or broken. A button held through the bar after a broken installation starts half a firmware, so no gesture of ours holds the button through the bar, and the page of the first installation says so. A watch whose installation broke is left alone: the loader comes back to update mode by itself.

## Overview

### The layout and the package

Of the chip's 1 MiB of flash, the boot record and the Bluetooth stack have the first 0x26000 bytes, and the maker's store and the loader with its settings everything from 0xF4000. Between them lies the application's range, which the loader writes in an installation; the firmware begins at its start [H91, `targetlibs/nrf5x_15/nrf5x_linkers/`; H93, `dfu/nrf_dfu_types.h:134-139`].

**A firmware of ours is at most 232 KiB.** It and Espruino 2v29 then fit together into the application's range, whichever is installed, and a transfer that breaks off leaves the watch as it was, *if the loader knows the installed firmware's size*. The loader lays a new firmware behind the end that its settings record for the installed one [H93, `dfu/nrf_dfu_utils.c:99-103`], and only an installation through update mode records it: Espruino's own App Loader puts a file into the watch's storage, from which the maker's loader writes the firmware and leaves the size of the one before it [H91, `targets/nrf5x_dfu/flash.c`, `flashDoUpdate`]. After that a transfer can overwrite the end of the installed firmware, which still counts as valid.

**What the firmware leaves out to fit** is what no part of it asks for, or what costs time and no promise; the checks of the first code, the feeder, the controller's assertions and the table's checks stay. Three kinds:

- *Of Zephyr*: the tables and the code by which a stack is walked, which nothing here walks; the link layer's encryption, its faster rate and its own request for another interval, which the host makes by a message instead; and the digest of the table with the cipher that it needs. Without the digest a phone has to read the table at each connection, since the firmware still says that its table can change (section 31). The controller is built for size.
- *Of the port*: its code is built for size, the loader's lines and the console among it.
- *Of the engine*: its loader, its admission and what stands around the scheduler's work in a call are built for size. The interpreter, the collector, the scheduler and the way of a message are built for speed, as on every board.

**Two things are seen before each load of ours**, under Espruino: the watch's storage holds no file `.firmware`, which would replace our firmware at a reset with the button released; and the word at 0xFF018, the recorded size, is 602,676, the size of 2v29. The rehearsal of the way back installs 2v29 through update mode, so it leaves both so. Nothing of ours writes that storage or that word.

**The package.** A tool of the build makes the loader's package from the linked file, and holds that file and the board's description to the checks of "Never lost" itself, on the bytes that it then packages, so it packages no firmware unchecked. It makes no other than this, and has no option for any of it:

- *version 255, exactly*, as the maker's packages say [H91, `boards/BANGLEJS2.py:96`]: below it the loader refuses ours, and above it the maker's;
- *the hardware's number and the Bluetooth stacks* of the maker's packages;
- *one application*, and no loader or stack beside it;
- *the firmware's range alone, from 32 KiB to 232*, and first a vector table whose stack is aligned and in RAM and whose entry is a Thumb address in the range, both of which the stack's start code takes as they are. A smaller firmware is filled up. The lower bound spares the loader's settings page, which Espruino's return writes once for each step as long as the installed firmware [H93, `nrf_bootloader_fw_activation.c:83-133`].

The tool reads the finished package back, each field against the one value that it may have, and verifies its signature with the public half of the key. The same reader has first to take the maker's own package of 2v29 [H94], whose signature the same key verifies: that is the evidence, without a watch, that the form and the key are right. It also holds the size of the maker's firmware against the 232 KiB that ours may have beside it. A signature is another one each time, so two packages of one firmware are not the same bytes.

**The key** is a file of the maker's source at the pinned commit, named by its SHA-256, which the fetch step takes as it takes Zephyr. The step is one of its own, which no other build needs. No byte of the key enters the tree, a message of the tool or a package, which holds a signature. That the project signs with another project's key is the owner's decision (27 December 2026): the maker publishes it so that others' firmware can be installed.

### Never lost

**The first code takes one thing on trust, and checks it.** The loader's ordinary path leaves the watchdog running and every interrupt disabled [H93, `nrf_bootloader_app_start.c:58-66`]; a path through an error of its own can leave another state. The first code runs in Zephyr's hook for code before anything else of a firmware [H53, `arch/arm/core/cortex_m/reset.S`, lines 107 to 110], on the stack it is entered with and with no memory of its own. Zephyr's start, behind it, sets its own vector table and interrupts and makes the machine quiet, as every start does (section 14). The first code does four things, in this order:

1. *The watchdog is exactly the known one*: running, five seconds, the first reload register enabled and no other, counting through sleep. Otherwise the first code goes no further and resets the chip. It starts no watchdog and changes none.
2. *All of flash is closed* and read back; otherwise the same.
3. *The loads are off*: the screen by its own switch [H92, the screen's data sheet, on its power-on sequence], the motor and the backlight by pads driven low.
4. *The button's pad* is an input with its pull-up.

**A firmware that goes no further restarts without end**, each time through the loader, and empties the battery in a time that nobody has measured. Nothing counts the restarts or ends them: a person holds the button, lets go when the bar shows, and installs another firmware.

**One function feeds.** The firmware's loop, on the engine thread, calls it on each pass and at the latest every quarter of the watchdog's period, in every start (section 30). With interrupts masked it reads the button's pad in the chip's registers, its direction, its input buffer, its pull and its level, and writes the reload register only when the pad is an input with its pull-up that reads high; so no feed follows a press that came before its reading. Nothing else writes that register: Zephyr's watchdog driver and its task watchdog are not built in, and the check of the linked file finds one reference. With no case of its own, the feed then stops and the watchdog resets the chip into the loader: for a held button, which the loader then finds held; for a pad that anything has made an output, disconnected or left without its pull; for a firmware that hangs, halts, masks interrupts for good or starves the engine thread; and for a start that does not come to the loop, since no code before the loop feeds.

A program cannot reach the function, the register or the pad's configuration, and one that never yields is stopped by fuel. The feed does not remember, so a press of five seconds restarts the watch.

**The button's pad has one user.** A peripheral that drives a pad does so without changing the configuration that the feed reads [H92, the product specification, 6.10]. So the board's resolved description names pad 17 in one place, the button's input, and in no peripheral's pins, which the build checks, as it checks that the slow clock, which the watchdog counts, is the chip's own oscillator. A pad that code of the firmware gives to a peripheral by itself is not in the description, and no code does. The table's entry for the button admits the pull up alone and no output, and letting the pin go leaves the pad as it is.

**Flash that is closed.** The chip's access control makes a range of flash unwritable until the next reset: a region is set once and is at most 512 KiB, and a write or an erase into it is a bus fault [H92, the product specification, 6.3]. Two regions cover the chip's flash, so no code of the firmware, a defect's included, writes any of it. They are the last two of the chip's eight, on the watch and on the Dongle alike: a loader may have closed its own pages with the first ones before it starts an application, as Nordic's does [H93, `nrf_bootloader_app_start_final.c`; H59, the same file, with up to four], and a first code that took one of those would read back another's values and reset for ever. Every way into the loader is a reset, which opens the regions for the loader.

**The configuration memory is outside the access control.** A write to it goes through the flash controller, whose write has to be enabled first, and the firmware links nothing that refers to the controller. The check of the linked file finds every instruction that forms an address in the controller's block of registers; the access control's registers lie in that block, and the first code's writes to them are the only references admitted. So an erase of a page, of everything or of the configuration memory, and the enabling of a write, each fail the build, and no list of them has to be complete. Nordic's start code writes the configuration memory where the board's description asks for the antenna's pads as pins or for the reset pin [H53, `modules/hal_nordic/nrfx/mdk_config.h`, lines 489 to 497]; either request links such a reference, and the watch's board takes no file of another board's. Zephyr's option for the instruction cache, whose register is the controller's, is off [H53, `soc/nordic/nrf52/soc.c`, lines 30 to 33]. The same check finds no reference to the register of the chip's deepest sleep, which would stop the watchdog [H92, the product specification, 5.3.3]. It is a check and not a wall: native code that wrote the controller's enable and then a word of that memory would not be stopped by the chip.

**The slow clock stays as the loader left it.** The chip forbids a write of the clock's source while the clock runs [H92, the product specification, 5.4.2], and Zephyr's start writes it without asking [H53, Nordic's module, `nrfx/drivers/src/nrfx_clock_lfclk.c`, line 204]. On the watch the clock is never at rest, since a running watchdog forces the chip's oscillator on where nothing else runs [H92, the product specification, 6.36]; what the clock's state then reads is not said there, so to ask the state first would not do. So **nothing of the firmware writes the source**: a clock that runs goes on, and one that does not starts from the source that it finds: the chip's oscillator, as a reset leaves it, or the crystal where a loader chose that, and then the clock runs from the chip's oscillator until the crystal does [H92, the product specification, 5.4.2]. The board states the oscillator's accuracy to the radio in every case, which the crystal's is better than. The start is asked of a running clock too, as Nordic's driver does [H53, the same file, lines 223 to 282]: Zephyr's calibration and its Bluetooth controller hear of the clock by the interrupt that answers. The kernel is built not to wait for the clock at its start [H53, `drivers/timer/Kconfig.nrf_xrtc`], so no start waits for it; the controller waits for that interrupt for a second at most, before it first advertises [H53, `subsys/bluetooth/controller/ll_sw/nordic/lll/lll_clock.c`]. Whether a calibration ends while the clock runs from the crystal is not known; one that does not keeps the fast crystal running, at the battery's cost.

### Loading a program

`smlm run` and `smlm stop` do what they do on every board, and the frames, the header written last, the deadline and the report are section 28's. Four things are the watch's.

**The slot is a range of RAM, and one start takes it.** `spec/slot` states its place and capacity, 64 KiB with its header: a range that Zephyr's start leaves as it finds it, and that the maker's loader, which every reset passes, has to leave alone too. In each of the loaders that were read, the data that its start clears ends at 0x20007E40 or below, and its stack begins at 0x2003FFF0 [H94, the first word and the constants of the C start]. So the slot lies at 0x2002C000, above the firmware's 176 KiB, with 16 KiB left to that stack, and the mark just below the slot, since the lower RAM is what that loader clears. Whether both pass the loader, the watch shows. A load start makes no engine and receives the image; an end stores the mark that says *done* and resets, as on every board. The start that finds that mark judges the slot's header and digest and runs the image in place, from RAM. Every other start, by power, by the watchdog, from the maker's loader or at a load start's deadline, never reads the slot and runs the firmware's own program: an image linked into the firmware as a catalog entry of its build (section 10), which answers a press of the button with the motor. A start that finds the slot empty, after `smlm stop`, runs it too; one that finds a program that the loader refuses says so and runs none (section 28, "A slot in RAM"). So no program outlives the start it was loaded for, RAM that a reset left in doubt is never taken for a program, and no image changes under an engine, since no start has both an engine and the loader.

**The button opens a load start, and nothing else does.** The loop that feeds also times the button, by the kernel's clock. In a normal start it looks at the button four times a second, so a hold is timed from a quarter of a second behind the press at the latest, and the last feed is not older than that when the hold begins. At three seconds of a hold the firmware runs the motor briefly, and the person then has a second and a half to let go. The motor stands still behind that, also where the program had it run. When the button is then let go, the firmware stores the mark that says *load* and resets; the release was just read and fed, so the loader has the watchdog's whole period for its pass. A person who holds on is taken by the watchdog to the loader's bar. One button so has three lengths: below three seconds a press is the program's; let go after the buzz, it opens a load start; held until the bar, it reaches the maker's loader. The feed's own reading is what times the hold, so the button has one reader. The load start buzzes twice when it listens, and ends at a deadline that no traffic moves, by a reset into a normal start. A hold in a load start opens nothing: let go in time it changes nothing, and held on it ends that start by the watchdog, as anywhere.

- *Nothing from the air is read outside a load start*: the characteristic that takes bytes is a row of the load start's table and of no other, so section 28's request does not exist here.
- *A failure opens nothing.* The start after the watchdog's reset, a load mode on a board with a cable, is a normal start here: else each defect that is reached over the air would open the watch to whoever is near.
- *A mark is taken on its own check alone*: the loader 2v25 erases the chip's record of the reset [H94, at offset 0x4C6C of its image].

**The firmware draws the number.** Section 28's loader takes frames only under the number that a request brought from `smlm`, and a load mode without a number admits the request alone and has no deadline. Neither fits a start that a button opened. So the firmware draws the number, at random and never zero, when it stores the *load* mark; the load start says it in its opening line; and `smlm`, for this board, takes its command's number from that line and sends no request. From there the loader is section 28's unchanged. The number ties a result to this load start and gives no authority, as on a cable. A link that ends ends its transfer: the firmware expects a begin, so no link goes on with what another began, and drops what came over the old link and was not read yet. With no opening line, `smlm` says that the button has to be held.

**The console is a service of the firmware's own**, with two characteristics: one by which the firmware tells its lines to whoever subscribed, and one that takes bytes, as a stream. A subscription counts as the console's opening. The identifiers are the project's own and stand in `spec/slot`; `spec/bluetooth` keeps them from every image. The radio runs in a load start and in the start that a load ended, whatever the program asks, and otherwise as section 31 has it. The firmware advertises the console's service in a load start alone, where no program's data needs the packet; in the start after, `smlm` comes back to the watch that it loaded. Zephyr has storage for one link (section 31): while `smlm` listens, no phone reaches the program.

**What a neighbor can do and hear.** Nothing is paired and nothing is encrypted:

| | Who | When |
|---|---|---|
| Install a firmware, which is native code with the whole watch | Anybody in range, by the maker's design | While a hand on the watch has it in update mode |
| Load, replace or remove a program | Anybody in range | In a load start, which a hand on the watch opened, for two minutes |
| Read the report, what the program says with `Log.line`, and an image as it is loaded | Anybody in range, connected or listening to another's link | In a load start and in the start that a load ended |
| Read and write a program's characteristics | Anybody in range (section 31) | While a program serves them |
| Pass for the watch: be sent the program, and answer with a result of their own | Anybody in range with a device that says the console's service | While `smlm` looks for the watch |
| Keep the one link | Whoever connects first | While they stay: from a load for one load start, from listening for good |

**`smlm` reaches the watch through a helper program**, `smlm-bluetooth`, that it starts from an argument vector: one small program in C against macOS's own Bluetooth framework, through the C interface of the system's Objective-C runtime, built with `smlm` on macOS alone. No tool of another project and no web page is depended on. On other hosts `smlm` says that it reaches a watch on macOS alone. No release has the helper, as none names the watch.

- **The helper is a pipe.** It scans for the console's service, connects and subscribes. From then on what `smlm` sends it goes to the watch, and what it hands back is what the watch said, byte for byte, with nothing of its own between. So `smlm` has one reader for the consoles of all boards, and all of the helper's output is untrusted input to it. Why the helper ended is its exit status, one of a closed set, and `smlm` has the words: macOS does not let it use Bluetooth, Bluetooth is off, no watch was found, more than one was, the watch did not come back.
- **A reset of the watch does not end it.** It goes back to the watch that it was linked to, for a stated time, without a scan, so that no other one can take its place. To `smlm` the watch is then like a board behind a bridge, whose port stays open (section 28). A line never begins on one link and goes on on another: what waits when a link ends, and what `smlm` sends while there is none, is dropped, and `smlm` starts over. A start of the watch that serves no console has ended the program's run, and ends the helper.
- **The watch answers each write**, of a packet at most, and the helper sends the next one behind the answer. That is the only flow control, so the characteristic that takes bytes takes writes with a response.
- **The watch is looked for only where the person names it**: `--board` with a part of its name, `--board bangle`, that fits no attached board. macOS asks the person's leave the first time that a program uses Bluetooth, and a search lasts up to a minute, in which the person can still hold the button; neither concerns someone whose board is on a cable. Without the name `smlm run` never looks for it. With more than one watch in a load start the command ends, since nothing tells them apart; the others' load starts end by themselves.
- **While `smlm run` stays, no phone finds the program**: the one link is `smlm`'s, and it says so at the start, and at its end under which name a phone finds the watch.

### The table

A part has one name: that of its maker's programmers [H92, `boards/Bangle.js2.md`] or of CircuitPython's [H95, `pins.c`], where they have one. `TEMPERATURE` and `BLUETOOTH` are the Dongle's.

| Name | Kind | What a program sees |
|---|---|---|
| `BTN` | `Pin.input`, with the pull up alone | Low while pressed, for presses below three seconds |
| `VIBRATE` | `Pin.output` | `true` runs the motor |
| `BACKLIGHT` | `Pin.output` and `Pwm.output` | `true` lights it; a wave's high time is its brightness (section 29) |
| `CHARGING` | `Pin.input`, with the pull up alone | Low while the watch charges |
| `BATTERY` | `Analog.input` | `Analog.microvolts` answers the battery's voltage: the full scale has the board's divider of four, and the sampling time is the converter's longest, for the divider's 750 kilohms |

The motor and the backlight stop with their holder, as the Dongle's LEDs do (section 32): each end leaves the part off, by a pad driven low, so their entries admit the ends `low` and `release` alone.

Every other pad is left out, and so out of every program's reach: the screen's, the external flash's, the sensors', the debug port's, the antenna's, the reset pin's and the crystal's. Two sensors on I2C are a later row, once the fitted parts are known: the maker lists two pressure parts at one address.

## Invariants

| Invariant | Why it holds | What would break it | Checked on a host; the seed |
|---|---|---|---|
| Nothing of the firmware writes flash or the configuration memory | Nothing linked refers to the flash controller, and all of flash is closed first | A flash driver or a store of settings linked in; another board's file | A reference of each kind in the linked file; a region one page short |
| The watchdog is fed only while the button's pad is an input with its pull-up and reads high | One function writes the reload register, and reads the chip's registers itself | A second feeder; a reading through a driver's state; a peripheral on the pad | A second write in the linked file; the level read alone |
| Nothing writes the source of the slow clock | The board's own function starts the clock; Nordic's driver is built without its writes | A driver that writes the source by another path | A write in that function; in the linked file, a write, and Nordic's driver as it ships |
| No start goes on under a watchdog other than the known one | The first code compares it exactly and otherwise resets | A comparison that admits a second reload register | The reload registers' comparison left out |
| A program runs only in the start that its load ended | A start reads the slot only with the *done* mark, and every start clears the mark first | A start that judges the slot whenever it holds a header | The slot read without the mark |
| Only a load start reads the console, and only the button opens one | The characteristic that takes bytes is a row of the load start's table alone, and the *load* mark is stored at one place | A request line carried over from a board with a cable | The row in the normal table, and a frame is answered |

## Interfaces

- **`spec/slot`** gains a slot whose memory is RAM, as a fact of the board; the console's service and its identifiers, which **`spec/bluetooth`** reserves as it reserves short ones; the length of the hold and the load start's deadline; and a loader that says a number of its own drawing.
- **Section 28** gains such a board, a firmware's own program, and the button as a third way to open a load mode. What it says of loading over the air stands for every other board.
- **Section 30** gains a choice by the board of the console and of the watchdog's feeder, where the glue takes Zephyr's watchdog driver and a serial console for every board, and a start that leaves a running slow clock alone.
- **Section 31** gains a table without its digest, a firmware that starts the radio for no program, the console's rows in its table, and this board's rows in its list of what anybody in range can do. No release names the watch, so its promise for 0.1 stands.
- **The build** gains the packaging tool, the fetch of the maker's source, the checks of the linked file and of the board's description, and the helper on macOS.

## Failure handling

| Failure | What happens | What the person does |
|---|---|---|
| The firmware hangs, halts, is starved or never comes to its loop | The watchdog resets the chip within five seconds; the firmware's own program starts | Nothing, or loads the program again |
| The firmware fails at every start, or its first code goes no further | It restarts without end, on the battery | Holds the button, lets go when the bar shows, installs another firmware |
| The loader's own copy of a firmware is cut, and none is whole | The loader stays in update mode | Leaves the button alone, or lets go when the bar shows; sends it again |
| A load breaks off, or its link ends | The load start expects a begin until its deadline; then the firmware's own program | Runs it again, or holds the button again |
| The battery runs flat | The loader leaves the watch off when power comes back, until the button is held [H91, `targets/nrf5x_dfu/main.c:378-388`] | Charges it, holds the button, lets go when the bar shows, and waits half a minute, after which the loader starts the firmware, or installs one |
| The loader, the Bluetooth stack or the configuration memory is damaged | Not recoverable over Bluetooth | A probe on the back's contacts, and an image that the maker does not publish |

## Security

Section 3's model holds: the image is untrusted, and the loader's checks, quotas and isolation are those of every board. What is this board's stands in "What a neighbor can do and hear", and it is the owner's choice for a watch that is no product: no pairing, no private console, and no proof of whose hand opened a load start beyond the button. A product would need all three.

The bytes of the console are untrusted input to section 28's reader, bounded before they are stored; its fuzz target cuts lines at every byte. A stranger can make the firmware spend a load start's time, which its deadline bounds, and nothing that wears. An image in RAM is not kept from native code as one in closed flash is: a wild write of the firmware's could change code that the loader has admitted, which is the third row of "What is promised".

## Verification

**On a host**, each case with the seed that shows the code under test ran: the tests of "Invariants", over the chip's registers as plain memory; the table, each name against its pad; and:

- *The ready-made firmware* with its glue, over the chip's registers and a stand-in for Zephyr's Bluetooth host: the hold and its release, the console in pieces of every size, a load under the firmware's number, a stop, a link that ends in the middle, a deadline. Seed: a transfer that a second link goes on with.
- *The package*: a refusal for each wrong field, versions 254 and 256 and a firmware above 232 KiB among them; a signature that the public half verifies. Seed: the version taken from an argument.
- *The linked file and the board's description*, over each trial firmware and the ready-made one, a seed for each: a second write of the reload register, and any write of it in the firmware that never feeds; a write of the watchdog's configuration; a reference to the flash controller, by each kind of erase and by each of the description's two requests; the deepest sleep; a write of the slow clock's source; a call into the Bluetooth stack; a peripheral on the button's pad.

**On the Dongle**, with its own button for the watch's and a first stage for the maker's loader, which starts the watchdog with the loader's values and resets by software. The firmwares are the test's own, over the watch's first code, feeder and start of the slow clock. **None of them writes toward the Dongle's own loader, its settings or the configuration memory**, which are that board's way back: each file is checked as linked like the watch's, and the one writer, the third case's, is admitted with two unused pages that its code names as constants, one in each half of flash and both far from the loader. In this order, the first three before anything of ours is loaded onto the watch:

1. *The watchdog that the firmware did not start.* A hang seeded at each stage of the start, a halt, masked interrupts and a starved engine thread each come back within the period. Seed: a feed placed before the loop.
2. *The button stops the feed*, with the pad claimed as the glue claims it for a program and without; a program under the engine holds it in the fifth case. Seed: a feed that reads no button.
3. *Closed flash faults.* A build of the test's own, with a writer that no firmware of the watch has, writes and erases unused pages behind the end of its own installed file, up to which the Dongle's own loader may have closed the flash. Seed: the region of the lower half left out, in which neither the loader nor its settings lie.
4. *The slow clock*, left by the first stage forced by the watchdog alone, running from the chip's oscillator and running from the crystal, for which the first stage starts the clock before the watchdog and makes no reset behind it, since the source is written only at rest: the firmware starts and advertises in each and writes the clock's source in none, and the record has in each the value of the clock's status register, and whether a calibration ends. Seed: Zephyr's start as it ships.
5. *A load over Bluetooth* from the Mac's helper: the hold, loads of about 10 KB and of the slot's capacity, a stop, a link broken at each step and a deadline.

The fifth case's firmware is the watch's ready-made one and no other: its sources, its engine, its place in flash and the watch's pads, but for the motor's, which on the Dongle is wired to the reset. The build holds every option of Zephyr's and the devicetree to the watch's. What is measured of the radio's controller then speaks for the watch, whose instruction cache is off as here. Three things stand beside it. *A hand on the button*, since the board may stand where nobody is: a timer that turns the pad's own pull-up into a pull-down for three and a half seconds, which the feed and a program see as a press. *Measures*, which the link puts in front of the controller's own questions whether it is too late, and of the converter's read. And *a way back by itself*: the first stage counts the starts, and eight in which no loaded program ran end in the Dongle's own loader, and no start lasts longer than five minutes, so a firmware that hangs, that restarts, that nobody loads or that opens no load start goes back. The firmware has no USB, which the watch's range has no room for, so between two installations the board is seen over Bluetooth alone. The packaging tool refuses it by a function that it alone has. Seeds: a start that hangs before the loop, a record of the starts that is lost, and a start that nothing ends, each of which has to end in the Dongle's loader; handlers kept out for five milliseconds beside a loaded program, for which the controller has to assert and the measures to say so.

**On the watch**, each step after the owner has been asked, in the order that the owner confirmed, with update mode entered and Espruino put back after each:

1. With Espruino alone: the loader identified from the running firmware, and the work stopped if it is none that was read; the storage seen to hold no firmware file; update mode entered five times with nothing sent; the watchdog seen under Espruino; Espruino 2v29 put over itself through update mode, with the word at 0xFF018 read before and after. The two things of "The layout and the package" are seen again just before each load that follows.
2. The smallest program of ours, with no Zephyr, no feed and no writer: the first code, then one buzz, then a wait for the watchdog. Its file is the one that passed the check of the linked file.
3. A firmware under Zephyr that never feeds.
4. One that feeds a stated number of times and then stops, so that it ends whether or not the button is read aright on this watch. It shows the button's stop five times of five, and that the mark and the slot's range pass the maker's loader. No other firmware has such a count.
5. The ready-made firmware: the hold, `smlm run` and `smlm stop`.

## Costs

A feed is a masked section of a few reads of registers and one write, four times a second in a normal start, so the chip wakes that often. Every reset passes the maker's loader, which takes more than half a second and writes on the screen [H91, `targets/nrf5x_dfu/main.c:416-435`], and a load takes two. The slot's capacity is RAM that no program's heap has. A byte of a load is copied from Zephyr's packet into the console's buffer, from there into its line, and decoded into the slot, as on a board with a cable. The time of a load and the radio's power are not measured. Each write waits for its answer, so with the shortest packets, of 20 bytes, the slot's capacity takes close to 5,000 answers, which a load start's two minutes may not have room for: the firmware's configuration takes the longest packets that the controller has.

## Alternatives considered

- **A slot in flash, as on every other board.** A program would outlive a restart. It needs a flash driver, which is a reference to the flash controller in every start, an open range in the access control, and a bound on what a neighbor can make the firmware erase. Put off, as a design with a review of its own (tracker `bangle_program_kept_in_flash`).
- **Receiving and running in one start.** Nothing but the mark would have to pass the maker's loader. Rejected for now: Zephyr's host would be started before the program's table is known, where section 31 registers a table before the host and never under a link. It is the fallback if the slot's range does not pass the loader.
- **The button held through the loader's bar as the way into a load start**, or a press in the first seconds of every start. The first is rejected: after a broken installation the same motion starts half a firmware. The second costs every start those seconds and a person two presses, and is the fallback if no mark passes the loader.
- **Pairing.** Declined for a hobby watch by the owner's word.
- **Starting a watchdog where the loader left none, or Zephyr's watchdog driver.** Rejected: one rule, the known watchdog or a reset, has no second configuration to get right, and Zephyr's driver feeds without the button.
- **A count of feeds in every firmware.** It guards against a button that is read wrong on this watch, which one trial firmware shows once.
- **A model of the way back in TLA+.** The feed is one function of four fields, which its host test covers.

## Risks and open questions

**Unproven until the watch** (tracker `bangle_first_contact`): which loader the owner's watch has; that the Bluetooth stack's start code reaches our vector table, and that Zephyr starts behind it; what the loader leaves of the slow clock and of RAM, and so whether the mark and the slot's range pass it; that the button's pad reads low when held, with our reading; that the maker's loader takes a package of ours and the maker's after ours; and that a watch whose battery ran flat charges and starts under our firmware.
