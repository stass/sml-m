# 42 The store: values kept without power

## Decisions every reader needs

- **A kept value is a device that keeps a few bytes, as a characteristic is** (section 31): the kind `Store.record`, a line of the project file for each record, and `Store.read` and `Store.write` in the Basis, for a few small values that change seldom, as a lamp's color.
- **A program reads and writes RAM.** Flash is read once, when its devices are bound; `Store.write` states a value and returns, and the store saves between two runs of the engine.
- **The range holds two places, and a place holds one snapshot**: every record of one program, its owner and a number, under one check. A save erases the place that is not current and writes a snapshot there; a start takes the newer of the whole ones.
- **The promise names its memory.** A power cut leaves the old values or the new ones, through any number of cuts, where a cut changes only the place under the operation and what it leaves reads the same from then on. Where the second fails, the worst is values that read as never kept.
- **One number bounds the wear, the pace**: a save costs one erase and begins no sooner than a pace after the start and after the save before. **What stands still meanwhile is a figure of each chip**, stated with what its data sheet gives and what its board must measure.
- **One program has the range**, by the digest of its image, and **a program that keeps nothing pays nothing.**

## Context and requirements

Section 37's lamp over Bluetooth loses its color with the power (tracker `settings_library_needs_flash_store`), and the catalog counts 330 Arduino libraries for settings kept without power (records:research/2026-12-26-catalog-of-boards-and-parts@98ff62a). Nothing is built: the Basis has no `Store`, and no firmware of a board erases or writes flash while an engine lives (sections 23 and 30).

**Required**, each with what its lack gives: a power cut at any instant leaves the old values or the new ones, and saved values stay (a lamp in a color nobody chose); no program reads what another kept (a motor's limit read out of a color's bytes); what an operation on the memory stops, and for how long, is stated for each chip and measured (a connection that drops when a program keeps something); and the wear that a program can cause has a stated bound (a loop that uses the flash up unseen).

**Left out**: a value longer than the bound, a store that two apps share, encryption, a value carried from one version of a program to the next, a way for a program to learn that a save has ended, and section 37's library `settings`, which waits.

## Overview

### What a program writes

The lamp of section 31 gains two lines in its project file and has its color again after a power cut, with no phone near:

```toml
[store]
saved = { bytes = 3 }
```

```sml
datatype message = Changed

fun shine (strip, color, saved, inbox) =
  case Process.receive inbox of
    Changed =>
      let val value = Bluetooth.read color
      in ( case value of
             <<c:u24>> => ( Strip.fill (strip, c)
                          ; ignore (Store.write (saved, value)) )
           | _ => () )       (* no color: nothing shown, nothing kept *)
       ; shine (strip, color, saved, inbox)
      end

fun main ({strip : ColorLed.strip, color : Bluetooth.characteristic,
           saved : Store.record}, inbox) =
  ( case Store.read saved of
      <<c:u24>> => Strip.fill (strip, c)
    | _ => ()                (* nothing kept yet: stay dark *)
  ; Process.watch (color, inbox, Changed)
  ; shine (strip, color, saved, inbox) )
```

What surprises:

- A watch sends its first message when it is set, and the characteristic holds no bytes until a phone writes (section 31). So the program keeps a value only where it is a color, or the empty value would take the color's place at the first start with no phone.
- `write` returns before the value is on flash. It is there one save later, which may wait for the pace; power lost before then leaves the color kept before.
- Another program starts with nothing kept, and so does this one after an edit, which makes another image.
- A process that restarts reads what it wrote last, a board that starts what was saved. A value of no bytes reads as one never kept.

### A record

A record's **state** is its value, of no bytes or up to as many as its line states. It lies in the record's place (section 13, "A place's storage") and, when the record is bound, is what the current snapshot holds for it.

| Operation | Answers |
|---|---|
| `Store.read r` | `bytes`: a copy of the value. No bytes where nothing was kept |
| `Store.write (r, value)` | `Ok ()`: the value is `value`, whole, for every later `read`; it is not yet on flash. `Err Store.TooLong` for more bytes than the line states: nothing has changed |

Both have the form of a characteristic's. A `write` takes effect whole: it fills room of its own, which the step that closes the fill makes the value (section 13, "Scoped resources"), so a save never sees a part of one, and a fault inside a `write` leaves the value before.

A record is a line of the table `[store]`, whose key is a field of an entry's record, as in `[devices]`, and travels as a need at the board's entry `STORE`. The kind names the record's name as its identity (section 13, "The board's side"), so a second binding of one name is refused at the load and a value has one holder. `spec/store` bounds the records of one app and the bytes of their values together: a snapshot is small and of one size.

### Two snapshots

The store's range is two **places**, each an erase unit, where `spec/slot` states for each chip. A **snapshot** is the values of every record of one program with their names, the owner and a number, under one check. A place is **whole** if its bytes pass the check.

**The reader.** At a start the store reads both places, once. The **current** snapshot is the whole one, or of two the newer: the number counts round in three, so one of two follows the other. Its owner reads its values, and any other program reads none. The reader judges any bytes at all; two whole snapshots with one number are what no store wrote, and it takes the first.

**The writer.** A **save** is two operations: the erase of the place that is not current, then the write there of a snapshot of what the records hold when the write begins, with the number that follows the current one's. Where the memory has no erase, the erase is a write of the erased value. Nothing else is ever erased or written, and a start writes nothing.

**Why a cut leaves the old or the new.** A save touches only the place that is not current. A cut in its erase leaves the current snapshot current. A cut in its write leaves the new snapshot whole, and then current, or not whole, and then the old one is. The next save erases that place again before it writes, whatever a cut left there, so the current place is first erased when a newer snapshot has read whole. This holds for any number of cuts in a row and for a program loaded in place of another between them. Each write follows the erase of its place, so no word is written twice between two erases.

**The check is two.** A count of the snapshot's zero bits refuses whatever a cut can leave, where a cut works one way: the bits it was changing read as erased where the snapshot has zeros, so the bytes have fewer zeros while their count can only read greater, and the two agree for the whole snapshot alone: arithmetic, not odds. A CRC-32 stands against any other damage.

### The memory that the promise needs

| Assumed of the memory | It carries | Where it does not hold |
|---|---|---|
| **Confined.** A cut changes nothing outside the place being erased or written, and an operation that completed reads the same from then on | Everything | Nothing is promised |
| **Settled.** What a cut left reads the same at every later start | The old values or the new ones, and saved values stay, through any cuts | After a cut in a write, starts read the old values or the new, in any order, until a save has ended; if the next save is stopped before its end, no whole snapshot may be left, and the records read as never kept. What a start reads is always one whole snapshot that a save was writing, read by its own program, or nothing |
| **One way.** A cut erase leaves each bit as it was or erased, a cut write as it was or written | That no cut passes the check | The CRC-32's odds, in the place that is not current. The nRF52 parts call the bits of a page whose erase was cut undefined [H87, 4.3.8; H88, 4.3.7] |

Section 28 assumes the first and the third and lets a cut bit read either way at each start; whether any part here leaves such a bit is not established. The store assumes more because no number of places holds without it: no reader tells a settled snapshot from one that only read whole, and some place must be erased on the strength of one.

### The pace

The store begins a save when a record's value differs from the current snapshot's and one **pace**, a named bound of `spec/store` for each chip, has passed since its start and since the save before it began. A value stated when nothing was saved for a pace is on flash as fast as the memory takes a save, and the last of many within a pace. Stating the kept value costs nothing. A power cut, or the engine's end on a board, loses what was stated and not yet saved, and nothing else.

### Whose values, and what a load does

The owner is a string of bytes that the host states with the board's entry `STORE`: the ready-made firmware states the digest in the slot's header (section 28), a product what its maker chooses. No writer of the slot knows of the store, and no tool erases it.

| Event | Kept values |
|---|---|
| A power cut, a reset, a fault, `smlm stop`, `smlm run` of the same image | Stay |
| `smlm run` of another image, which this one is after an edit | The new program reads none. The old values stand until its first save, and the old image, loaded again before that, reads them |
| An installation of firmware | Stay where the installer leaves the range alone; gone where it erases the whole flash, as the micro:bit's does (section 36) |

### Where the work runs, and what stops

The store is a unit of section 13, and its work is native work between two runs: in the host's loop (section 14) the store names its next operation, the port performs it, and the store is told how it ended. No operation falls into a run, and a program's `write` is a copy. The store holds a copy of the current snapshot in the firmware's memory, which tells what is owed, and reads its records' places at the write. A port's three functions, read, write and erase, name a place and an offset, never an address. Where a chip divides an erase, the engine runs between the parts.

| Chip | Known | What stops, and what the board's row measures |
|---|---|---|
| RP2040, RP2350 | Flash cannot be read while it is erased or written, so the routine runs from SRAM [H18, `src/rp2_common/hardware_flash/include/hardware/flash.h`, lines 15 to 31]. No sheet of a fitted part is pinned; unverified, the W25Q64JV's gives 400 ms as the longest erase of a unit and 3 ms for a page | All that lies in flash: the image, the firmware's pass, the vector table and the handlers (tracker `rp2040_flash_write_xip`). With interrupts masked, USB, the alarm and a bus's limit of 50 ms (section 23) wait as long. Measured: the pause as the engine, USB, a bus, a strip and the panel of section 35 see it |
| nRF52840, nRF52833 | An erase of a page takes up to 85 ms and 87.5 ms, a word 41 µs and 42.5 µs; the processor is halted where it runs from flash; a word takes two writes between erases and a page 10,000 erases [H88, 4.3.10.1; H87, 4.3.11.1]. Zephyr divides an erase into parts of 3 ms where told to [N1, `drivers/flash/Kconfig.nrf`, lines 55 to 74] | The processor, for each part. An undivided erase lasts thirty of the micro:bit's rows of 3 ms (section 36): there it is divided, or `grid` and a record are not bound together. Measured: a row's time through a save, and a connection through a hundred |
| nRF54L15 | No erase. A word of 32 bits takes 65 µs, with no longest time given; a wordline of 128 bits is written whole with its error-correcting code and takes 10,000 writes [H26, 4.2.6.2 and 11.16.1] | The time of two writes of a snapshot. What a cut leaves of a wordline and its code is not known: measured by cuts on the board |

**The radio.** Zephyr's flash driver can place each operation between the radio's events. The ready-made configurations of the three Nordic boards leave that out (`CONFIG_SOC_FLASH_NRF_RADIO_SYNC_NONE`), since their one writer runs with the controller closed; a firmware with a store turns it on. The call then waits in the engine's thread for its turn, under a limit made for an erase of every page [N1, `Kconfig.nrf`, lines 78 to 86]: 16 seconds and more on the nRF54L15 [`soc/nordic/nrf54l/soc.h`, lines 16 and 17], against a watchdog of 8. So a board's row qualifies a whole save, with a connection's traffic, a request to load and the watchdog's feeding together.

## Three contracts to settle before any board

| Contract | The contradiction | The row that settles it |
|---|---|---|
| The slot's loan (section 14, "Who owns the memory") | The host establishes that nothing makes an image's bytes unreadable while they are lent. On the RP2040 and the RP2350 an operation on flash does, even between two runs | Plan V1.2: section 14 states what a host holds while an image is unreadable between two runs: no call of the engine, no handler or constant in flash, the other core stopped, the cache restored |
| The POSIX host (sections 14 and 21) | A system call that can wait runs on a port thread, never on the engine's; `smlm` ends in order with accepted work carried out; a file for each owner would keep one program's values beside another's, as no board does | Plan V1.0d: the range is one file with the two places, a save is accepted work of a port thread, and the end in order waits for it |
| Gate G8b (plan 4) | Its store contract had revisions, `Committed`, three outcomes and several writers. Here a value has one holder and one program the range; a product that must tell a lost calibration from a factory default binds the kind to a manager of its own | The gate leaves the store out, since it follows 0.1; this section's own review settles it, before V1.0 |

## Invariants

| Invariant | Why it holds | What breaks it | How it is checked |
|---|---|---|---|
| A start reads the snapshot whose write ended last, or one whose write was cut since | The writer touches only the other place, the reader takes the newer whole one, and the memory is settled | A snapshot written in place; the first whole place taken; an unsettled memory | `OldOrNew` and `KeptStays` of `Store.tla`; the cut test |
| A place passes its check whole or not at all, and is written only behind its erase | One check over owner, number and values, with the count; a save's two operations | A check over a part; an erase left out where the place reads erased | `WholeOrNothing`, `ErasedBeforeWritten`; the fixture |
| No program reads what another kept | The owner stands under the check and is compared | The owner not compared | `NoForeign`; a host case with two images |
| The store changes no byte lent to an engine | Its functions name a place and an offset, and `spec/slot` refuses a range that shares a byte with the slot or the firmware | A port function that takes an address | The spec's broken sample; a build check admits flash routines in the store's port file alone |

## Failure

| What happens | What follows |
|---|---|
| An erase or a write fails, or what was written does not read back | The save is given up; the next, a pace later, erases the same place and writes again. The current snapshot stands. A worn memory is reported nowhere (tracker `store_worn_memory_unreported`) |
| The current place is damaged later | The other place's snapshot is current where it is whole: the values of the save before. The store does not tell lost values from values never kept |

## Interfaces

- **The kind** `Store.record`: `read` a take, `write` a fill; the parameters `name`, its identity, and `bytes`; one end policy, which keeps.
- **`spec/store`**: the snapshot's layout and format number, the bounds, and each chip's pace. **`spec/slot`** gains the store's place on each chip.
- **The portable store**: a function from the bytes of two places to the current snapshot, and a step that, given the time and how the last operation ended, names the next operation and the time of the one after. Neither has an effect, so a host test drives both over a memory of bits.

## Refusals

| Where | What is refused | The diagnostic says |
|---|---|---|
| `smlmc build` | A line of `[store]` without `bytes`, with a key the kind lacks or with zero bytes; more records, or more bytes together, than `spec/store` admits; a field of the type `Store.record` with no line, or a line with no field | The key, the bound with the count, or section 13's refusal with the line to add |
| The load | A record on a board with no entry `STORE`, one that policy does not let the app name, or a second binding of one name | Section 13's refusals, with the app named; nothing has run |

A run refuses only a `Store.write` that is too long. No operation refuses because of the memory: a store that cannot save answers from RAM.

## Security

- **The range is untrusted input**: an earlier firmware, another system or a cut wrote it, and on a host whoever can write the file. One function reads it, with checked arithmetic and a fuzz target, and its worst outcome is no values. The check authenticates nothing: whoever can write the flash can write any value, as any program.
- **A program can make the firmware spend** one save for each pace, with the pauses of its chip's row; on a firmware with several apps that is what one app costs the others.
- **A program reads** what its own image kept: the owner is compared whole, and the ready-made firmware's is a SHA-256 digest. Values lie in flash in the clear until another program has saved twice; a product with a secret binds the kind to a manager that encrypts.

## Verification

| What is shown | How | Seed that must fail |
|---|---|---|
| The order of the operations | `spec/tla/Store.tla`: two places, two programs, two records; cuts in any operation and in a row, resets and loads between. Settled: `OldOrNew`, `KeptStays`, `NoForeign`, `WholeOrNothing`, `ErasedBeforeWritten`. Unsettled: the last three through any cuts, `OldOrNew` through one | `Store_broken_part_checked`, `_in_place`, `_no_erase`, `_first_found`, `_owner_unread`, each failing its one property; `Store_broken_memory_flips` and `_loses`, for what the settled memory carries |
| The check | The count refuses every one-way remainder of a small snapshot, exhaustively, and a committed fixture: bytes that a cut may leave and that the CRC-32 passes | The count's comparison removed: the fixture reads as a snapshot |
| The C code keeps the order | The cut test on a host, over a memory of bits: every script of writes, saves, starts and loads up to a bound; a cut before, inside and behind every operation, up to three in a row, each cut bit old or new | The model's five faults, planted in the C code |
| The reader takes any bytes | A fuzz target, in the gate and long in the soak | A length used unbounded: the sanitizer reports it |
| The pace and the counts | In logical time, a different value at every turn for a simulated day: saves against the day over the pace; one value in a loop: no operation behind the first save. A start reads each place once, a save is two operations, and a program without a record causes none | The comparison against the start removed; that of values; a read at the firmware's start |
| The surface, and what a load does | The lamp over the kind's fake with a color kept and no phone, started twice: the color both times. Each refusal, in the evaluator and compiled (section 18). On a host, the ready-made firmware's start over a slot and a store: each row of the table | The `write` moved outside the match: the second start is dark. A `TooLong` that stores the first bytes. An owner taken from a constant |
| On a board, at its chip's row | Power cut by the hub's switch at random instants through a thousand saves, the range read several times at each start: old or new, and the same each time; the pauses of the chip's row; the image's digest afterward | The host's seeds: the code is the same |

## Costs

| What | Cost | Least it could be |
|---|---|---|
| A record | Twice its line's bytes in its place, the value and the fill's room, and its part of the store's copy of the current snapshot | The value once, with flash read at each comparison |
| `Store.read`, `Store.write` | One copy each, the first with the allocation of its bytes; no operation on the memory | The same |
| A start; a save | One read of each place; one erase and one write of a snapshot, however few bytes changed, and two writes on the memory without an erase | The same; one write of the bytes that changed, which is a log's |

**The wear.** Saves that end take the two places in turn, and a save that was cut leaves its place to the next, so the saves of a span of power, at most one for each pace, may all fall on one place. With a pace `p` and places good for `e` erases, a program that changes a value at every pace without end wears the range out in `2 * e * p` of power, and no sooner than `e * p`. At 4 seconds, as an illustration: 9 days and 4.6 on a memory good for 100,000 erases, and 22 hours and 11 on one good for 10,000, which the three Nordic parts state; half of that on the nRF54L15, whose erase is a write. So the pace gathers a slider's values and does not make a loop harmless. A lamp whose color changes ten times a day makes 20,000 saves in five and a half years. `spec/store` takes each pace from pinned figures.

## Alternatives considered

- **A log of cells appended to a unit**, with a hundredth of the wear. Rejected: with cuts in a row a header comes back over a unit that lost its values, a number is used again across two owners, and a found header must be written again without bound, which no memory here allows. Mending it costs more than a few values that change seldom are worth.
- **Zephyr's NVS or ZMS, littlefs, or the ESP-IDF's NVS, as source** [N1] [N2] [N3]. The licenses fit. Each collects and erases inside the caller's write, and none states what it keeps on a memory that reads two ways after a cut. littlefs's pair of blocks told apart by a revision is the two places.
- **One sector written in place**, as CircuitPython's `nvm` and the Arduino core's EEPROM on the RP2040 [N4] [N5]: a cut between the erase and the write loses every value.
- **No erase before the write on the nRF54L15**: half the wear, but a cut then leaves bits of two snapshots, and the count proves nothing (tracker `store_figures_unread`).
- **`Store.kept`, or a write that completes on flash**: no reader tells a settled snapshot from one that only read whole, so the answer would promise more than the memory does.
- **Values that belong to a name** and outlive an edit, as in every system read here, where a sketch reads what another left: not before a case asks (tracker `store_values_across_an_edit`).

## Risks and open questions

The owner's two:

1. **The words** (tracker `store_surface_words`): the table `[store]` with `bytes`, and `Store.read` and `Store.write` in the form of a characteristic's. Recommended: as written here.
2. **What the second review left open** (tracker `store_promise_before_code`): what is promised on a memory that does not read settled after a cut, a write whose confirmation fails, and how a careless loop is kept from wearing the memory out. Settled here before the first row is built. The whole store follows 0.1 (section 20).

Open in the design:

- **What a cut leaves on each part** is not known, settled or not, one way or not, and no sheet of the RP boards' flash is pinned (tracker `store_figures_unread`). Each board's row measures it, and a part that is not settled gets the weaker promise in its chip's section.
- **A pace short enough for a lamp lets a loop wear the range out in hours** on the Nordic memories. A pace that lengthens while saves follow one another would hold a loop to a year; it waits for the figures (the same tracker).
