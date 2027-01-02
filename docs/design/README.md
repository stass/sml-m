# SML/M design specification

**A statically typed functional language, a small bytecode machine and a host-managed runtime for several independent applications on a microcontroller.**

Draft 0.7 · 15 December 2026 · supersedes "Embedded ML for Cortex-M55", draft 0.1  
Device targets · Boards, each a port with a section of its own: the RP2040 (23), the RP2350 (35), the nRF54L15 (24), the nRF52840 and the nRF52833 under Zephyr (32, 36) and the ESP32-S3 (33, 41) in 0.1; the Cortex-M55 (15, 25) experimental in 0.1 · bare metal and Zephyr in 0.1; FreeRTOS later  
Host targets · macOS, Linux and FreeBSD on 64-bit processors in 0.1  
Later targets · Espressif ESP32-P4 (RISC-V)  
Companion · [implementation plan](../implementation-plan.md)

SML/M is Standard ML for microcontrollers: a dialect of SML with Erlang-style processes, not a complete Standard ML '97 implementation. Newly written code is licensed under BSD-2-Clause.

Each section of the design is its own file; this file holds sections 1-3 and the index.

## Sections

- [4 Language](04-language.md)
- [5 Regions and locality](05-regions-and-locality.md)
- [6 Values, objects and collection](06-values-objects-and-collection.md)
- [7 Binary data](07-binary-data.md)
- [8 Compiler](08-compiler.md)
- [9 Virtual machine](09-virtual-machine.md)
- [10 Image format and admission](10-image-format-and-admission.md)
- [11 Fuel and scheduling](11-fuel-and-scheduling.md)
- [12 Applications and processes](12-applications-and-processes.md)
- [13 Devices](13-devices.md)
- [14 Firmware integration](14-firmware-integration.md)
- [15 Cortex-M55](15-cortex-m55.md)
- [16 Budgets and performance](16-budgets-and-performance.md)
- [17 Diagnostics and debugging](17-diagnostics-and-debugging.md)
- [18 Verification and conformance](18-verification-and-conformance.md)
- [19 Walkthrough · receive to report](19-walkthrough.md)
- [20 Risks and open questions](20-risks-and-open-questions.md)
- [21 POSIX hosts](21-posix-hosts.md)
- [22 Bulk kernels](22-bulk-kernels.md)
- [23 RP2040](23-rp2040.md)
- [24 nRF54L15](24-nrf54l15.md)
- [25 Cortex-M55-HP on the Alif DevKit](25-alif-devkit.md)
- [26 Instruction search](26-instruction-search.md)
- [27 Avoidable work](27-avoidable-work.md)
- [28 The app slot and the ready-made firmware](28-app-slot.md)
- [29 Color LEDs, analog inputs and PWM outputs](29-color-leds-analog-pwm.md)
- [30 The Zephyr port, with a radio stack beside the engine](30-zephyr-port.md)
- [31 Bluetooth for programs: services, characteristics and the advertisement](31-bluetooth.md)
- [32 nRF52840 Dongle](32-nrf52840-dongle.md)
- [33 ESP32-S3](33-esp32-s3.md)
- [34 A HUB75 panel on the ESP32-S3](34-hub75-panel.md)
- [35 RP2350](35-rp2350.md)
- [36 BBC micro:bit V2](36-bbc-microbit.md)
- [37 Libraries and frameworks: the layers above the base](37-libraries-and-layers.md)
- [38 SPI](38-spi.md)
- [39 What a program says to the person at the computer](39-program-text.md)
- [40 Bangle.js 2](40-bangle-js-2.md)
- [41 LilyGO T-Deck](41-lilygo-t-deck.md)
- [42 The store: values kept without power](42-store.md)
- [43 Timed pulses](43-timed-pulses.md)
- [44 Displays: a picture is a value](44-displays.md)
- [45 A part that is named and used](45-named-and-used.md)
- [46 Small games: a frame of things, and chance](46-small-games.md) (no library `game`: `Screen.frame`, `Screen.overlap` and `Random.below`)
- [47 A board that is a USB keyboard, a mouse or a gamepad](47-usb-keyboard-and-mouse.md)
- [48 Listening to a pin](48-listening-to-a-pin.md)
- [49 Recorded sound: a file beside the program, and a speaker](49-recorded-sound.md)
- [50 The first games: six, each on a part that a person has](50-first-games.md) (the list and its names; `Screen.lines` and `Tone.next`)
- [51 In the browser: a drawn board that runs a program](51-in-the-browser.md)
- [52 Rows: measurements that a board keeps and a computer fetches](52-rows.md)
- [53 The rest of the micro:bit: microphone, radio, touch, compass and light](53-the-rest-of-the-microbit.md)
- [Appendix A · Changes from draft 0.1](appendix-a-changes-from-draft-0-1.md)
- [Appendix B · Prior art and source map](appendix-b-prior-art-and-source-map.md)
- [Appendix C · References](appendix-c-references.md)

## 1 Summary

Programs are compiled on a workstation. Type inference, module elaboration, pattern compilation, locality checking and bytecode verification all happen there. The device runs immutable bytecode directly from addressable storage. One C23 interpreter serves every application. The same runtime runs programs on macOS, Linux and FreeBSD, as the `smlm` command or inside a host program that embeds it, with console streams, arguments, time and files (section 21).

An application (app) is a group of isolated processes in the Erlang style. Each process has its own fixed-size heap, its own garbage collector and a mailbox. Processes share no memory and interact only by sending copied messages. An app owns a fixed memory budget and a share of execution time measured in fuel.

Short-lived data must be cheap and predictable. A packet handler can match a borrowed frame, update a counter and build a reply without allocating one object on the collected heap. The compiler either confirms that property for an annotated function or points to the allocation that breaks it.

**The first demonstration.** On one M55, a sensor app, whose parser process sends each summary to its reporting process, runs next to a second app that loops, allocates and spawns processes. A third app timestamps a periodic wakeup and reports jitter. The sensor stream keeps moving while the second app exhausts fuel, collects and is eventually restarted. No message crosses from one app to another, since 0.1 binds no route (section 2, "Release scope"). The run produces a trace of dispatches, the measured worst service gap, peak memory by owner and the bytes actually copied. The demonstration follows 0.1 with the M55 board and with several apps in one firmware (section 2, "What 0.1 does not give a firmware maker"); the programs that 0.1 shows are its examples.

**Status.** This document states the target. What of it is built, and in which order the rest follows, is in the [implementation plan](../implementation-plan.md); what was measured is in the records that a section cites. No real-time certification and no secure execution of hostile code is claimed.

**Scope of use.** 0.1 is a runtime for supervisory logic, protocol processing, configuration, application state machines and the orchestration of native data processing. High-rate data paths and tight control loops stay in native code (section 13).

**Review.** The design has been through three external reviews, kept in the project's records repository under `reviews/` and cited as `records:PATH@COMMIT`. Appendix A lists what each draft changed. Draft 0.5 corrects what the second review found wrong, reduces the scope of 0.1, and turns the interface questions that remain open into design gates (section 20). Each gate is settled, with a short design note and a model, before the milestone that depends on it. The first interpreter slice waits only for the first gate. Draft 0.6 aligns the text with the third review, which approved that start, and gives that review's findings to the gates. Formal specifications are in `spec/` (section 18).

### Conventions

**Must** states a conformance requirement. **Target** and **hypothesis** mark quantities to measure. **0.1** is the first usable release. **Later** marks work that is designed for but deferred; section 2 lists it. Sizes use binary KiB and MiB. A VM word or slot is 32 bits. A code unit is one byte. Listings are SML/M unless marked C, TOML or text.

| Sections | Topic |
|---|---|
| 1–3 | Summary, scope, architecture |
| 4–5 | Language, regions and locality |
| 6 | Values, objects and collection |
| 7 | Binary data |
| 8–10 | Compiler, virtual machine, image format |
| 11–13 | Fuel and scheduling, apps and processes, devices |
| 14–15 | Firmware integration, Cortex-M55 |
| 16–18 | Budgets and performance, diagnostics, verification |
| 19–20 | Walkthrough, risks and open questions |
| 21 | POSIX hosts |
| 22 | Bulk kernels |
| 23 | RP2040 |
| 24 | nRF54L15 |
| 25 | Cortex-M55-HP on the Alif DevKit |
| 26 | Instruction search |
| 27 | Avoidable work |
| 28 | The app slot and the ready-made firmware |
| 29 | Color LEDs, analog inputs and PWM outputs |
| 30 | The Zephyr port, with a radio stack beside the engine |
| 31 | Bluetooth for programs: services, characteristics and the advertisement |
| 32 | nRF52840 Dongle |
| 33 | ESP32-S3 |
| 34 | A HUB75 panel on the ESP32-S3 |
| 35 | RP2350 |
| 36 | BBC micro:bit V2 |
| 37 | Libraries and frameworks: the layers above the base |
| 38 | SPI |
| 39 | What a program says to the person at the computer |
| 40 | Bangle.js 2 |
| 41 | LilyGO T-Deck |
| 42 | The store: values kept without power |
| 43 | Timed pulses |
| 44 | Displays: a picture is a value |
| 45 | A part that is named and used |
| 48 | Listening to a pin: a knob, a remote control, one wire |
| A–C | Changes from draft 0.1, prior art, references |

## 2 Goals and scope

### Goals

1. **A typed functional language for device applications.** An SML-flavored dialect with sized integers, algebraic data, pattern matching, modules, explicit regions and a bit syntax for wire formats.
2. **Isolated processes, several apps on one engine.** Processes share no memory and communicate by messages. A looping, leaking or crashing process cannot corrupt another process, and a misbehaving app cannot starve another app. Isolation is enforced by the language and the VM, not by hardware.
3. **Explained allocation.** Every allocation has a stated destination: frame slot, region, heap or room that a driver lends. Annotations turn "this path does not touch the heap" into a build error when false.
4. **Deterministic replay.** The same image and the same logical schedule of external occurrences produce the same results, fuel counts and scheduling decisions on a POSIX host, on QEMU and on a board. A run on a board or on a host can be recorded and replayed (section 11).
5. **Small footprint.** Targets: at most 64 KiB of flash for the scalar engine and a 128 KiB RAM arena for four resident apps.
6. **Speed.** Target: with the interpreter and the optimizing compiler, workloads run faster on each device target's board than the same C compiled to WebAssembly and run by the wasm3 and WAMR interpreters (section 16). Speed on a POSIX host, which is a release target and where the test suites run, is a goal too: it is measured with the same workloads against the same baselines built for the host, reported beside the board's and never in place of them, and not given up for a gain on the board without both numbers stated.

### Non-goals

- Hard real-time guarantees for interpreted code. Time-critical work stays in native drivers.
- Running hostile images. 0.1 accepts images from the trusted compiler only, on a board and on a host.
- Compiling arbitrary Standard ML '97 programs unchanged.
- An on-device compiler, a JIT, or native code loaded by an app. A host-side native back end is later work, and the change to the trust model it needs is decided with it (section 20).
- Hardware isolation between apps or from native code.

### Release scope

| Area | 0.1 | Later |
|---|---|---|
| Language core | Hindley–Milner core, datatypes, records, patterns, refs, arrays, immutable vectors, closures, `while`, floating point (`real`, `f32`) | Scalar fixed point (`Fixed.Q15`, `Fixed.Q31`), user `infix` declarations |
| Modules | Structures, signatures, transparent and opaque ascription | Functors, sharing constraints |
| Failure | `option`, `result`, uncatchable faults that stop the process | — |
| Memory | Explicit regions, locality checking, per-process sliding mark-compact collector run in slices | Automatic local placement, collection that skips settled data, no-heap profile that links the collector out |
| Effects | `@noheap`, `@noalloc`, `@nosuspend` | `@bounded(n)` fuel proofs |
| Binary data | Patterns, builders with explicit destinations, generated prefix parser | UTF segments, variable-width integer codecs |
| Concurrency | Isolated processes, typed bounded mailboxes, atomic copied messages, arrival-order `receive` with a timeout, services, monitors, spawn from declared process classes, restart policies in the manifest; messages among the processes of one app | Messages between apps, through routes (section 12); passing lent bytes between processes, selective receive, links, supervisors written in the language |
| Scheduling | Fuel, weighted round robin across apps, period caps, rotation of processes inside an app | Priorities, deadline scheduling |
| Devices | Devices handed to a process at its start, in a record that policy binds to the board's table; kinds declared once, with calls, bytes lent to read and to fill, watches and end policies; pins, I2C, and byte streams with one complete reference driver that receives by copy; timers; color LEDs, analog inputs and PWM outputs (section 29); the microphone, the touched pads and recorded speech of the micro:bit, and messages and voices between boards by Bluetooth (section 53); small screens (section 44) and the frames of a game (section 46); Bluetooth on Nordic's chips (section 31); values kept without power (section 42); on POSIX hosts, console streams, program arguments, an exit status that says how the program's processes ended, and calendar time (section 21). A part is named on a board's page only where a run on that board has shown it | A full description language for kinds, direct loans of DMA spans, a service interface for the NPU; a board that is a USB keyboard, listening to a pin, sounds from files (sections 47 to 49); on POSIX hosts files opened beneath granted directories, an exit status of the program's own choosing, sockets and further file operations |
| Firmware integration | A ready-made firmware for each fully supported board, which takes one program by `smlm run` and comes back by its watchdog when it hangs (section 28). Nothing is promised to somebody who builds the runtime into a firmware of their own | Arenas by memory class and the catalog of several apps with a policy for each as a promise, the health interface for the watchdog, next-wake and sleep information, the crash record and the snapshot decoder, the store of section 42, the same C interface embedding the runtime in a host program, with the POSIX port as a library, each with its guide. Typed C endpoints, by which a firmware's C sends to a service and takes what an app sends it (section 14), a flash backend for the store, sleep modes that lose memory, independent app update, VM-level breakpoints |
| Hosts and boards | `smlm` on macOS on arm64 and x86-64, Linux on x86-64 and arm64, FreeBSD on amd64, each offered as a download once its archive was installed on a clean machine, macOS first; bare metal on QEMU `mps3-an547`, for the tests. Fully supported boards: the Raspberry Pi Pico and Pico W, the Pico 2, the BBC micro:bit V2, the ESP32-S3 on LilyGO's T-Deck, Nordic's nRF54L15-PDK and nRF52840 Dongle. Every other board with a table is experimental, the Alif DevKit among them | The M55 board as a promised target, bare metal and under Zephyr, with what waits only for it (the reference driver with DMA, sleep, the demonstration of section 1); FreeRTOS, Zephyr on other boards, the ESP32-P4 |
| Tooling | `smlmc` compiler as a standalone binary, listings, placement and size reports, disassembler, `smlm` to run a program on a host and, with `smlm new`, `smlm run` and `smlm stop`, on a board (section 28); a guide from the first blink to a sensor and a screen, and a language reference; a landing page whose board runs programs in the page | Memory planning report, measured workload report, debug builds and snapshots, recording a run and replaying it as a promised use, CMake integration, automatic timing analysis, live host session |
| Trust | Trusted compiler, structural verifier run at build time, formal specifications of the rules and protocols | Device-side typed verifier, untrusted images, updates with rollback |
| Performance | Three dispatch strategies (`switch`, computed goto, `musttail` tail calls) from one definition of each step, with a measured default per platform; scalar C helpers | The bulk kernel family with the two `CRC` rows as its first rows, and scalar rows for `Math` and the shortest digits, each priced by measurement on the boards (section 22). Superinstructions, the numeric bulk kernels with the `Dsp` structures and their MVE overrides, each override on a measured gain (section 22), a native Thumb-2 back end from the typed SSA program |

0.1 is a release for hobbyists, who load their own programs onto a board with `smlm run` and write no C (section 20, "Decisions recorded", 30 December 2026). The 0.1 column is what that release promises. It promises only what it holds: a board, a part or an example that one of its pages lists has run on a real board, and one that has not is left out or marked "not tried" (section 16, "Release gates and targets"). What the tree holds beyond the column is built and tested and promised to nobody yet, and no page of the release says more of it than a board has shown; the implementation plan's section "The first release" has the list of what is left. A later item moves into a release only with a measurement or a use case that justifies its complexity.

**What 0.1 does not give a firmware maker.** Somebody who builds the runtime into a firmware of their own gets no promise from 0.1. Not promised: several apps in one firmware, and messages between them or with the firmware's C (below); a guide, an example or a package for embedding the runtime, in a firmware or in a host program; health reports for a watchdog; a crash record that survives a reset; low-power sleep; a run recorded on a board and replayed on a computer; the memory planner; debug builds and snapshots; the TrustZone deployment of section 14; the M55 board, bare metal or under Zephyr. The header `smlmicro.h` and the port interface are in the tree and change without notice. The engine keeps every guarantee of sections 10 to 14 that these rest on, and its tests of several apps stay in the gate: what waits is the promise, with its evidence on a board and its guide, and no security commitment (section 20).

**What 0.1 leaves out between apps.** In 0.1 a program sends messages among its own processes and to nobody else. Two apps on one board run side by side and can send each other nothing. The firmware's C code can neither send a message to an app nor take one from it: the build generates no C function for a service, and the engine has no queue for messages from other tasks. A firmware's C and a program meet through a device instead: the firmware's author writes a kind and its driver (section 13), the program calls the kind's operations, and a watch tells the program that the driver has something for it. On a computer, `smlm`'s exit status says whether a program's processes ended by returning or by a fault; a program sets no number of its own, and it ends when none of its processes can run again (section 21). The connection is designed, in section 12 ("Routes between apps", "A process of another app, named and used") and section 14 ("Calling a service from C"), and the plan builds it after 0.1. Until then the build refuses the lines that ask for one where they are written, the table `[services]` and a class's keys `open_to_apps` and `open_to_host`, and no image that asks for one is loaded. Apps are no less apart for it: section 12, "Security", says what holds without a route.

## 3 Architecture

### One engine, three units of control

| Unit | Owns | Lifetime |
|---|---|---|
| Runtime | Ready ring, the last clock reading, the tables of kinds and devices, event queues, image registry | Host boot to shutdown |
| App | Image instance, grants, routes, process slots, fuel and resource accounts | Admission to completed teardown |
| Process | A private memory block (heap, frame stack, scratch), a mailbox, PC, wait state, one in-progress operation | Start or spawn to return or fault |

Only one thread mutates an engine. Interrupts and other cores post bounded records and set a stop flag. No SML/M code runs in interrupt context. All of an engine's state is in the arenas that the host gave it: the runtime keeps no static state, reads no clock and touches no device except through the port (section 14), so the engine is a function of its state and of what it takes in at defined points (section 11).

**Processes share nothing.** The engine can stop a process at any instruction boundary, when its fuel grant runs out or the host requests a stop. That is safe because no other process can observe its memory. Processes interact only through copied messages, and a process waits in exactly one way: `receive` on its own mailbox. Timers and device events arrive as messages. The app, not the process, holds the fuel account, so an app gets the same share of the engine whether it runs one process or fifty.

### Targets

The device targets of 0.1 are Arm Cortex-M cores, which run little-endian Thumb code, and the Xtensa cores of the ESP32-S3, on many boards: each board is a port with a target section of its own, which states the board's figures. No board is the reference for another. The Cortex-M55 (section 15), on Alif's boards and experimental in 0.1, the RP2040 (section 23) and the nRF54L15 (section 24) are the first. Device numbers come from any board, each labeled by its board and never compared with a simulator's; which figures are a board's own and which every target shares is the rule of section 16, "Own figures and shared figures". What needs a Cortex-M55, MVE and the figures of section 15, comes from an M55 board. FPU, MVE, TCM, caches and performance counters are optional and discovered from the board configuration. The bytecode ISA requires no board-specific feature: floating point runs on the FPU where the core has one and in the compiler's helper routines where it does not, with the same results (section 9).

The Espressif ESP32-S3, whose cores are Xtensa LX7, and the ESP32-P4, whose high-performance cores are RISC-V, are the targets beyond Arm [H10] [H11], the first in 0.1 and the second later. The language, the compiler, the instruction set, the image format and the portable runtime stay portable to them: what depends on a core, a board or an operating system sits behind the port interface of section 14 or in a target's own section, as section 15 does for the M55. The ESP32-P4's port and its board evidence are outside 0.1. The ESP32-S3's port is designed in section 33, under Zephyr, and is part of 0.1 on LilyGO's T-Deck (section 41). The RP2350, whose two cores are either Cortex-M33 or RISC-V, is designed in section 35, in both of its modes, by the RP2040's port, and is part of 0.1 on the Pico 2. The RP2040, two Cortex-M0+ cores implementing Armv6-M, is a supported port with its own section (section 23), and the portable runtime meets that architecture's limits: no unaligned access, no divide instruction, no exclusive access. The nRF54L15, one Cortex-M33 implementing Armv8-M Mainline with a single-precision FPU, is a supported port with its own section (section 24): the portable runtime builds for it unchanged, and `make board` runs on its board through the on-board debugger.

macOS, Linux and FreeBSD on 64-bit processors are targets of 0.1 as well, through the POSIX port (section 21). A host runs images of the same format under the same rules as a board, offers console streams, arguments, time and, after 0.1, files as devices of its own table (section 13), and makes no timing claim.

| Host | Role | Release |
|---|---|---|
| POSIX hosts: macOS on arm64 and x86-64, Linux on x86-64 and arm64, FreeBSD on amd64 | Running programs with `smlm` or embedded in a host program, in real time; differential tests, sanitizers, schedules and trace replay in logical time. No timing claims. | 0.1 for running programs with `smlm`; embedding and replay as promised uses later |
| 32-bit Linux | A test build: the same behavior with 32-bit pointers and sizes, as on the M55 | Tests only |
| Bare metal on QEMU `mps3-an547` | Architectural checks: integer execution, interrupt handoff, reset paths. No timing claims. [H2] | 0.1 |
| Bare metal on a Cortex-M55 board (the Alif DevKit with the E3 part, section 25; the E8 on the E8-AK board among others) | A supported port: `make board`, functional checks, and the M55's own timing, memory and energy measurements, MVE among them, labeled by board (section 15) | Experimental in 0.1; a promised target later |
| Bare metal on the RP2040 (Adafruit KB2040) | A supported port: `make board`, functional checks, and the Cortex-M0+'s own measurements, labeled RP2040 (section 23) | 0.1 on the Raspberry Pi Pico and Pico W, with the ready-made firmware of section 28; the KB2040 and the Feather RP2040 DVI are experimental |
| Bare metal on the RP2350 (Raspberry Pi Pico 2) | The RP2040's port on that chip, in both of its modes (section 35) | 0.1 on the Pico 2; the Interstate 75 W is experimental |
| Bare metal on the nRF54L15 (Nordic nRF54L15-PDK) | A supported port: `make board` through the on-board debugger, functional checks, and the Cortex-M33's own measurements, labeled nRF54L15 (section 24) | Development and test; a supported release target once functional and vetted (section 24). In 0.1 the board runs the Zephyr firmware, below |
| Zephyr on Nordic's chips, on the ESP32-S3 and on Alif's M55 boards | Same engine behind the port interface of section 14, in one engine thread, as a guest of the kernel (section 30). Functional parity with bare metal; its timings are reported beside the bare-metal ones. | 0.1, each with its ready-made firmware, on the nRF54L15-PDK, the nRF52840 Dongle (section 32), the BBC micro:bit V2 (section 36) and the ESP32-S3 on the T-Deck (sections 33, 41); on an M55 board later |
| FreeRTOS | Same engine behind the port interface of section 14. | Later |

### Startup and admission

At boot the host supplies an arena for each memory class it uses, a port and the selected part of its app catalog, in one call (sections 10 and 14). A route whose receiving app was not admitted is closed: its sends return `Closed`, as they would for a stopped app, so leaving an optional app out refuses nothing else. For each app the engine checks image bounds and compatibility, admits its code (section 9), compares its needs of devices and its quotas with policy and reserves every fixed allocation, including the processes that the manifest declares. Loading starts nothing. The reserved processes are activated when the host starts the engine (section 14). A refusal of a required app rolls the whole load back; a refusal of an optional app leaves that app out. In 0.1 every image is self-contained. Sharing byte-identical code and constants between images is a later size optimization.

### Trust model

Release 0.1 accepts images produced by the trusted compiler, checked by the verifier at build time, and linked into trusted firmware or authenticated by the platform. One more way exists, on hobby and development boards alone: the ready-made firmware of a board runs the image that lies in its app slot, and nobody signed that image (section 28). Unsigned means one thing here: whoever can reach the board's USB, or can write to its serial port, can replace its program, as they can already replace its whole firmware through the chip's loader or the board's debugger. (Of one board, a hobby watch without a cable that no release names, it means whoever is in radio range while a hand on its button has it in a load mode: section 40.) It does not mean trusted. The image is untrusted input as every image is, and the verifier at build, the loader's checks on the board, quotas and isolation hold for it unchanged, no more and no less than for a signed one. No build of a product gets the slot by default: the slot is the ready-made firmware's own part, which no other firmware links, and the link check refuses it anywhere else. A signature establishes provenance. It cannot fix a compiler bug. The VM, host C code, board support package and drivers are trusted. The runtime relies on two promises of the host it cannot check: the arenas are the engine's alone while it owns them, and the bytes of a loaded image stay readable and unchanged until the engine ends, in storage the host designates in the catalog; the loader accepts only storage so designated (sections 10 and 14). Separate process memory blocks contain ordinary exhaustion and language faults. A native memory error can cross all of them. Apps have no instruction for raw addresses, arbitrary C calls or self-modifying bytecode. Hostile downloads must not be admitted until the device-side typed verifier of section 18 exists and has been reviewed. On a POSIX host the same model holds: the host program authorizes each image, as firmware's catalog does, and for `smlm` that is the user who names the image file, as for any program they run; the verifier checks every image whole before it is loaded, which validates it and authorizes nothing; and a native memory error reaches whatever the user's account can (section 21). A grant of the store to an image, which the ready-made firmware gives every program, authorizes the values kept under the names that the image states and a bounded share of the board's snapshot and of its saves, and nothing else: no key, length or value of an image becomes an address of flash or a path of a file (section 42, "Security").

