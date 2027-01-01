# 52 Rows: measurements that a board keeps and a computer fetches

## Decisions every reader needs

- **A table is a device with a name**, which a line of the project file's table `[rows]` states with its columns. `Rows.add` hands it one row of whole numbers, and no call waits for the memory.
- **The rows are the board's, not the program's.** They stand in parts. A start that adds rows begins one, and each states its project, its table, its columns and its start. So `smlm fetch` reads them with no program, whichever one wrote them; a restart shows; and an edit, a changed column and another program only begin a new part.
- **A row carries the time since its start.** A date comes from a mark: one that the program writes from a clock, or one that the computer supplies at the fetch for a start that is still running.
- **A full board stops, and only the computer clears it.** The firmware never erases a row, so no row is lost without a person's word, wear needs no rule, and no erase falls among fast rows.
- **`smlm fetch` reads through the board's loader**, as `smlm forget` erases through it. The running firmware is asked for nothing new.
- **The engine is open** between a log of our own beside the store, over the same port, and files of littlefs. Everything above holds over either.

## Context and requirements

Two people. One logs temperature and humidity each minute for weeks with no computer near, unplugs the board, plugs it into the computer and opens the data in a spreadsheet. The other takes fast readings for some seconds, of a motion or a knob, and reads them later.

Logging is the larger half of what hobbyists write to flash (`records:research/2027-01-01-how-others-keep-values-and-files.md@2de5595`, section 6). `Log.line` (section 39) serves a board that stays attached, and the store (section 42) a few bytes that change seldom.

Required:

- One command gives a file that a spreadsheet opens, from a board that holds any program or none.
- Unplugging is how logging ends, so a row is in the memory a moment after it is added.
- Rows of several starts stay in order, a restart shows, and no row is lost without a person's word.
- What stands still while the memory works is stated, and a program without a table pays nothing.

### What other systems do

The micro:bit's data logger takes a value for each named column, adds the time since power on, stops when full, and shows on the board's drive as a page that saves CSV [Z1] [Z2]. Its shape is taken here. Espruino, CircuitPython and Arduino append text that the program formats, to flash or a card's file system [Z3] [Z6]. Zephyr's FCB [Z4] and FlashDB's time series [Z5] are engines for entries of bytes. Appendix B says of each why no code of it is used; littlefs stands in "The engine".

## Overview

### What a program writes

```toml
# climate.toml.  A DHT11 on a Raspberry Pi Pico: its VCC to 3V3, its data leg to GP17
# and its GND to GND.
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }

[rows]
readings = ["temperature", "humidity"]
```

```sml
(* Writes down the room's temperature and humidity each minute, with no computer near. *)
fun run (climate, readings) =
  ( Rows.add (readings, [Dht11.celsius climate, Dht11.percent climate])
  ; Process.sleep (Time.fromSeconds 60)
  ; run (climate, readings) )

fun main {climate : Dht11.sensor, readings : Rows.table} = run (climate, readings)
```

A table is a device (section 13) of the kind `Rows.table`, at the board's one entry `ROWS`, which occupies no pad. Its line is the list of its columns' names, in the order of a row's numbers. `Rows.add (table, row)` takes an `int list`, answers at once, and gives the row the time of the call. A row with another count of numbers than the line has columns ends the process, with a fault that names both counts: a mistake of the program, met at its first row.

A program has one table. Beyond the least slice stand three words: a line `{ columns = [...], thousandths = ["temperature"] }`, whose named columns the file shows divided by a thousand, as the sensor libraries count; `Rows.date` ("Time"); and `Rows.full table`, which answers whether rows are being dropped.

What surprises:

- A row is in the memory a quarter of a second after `add`, not when `add` returns.
- `smlm fetch` restarts the board.
- Numbers in another order than the line's columns are not caught.

### What a person types

```
$ smlm fetch
climate-readings.csv: 41,212 rows of 3 starts. The last start has dates.
The board's room for rows is 93 percent full. "smlm forget --rows" clears it.
$ head -3 climate-readings.csv
start,seconds,time,temperature,humidity
1,0.412,,21,40
1,60.431,,21,40
$ tail -1 climate-readings.csv
3,86400.377,2027-01-01 09:14:02,19,44
```

- **`smlm fetch`** writes one file for each project and table that the board holds, `PROJECT-TABLE.csv`, into the current directory, and says how many rows and starts each has and how full the board is. It changes nothing on the board. It never replaces a file: it names the one in its way and writes none.
- **`smlm forget --rows`** clears the rows of every program and leaves kept values and the program. `smlm forget --all` clears both (section 28).
- **`smlm run`** says how many more rows fit where the program has a table, and once that the board is full.

**The file** is CSV in UTF-8 with one header line: `start`, `seconds`, `time`, then the table's columns. `start` counts the starts that wrote rows since the last clear; `seconds` is the time since that start, to the thousandth; `time` is a date or empty. A table whose columns changed has one file with every column that any of its rows has, in the order in which they first appear, and an empty cell where a row has none.

**A program that runs meanwhile** is stopped as by `smlm run`, loses the rows that were not yet written, and starts again behind the fetch. With another program on the board, or none, the fetch is the same.

### Time

A board knows no date, and counts from zero after every start. So a row carries what the board does know: its start, from its part, and the time since that start.

A **mark** says that at one time since a start it was a certain date. `smlm fetch` dates each row of a start from the nearest mark before it, or the start's first. A start without a mark has an empty `time`. A mark has two sources:

- **The computer, at the fetch.** Before it asks for the loader, `smlm fetch` reads the firmware's report (section 28), which states the running start's count and how long it has run. That start's rows get dates from the computer's clock. So a board whose battery stays on while the cable goes in has dates, and one that was unplugged has none.
- **The program, from a clock.** `Rows.date (readings, Ds3231.time clock)` writes a mark among the rows. Its argument is the record that the clock's library answers, so a GPS or a phone serves as well.

A date is as its source has it: local time, with no zone.

### Full

Rows added to a full board are dropped and counted. `smlm run` says so, `smlm fetch` says that the room is full, and `Rows.full` answers true. The person fetches and clears. No line chooses otherwise.

### Parts

What a board keeps is **parts**, in the order in which they were written. A part is a header and the rows behind it. The header states the count of the start, the project's and the table's names, and the columns with what the line says of each. A row is its numbers and its time; a mark stands among the rows. `spec/rows` states the layout and the bounds.

A start's first row begins a part, and each part is read by what it states itself. That gives every line of this table:

| Event | Rows |
|---|---|
| A power cut, a reset, a fault, `smlm stop`, `smlm run` after any edit | Stay. The next row begins a part, and a start, in the same file |
| A column added, removed or renamed | Stay. The file has the columns of both |
| Another program | Stay. Its rows follow, for a file of their own; two projects of one name and one table's name share a file |
| A new firmware | Stay where the installer writes only what its file names. 0.1 promises nothing of rows across releases |
| `smlm forget --rows` or `--all` | Gone, for every program |

No program reads a row, its own or another's.

### When rows reach the memory, and what a cut costs

`add` copies the row to a queue in RAM. The queue is written once it has rested a quarter of a second, or holds a slot's worth of rows. Rows that find the queue full are dropped and counted. So one row a minute is written a quarter of a second after it is added, and a hundred a second in five writes a second.

After a power cut a start reads every row whose write had ended, in order. A cut can cost the rows not yet written and what the engine puts at stake in the write under way.

### The engine

Two engines can carry parts. The surface above is the same over both.

**A log of our own.** The rows' range is whole erase units of the board's flash beside the store's, divided into slots of 256 bytes as the store's are. Three rules make it:

- **Only the clear erases.** `smlm forget --rows` erases every unit through the loader and then writes a **clear's stamp** into the range's first slot. The writer writes only under a whole stamp, so every byte that it writes was erased by a command that ended, and a clear that was cut leaves no stamp. `smlm run` clears a range that has no stamp and no whole part before it loads a program that has a table.
- **Rows are appended in pieces.** A **piece** is the rows of one write under a check, and lies within one slot. It takes the next bytes that nothing wrote since the clear, whole words at a time, which the memories' sheets allow [N7, page 33; H88, 4.3.10.1]. A part's header is a piece.
- **A start never writes where a cut may have been.** It begins in the second slot behind the last one that reads as written, so no slot of an unfinished write is written again.

Parts are read in the order of their place, and the board is full when no slot is left. The promise rests on the store's three rules of the memory (section 42, "The memory that the promise needs"). They put the slot being written at stake: the pieces already in it, fifteen rows of two numbers at the most, with the row under way. On a flash whose write changes only the bytes that it names, the row under way is all, and each board's cuts show which.

A whole slot for each write, as the store writes, would cost 256 bytes a row, 10 MB in four weeks of one a minute, or a quarter of an hour of rows at a cut if rows waited to fill it. Pieces cost 16 bytes a row.

The store's one slot of some eighteen numbers is no limit here, since rows share nothing that a slot holds. They share the port, the loop's rule of one operation at a time, the memory's rules with the rig that cuts power, and the loader's way to clear.

**Files of littlefs.** The range is one file system [N2]. A part is a file, its header in front; a write appends and syncs.

The figures are a Pico's [N7], for one row of two numbers that must last. Those of littlefs are read from its release 2.11.3, with blocks of 4 KiB and writes of 256 bytes. None is measured.

| | A log of our own | Files of littlefs |
|---|---|---|
| Erases | None. One of each unit at a clear | One for each row: the first write behind a sync allocates and erases a block [N2, `lfs.c`, 2922 to 2937]. One more when the directory's pair of blocks is full of commits [N2, `DESIGN.md`, 403 to 420] |
| Bytes written | 16 | What the last block held, up to 4 KiB, copied into the new one [N2, `lfs.c`, 2953 to 2958], since a block that a commit names never changes [N2, `DESIGN.md`, 564 to 570]; then a commit to the pair [N2, `SPEC.md`, 36 to 99] |
| Longest pause in one call | One write: 3 ms | An erase, up to sixteen writes and a commit, all inside littlefs's own call: some 450 ms by the sheet's limits, and twice that where the pair is compacted |
| RAM | The queue, two slots' worth | Three caches of a write's size or more, and a map of free blocks |
| A cut | Written rows stay; the slot being written is at stake. By stated rules of the memory, in a model | The file is as its last sync that ended left it [N2, `DESIGN.md`, 46 to 49]. What that needs of a memory at a cut is not stated |
| Read with no program | One reader of parts, ours, which the firmware uses at a start and `smlm` at a fetch | littlefs's own code in `smlm`, over the range's bytes. Its conduct on bytes that anybody wrote is not stated |

At a hundred rows a second littlefs cannot sync five times a second: five erases take 225 ms of each second typically, and more than the second at the sheet's limit. It would sync when a block fills, and a cut then costs up to 4 KiB, some 340 rows.

**What decides** (tracker `rows_engine`): the measured erases, bytes, pause, code and RAM of a synced append over an emulated flash; whether a slow row may pause the program as an erase does, and a fast table lose three seconds at a cut; whether the loop can hand littlefs one operation at a time on a port without threads; a fuzz run of it over untrusted bytes; and whether writable files have a user soon.

### Where the work runs, and what stands still

Rows share the store's port and its rule that one operation is out at a time (section 42, "Where the work runs, and what stands still"); a save goes first. Each chip's section says of each kind of unit whether its work runs on through a write, or the load refuses it beside a table.

With a log of our own the firmware only writes. On a Pico everything that runs from flash stands still for a write, 0.4 ms and at most 3 ms [N7]: once a minute for the first person, five times a second for the second. A row has the time of its `add`, so a pause shows as a gap and never as a wrong time. The erases are the clear's, while no program runs: some 8 seconds for a Pico's range, and 69 at the sheet's limit.

### Room, wear and boards

With a log of our own a row of two numbers takes 16 bytes, and a unit 256 rows; fast rows share a piece's check, and 320 fit. A start costs at most three slots. The range is every unit behind the store's that nothing else holds (`spec/slot`).

| Board | Units | Rows | At one a minute | At a hundred a second | How `smlm` reads |
|---|---|---|---|---|---|
| Pico, Pico W | 173: 191 less the store's 16 and the two of pico-sdk's Bluetooth storage [Z7] | 44,272 | 4 weeks | 9 minutes | The chip's loader, through `picotool save` with a range [H20, `main.cpp`, 1061 to 1071]. The first board |
| Pico 2 | 684, with its store placed as the Pico's | 175,088 | 17 weeks | 36 minutes | The same. The second |
| T-Deck | Its row's choice, of 3,759 at the most (unverified) | | | | The ROM loader's slow read, which esptool states [H64, `esptool/targets/esp32.py`, 398 to 416] and no board of ours has shown. Behind a probe |
| nRF54L15 | 97 | 24,816 | 17 days | 5 minutes | A request of the load mode that reads, in `spec/slot`. Later |
| nRF52840 Dongle | 21 | 5,360 | 3 days | 1 minute | The same |
| micro:bit | None: its slot gave the store its units | | | | Not offered (tracker `rows_in_the_microbits_own_log`) |

A board without `ROWS` refuses a program that has a table at the load, and `smlm run` says that this board has no room for rows. On a POSIX host the port appends the file itself, with `time` from the host's clock, in the store's directory (section 21).

**Wear.** A unit is erased once for each clear. A Pico's flash takes 100,000 erases of a unit and is stated to keep data for 20 years [N7]; 100,000 clears are 8,400 years of one row a minute. With littlefs one row a minute is one erase a minute, which its allocator spreads over the free blocks [N2, `DESIGN.md`, 959 to 975]: some 33 years.

**Unknown:** how long a battery lasts. 0.1 has no low-power sleep (section 14, "Sleep"), and no board's draw is measured, so the battery and not the room may end a log. Also unread: the Pico 2's flash sheet, and what claims the T-Deck's flash (tracker `rows_figures_unread`).

## Invariants

| Invariant | Why it holds | What breaks it | Checked by |
|---|---|---|---|
| A row whose write ended is fetched, in the order of adding, until a clear | Parts are read by place, and the firmware has no erase | A writer that erases; a fetch that writes | `RowsStay`, `InOrder`; the cut test |
| No byte is written twice between clears, none that a cut write may have touched, and none without a whole stamp | The writer only goes forward, a start skips, and the stamp is written last | A start that goes on where the last row ends; an erase taken as done because it reads erased | `WrittenOnce`, `StampLast` |
| No row is fetched that no program added | Each piece is under a check, and a cut makes no whole one | A row taken past a failed check | `NoForgedRow`, the fuzz target |
| Rows change no byte outside their range, and `smlm fetch` reads none | Operations name a slot, no address; one function of `smlm` builds each read | A range that shares a unit with the store or the Bluetooth storage | `spec/slot`'s broken sample; the function's refusal |

## Failure

- **An operation that fails ends writing until the board starts again**, as in the store. Rows are dropped and counted, and `smlm run` says that rows could not be written.
- **A range without a whole stamp** takes no rows, and `smlm fetch` still gives the parts that read whole. Where it holds none, `smlm run` clears it; otherwise `smlm run` says to fetch and to clear.
- **A clear that is cut short** has removed the stamp first. Run again, it ends.
- **A fetch that is cut short** has written no file, and is typed again.
- **Bytes that are no part** are passed over, and `smlm fetch` says how many slots hold them.

## Interfaces

- **The kind** `Rows.table`, with the parameters of its line, at the entry `ROWS`. The build writes the project's name and the table's into the request.
- **The port's operations** are the store's read and write, the write taking a part of a slot. Under littlefs they are its block device's.
- **`spec/rows`**: the stamp, a part's header, the pieces, the names' alphabet and the bounds. **`spec/slot`**: each chip's range, the loader's read, and the report's line for rows (section 28): the state, the room left, the running start's count and time, and the rows dropped.

## Refusals

| Where | What is refused |
|---|---|
| `smlmc build` | A line that is not a list of names; no column, or more than the bound; a name that is not letters, digits and `_` behind a letter, is too long, stands twice, or is `start`, `seconds` or `time`; a second table; a field without its line, or a line without its field |
| The load | A table where there is no `ROWS`; a unit that its chip does not bind beside a table |
| `smlm fetch` | A board without the range; a file in its way; a board whose loader it cannot reach |

## Security

- **The range is untrusted input** to the firmware and to `smlm`. The reader does bounded work whatever the bytes. A name is held to the build's alphabet and length before it becomes a file's name or a header's cell, and every other cell is a number that `smlm` prints, so no bytes of the board choose a path or begin a formula.
- **One function builds each read**, with a range inside the rows', as one builds each erase. The Pico W's Bluetooth keys lie behind the range.
- **A grant of `ROWS` gives** appends until the board is full, with their pauses: one program can cost the next its room, which a person clears. It gives no reading and no erase. Anybody with the cable reads every row, so rows are no place for a secret.

## Verification

| What is shown | How | Seed that must fail |
|---|---|---|
| The order of operations, with a log of our own | `spec/tla/Rows.tla` over the store's memory: cuts in every write and in a row, a cut clear, failures, two programs | A start that does not skip; a stamp written first; a write with no stamp |
| The C keeps the order | On a host over a memory of bits: scripts of rows, starts, programs and clears, cut before, inside and behind each operation | The model's faults, planted in C |
| The reader takes any bytes | A fuzz target, with pieces that pass the check and are wrong inside | A length used unbounded; a name passed unchecked |
| What survives | In the evaluator and compiled, over one memory: an edit, a column renamed and back, two programs | A header without the columns |
| When rows reach the memory, and full | In logical time: one row is one write a quarter of a second later; a full queue and a full range count their drops | Rest removed; the range's end not compared |
| The fetch, with its dates | A recorded range of two programs and three starts, one with a mark, against its expected files, byte for byte, with and without the report's time; a file in the way | A mark applied to another start; a read outside the range |
| A board | Cuts by the hub's switch through writes, held against an account kept off the board; a day of rows, unplugged, fetched; a hundred rows a second with the gaps measured | A firmware that drops each hundredth row |

## Costs

| What | Cost |
|---|---|
| `Rows.add` | One copy of the row into the queue. The list is the program's allocation |
| A write | One operation for all that waits |
| A start with a table | One pass over the range |
| A fetch | One read of the range, and a restart of the board |
| A program without a table | Nothing. The firmware has the code and the range, and RAM only where a table is bound |

Each row has a counting test.

## Alternatives considered

- **A row as a record**, `{temperature = t, humidity = h}`, checked by name when built. It needs a kind whose devices differ by a type, which section 13 does not have (tracker `rows_as_records`).
- **Each column a device.** Names are checked with what exists, but every column is passed through the program.
- **Lines of text**, as Espruino and Arduino write. The program formats and allocates each row, and a start, a time and a header are its own to invent.
- **The oldest rows dropped when full**, as FCB offers. The firmware would erase while it logs: a pause of 45 to 400 ms among fast rows [N7], an allowance against wear, and rows gone with nobody's word.
- **A unit erased by each start**, as the store does. It costs each start a unit and an erase; the stamp and the skip give the same with neither.
- **A fetch served by the running firmware**, which would read commands from the computer: section 28 keeps it from that.
- **A drive**, as CircuitPython's: a USB drive in the firmware, and a memory that two sides write.
- **Rows cleared at a load**: an edit would cost a week's log.

## Risks and open questions

The owner's, each in the tracker with its options:

1. **Whether rows are part of 0.1** (tracker `rows_in_the_first_release`). The least slice is a Pico alone, with a log of our own: a list of columns, `Rows.add`, `smlm fetch` with the computer's dates, and `smlm forget --rows` (plan rows Q1.0 to Q1.9). Recommended: that slice, behind the store's rows.
2. **The engine** (tracker `rows_engine`). Recommended: a log of our own, also where littlefs comes for files, unless the measurement shows a synced append without an erase.
3. **The words** of the program, the commands and the file (tracker `rows_surface_words`). Recommended as designed.
4. **A full board stops, with no other choice** (tracker `rows_when_full`). Recommended.

Open in the design:

- **Whether each memory takes a write beside written bytes of a slot and keeps the store's rules through it.** Each board's cuts decide.
- **A sleep that restarts the program** at each waking would spend three slots for each row.
- **The figures unread** (tracker `rows_figures_unread`).
