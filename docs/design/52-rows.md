# 52 Rows: measurements that a board keeps and a computer fetches

## Decisions every reader needs

- **A table is a device with a name**, which a line of the project file's `[rows]` states with its columns. `Rows.add` hands it one row of whole numbers, and no call waits for the memory.
- **A page is written once**, whole: when sixteen rows of two numbers fill its 256 bytes, or when its oldest row has waited sixteen minutes. So a written page stays, and a cut of the supply costs the rows that wait in RAM: sixteen at the most, none older than sixteen minutes.
- **A start writes only into a unit that it has erased itself**, as the store does (section 42), so nothing need be known of what a cut, a clear or another system left.
- **Each unit says whose rows it holds**: its first page names the project, the table and the columns, so `smlm fetch` needs no program.
- **A full board stops, and only a person clears it.** Neither the firmware nor `smlm run` erases a page of rows.
- **The engine is a small log of our own**, over the store's three operations of the port. `smlm fetch` reads it through the board's loader [H20, `main.cpp`, 1061 to 1071], as `smlm forget` erases through it.

## Context and requirements

Two people. One logs temperature and humidity each minute for weeks with no computer near, then opens the data in a spreadsheet. The other takes fast readings of a motion for some seconds. Logging is the larger half of what hobbyists write to flash (`records:research/2027-01-01-how-others-keep-values-and-files.md@2de5595`, section 6).

Required:

- One command gives a file that a spreadsheet opens, from a board that holds any program or none.
- Unplugging is how logging ends, so its cost is small and plainly said.
- Rows of several starts stay in order, and a restart shows.
- What stands still is stated, and a program without a table spends no RAM and no time.

The owner chose the loss: sixteen rows to a page, so that a Pico holds four weeks of one row a minute and a cut may cost sixteen rows; a page for each row would hold two days. The shape is the micro:bit data logger's [Z1] [Z2]; appendix B treats it and the engines [Z3] to [Z6].

## Overview

### What a program writes

```toml
# logger.toml.  A DHT11 on a Raspberry Pi Pico: its VCC to 3V3, its data leg to GP17
# and its GND to GND.
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }

[rows]
readings = ["temperature", "humidity"]
```

```sml
(* Writes down the room's temperature and humidity each minute, with no computer
   near: whole degrees Celsius and whole percents, rounded down. *)

datatype message = Minute

(* One row, or one line that says why the sensor gave none. *)
fun note (climate, readings) =
  case Dht11.read climate of
    Ok {temperature, humidity} =>
      Rows.add (readings, [temperature div 1000, humidity div 1000])
  | Err error => Log.line (Dht11.explain error)

fun run (climate, readings, inbox) =
  case Process.receive inbox of
    Minute => (note (climate, readings); run (climate, readings, inbox))

fun main ({climate : Dht11.sensor, readings : Rows.table}, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 60, Minute)
  ; run (climate, readings, inbox) )
```

A table is a device (section 13) of the kind `Rows.table`, at the board's entry `ROWS`, which occupies no pad. Its line lists its columns, in the order of a row's numbers. A program has one table.

`Rows.add (table, row)` takes an `int list`, answers at once, and gives the row the time of the call. It is a function of the Basis over the kind's one operation, a fill (section 13): the program's own code walks the list, under fuel, into one row's room, which the driver lends. A count of numbers other than the columns' ends the process, with a fault that names both.

A failed reading leaves its minute without a row, and the timer keeps the minute. What surprises: a DHT11 answers what it measured before the call (section 37), so a row's numbers are a minute older than its time; and numbers in another order than the columns are not caught.

### What a person types

```
$ smlm fetch
The board restarts. Rows that it has not yet written, sixteen at the most, are lost.
logger-readings.csv: 38,400 rows of 3 starts.
The board's room for rows is 93 percent full. "smlm forget --rows" clears it.
$ head -3 logger-readings.csv
start,seconds,temperature,humidity
1,60.004,21,40
1,120.004,21,40
```

- **`smlm fetch`** writes a file for each project, table and list of columns that the board holds, into the current directory: `PROJECT-TABLE.csv`, or the first of `PROJECT-TABLE-2.csv` and so on that does not exist. A file appears whole or not at all, and none is replaced. The command checks that it can write there before it asks for the loader, and changes nothing in the board's flash.
- **`smlm forget --rows`** erases every program's rows and leaves kept values and the program; `--all` erases both (section 28).
- **`smlm run`** says how many more rows fit, and once that the board is full or that rows cannot be written.

**The file** is CSV in UTF-8 with one header line: `start`, `seconds`, then the columns. `start` counts the file's starts, by their place on the board. `seconds` is the time since that start, to the thousandth; how long the board was off between two is not known. There is no date: a board knows none, and 0.1 takes none from the computer.

### What each event costs a person

The guide and the Pico's page say this as plainly.

| Event | Cost |
|---|---|
| A cut, an unplugging, a reset, `smlm fetch`, `smlm run`, `smlm stop` | The rows that wait: sixteen at the most, none older than sixteen minutes. A log of less than sixteen rows and sixteen minutes leaves nothing |
| The start behind it | A new start in the file, and the room left in the last unit: 112 rows on average, 224 at the most. A start that writes no page costs nothing |
| A full board | Rows added are dropped until a person fetches and clears |
| An edit, a changed column, another program | Nothing: each unit names what it holds |
| `smlm forget --rows`, `--all` | All rows, of every program |

### Pages and units

The rows' **range** is whole erase units behind the store's (`spec/slot`), each of sixteen **pages** of 256 bytes. A page is **whole** if it passes its CRC-32 and every length lies within it (`spec/rows`).

- A unit's first page is its **head**: its start's number, the project's and the table's names, and the columns.
- The other fifteen are **rows pages**: sixteen rows at the most, each with its time, and the count of rows that the start added before them.

**The writer.** A start's pass over the range finds the last unit that holds a whole page. When the first page is due, the writer erases the unit behind that one and writes a head and the page. Later pages fill the unit; then it erases the next and writes a head of the same start. It erases only a unit in which the pass found no whole page, and writes only behind its own erase. The board is **full** when no unit is left.

A cut ends the start, and the next begins with its own erase: of the same unit where the cut left no whole page, of the next where it left one. Cuts in a row repeat these two cases.

**The memory that the promise needs.** Of the store's three rules rows need two: a cut changes nothing outside the page being written or the unit being erased, and leaves no whole page but the one being written. Whether a cut page reads alike at every start only decides which unit the next start takes. The store's cuts on a Pico (plan row V1.3c) are evidence for rows too.

**The reader** is one function, shared by the firmware's pass and `smlm fetch`. It judges each page and each unit by itself, by place:

- A unit's rows pages belong to its head. Without a whole head they are passed over and counted, never given another unit's columns.
- A head with another number than the unit before begins a new start in the file; nothing else rests on the number.
- A jump in the count of rows added shows rows missing inside a start.

### When a page is written

`add` copies the row into the **open page** in RAM. The page is **due** when it is full, or when its oldest row has waited sixteen minutes. The deadline holds a slower table's loss to sixteen minutes, where one row an hour would lose sixteen hours. Nothing is written at rest: that closes a page behind each slow row and leaves two days of room.

Rows share the store's port and its rule of one operation at a time (section 42, "Where the work runs, and what stands still"). The loop takes the store's operations and the rows' in turn, so neither waits for more than one. A row that finds no room in RAM, while a due page waits, is dropped, and the next page's count shows it.

### What stands still

On a Pico all that runs from flash stands still for an operation: 0.4 ms and at most 3 ms for a write, 45 ms and at most 400 ms for an erase [N7]. One row a minute has a write each sixteen minutes and an erase each four hours; a hundred a second have six writes a second and an erase each 2.4 seconds. A pause shows as a gap in `seconds`.

An operation stops beside a table what it stops beside a kept value, and the load refuses the same units (section 23). The clear's erases run in the loader: 8 seconds, 69 at the sheet's limit.

### Room and wear on a Pico

The range is 173 units: the 175 behind the store's, less the two of pico-sdk's Bluetooth storage at the flash's end [Z7].

| | Rows of two numbers |
|---|---|
| 173 units of 15 rows pages of 16 rows | 41,520 |
| One row a minute, no restart | 28.8 days |
| One row a minute, a restart each day | 26.7 days |
| One row an hour | 2,595, a page each: 108 days |
| A hundred rows a second | 6.9 minutes |

More columns leave fewer rows to a page. A unit is erased once by the start that fills it and once by a clear, of the 100,000 erases that the flash takes [N7]. How long a battery lasts is unknown: 0.1 has no low-power sleep (section 14, "Sleep").

### The engine

The other base was littlefs [N2], which carries files too. Its release 2.11.3 was measured over an emulated flash of a Pico's units and pages (`records:research/2027-01-01-littlefs-measured.md@069c4d3`):

| | A log of our own | littlefs |
|---|---|---|
| Erases for 10,000 rows | 42 | 10,603 with each row synced, since a sync copies the log's last block [N2, `lfs.c`, 2922 to 2958]; 349 with a sync for 32 rows, which a cut then costs |
| Longest call, at the sheet's limits | One operation: 400 ms | 1,254 ms; 445 ms with a sync for 32 rows |
| Code, Cortex-M0+ at `-O2` | 1 to 2 KB, estimated | 19,578 bytes |

littlefs lost nothing in more than a million cuts, and is the base once programs write files into a board's own flash, which no release promises yet. For rows alone it costs ten times the code and eight times the erases.

### Behind 0.1

A column with a decimal point; dates; `Rows.full`; several tables; the Pico W and the Pico 2, whose Bluetooth storage is a unit larger on revision A2 [Z7]; the T-Deck, behind a probe of its ROM loader's read; Nordic's boards; a POSIX host; the micro:bit.

## Invariants

| Invariant | Why it holds | What breaks it | Checked by |
|---|---|---|---|
| A page whose write ended is fetched, its rows in order, until a person clears it | A page is written once, into a unit that this start erased; the firmware erases only a unit in which its pass found no whole page | A row added to a written page; a start that goes on in the unit it found | `PagesStay`, `InOrder`, `WrittenOnce`; the cut test |
| No row gets columns that its own unit's head does not state, and none is fetched that no program added | Each unit is read alone, each page under its check | A head carried into the next unit; a row taken past a failed check | `OwnHead`, `NoForgedRow`; the fuzz target |
| Nothing outside the range is written or fetched | Operations name a unit and a page; one function of `smlm` builds each read | A range that shares a unit with the store's | `spec/slot`'s broken samples; the function's refusal |

## Failure

- **A failed operation ends writing until the board starts again**, as in the store; a write has succeeded only when its page reads back. **A start that could not read the whole range** writes nothing.
- **What a board can tell afterwards.** Full shows by place, and rows dropped inside a start by the next page's count. A start that ended early looks the same whether the supply was cut or the memory refused a write; so `smlm fetch` says when each start's last row was, never that a start is complete.
- **A clear that is cut short** leaves some rows, and is run again. **A fetch that is cut short** has written whole files or none, and is typed again.
- **Pages that are not whole, or of a layout that this release does not know,** are passed over and counted. A whole page of any layout keeps its unit from an erase.

## Interfaces

- **The kind** `Rows.table`, with one operation, the fill of one row, at the entry `ROWS`. The build writes the names into the request, and the load holds them to `spec/rows` again, since an image can state any.
- **The port's operations** are the store's: read the range, write a page, erase a unit.
- **`spec/rows`**: the two layouts, the names' grammar and the bounds. **`spec/slot`**: each chip's range, the loader's read, and the report's line for rows (section 28): the room left, full, rows dropped, writing ended.

## Refusals

| Where | What is refused |
|---|---|
| `smlmc build` | A line that is not a list of names; no column, or too many; a name outside the grammar, the table's and the project's too; a column `start` or `seconds`, or twice; a second table; a field without its line, or the reverse |
| The load | A table where there is no `ROWS`; names or columns outside `spec/rows`; a unit that its chip does not bind beside a table |
| `smlm fetch` | A board without the range; a directory that it cannot write; a loader that it cannot reach |

## Security

- **The range is untrusted input.** The reader does bounded work whatever the bytes, and a unit gives one head and fifteen pages of rows at the most, so the range bounds the files and their bytes.
- **One grammar holds every name**, at the build, the load and the fetch: letters, digits and `_` behind a letter. So no name begins a formula or chooses a path, and every other cell is a number that `smlm` prints. File names are compared without regard to case, and refused bytes pass the escaping funnel (section 28). A name is a claim: a second program that states the same names adds rows to the same file.
- **A grant of `ROWS` gives** rows until the board is full, with their pauses: one program can cost the next its room. It gives no reading, and no erase of a page. Anybody with the cable reads every row; one function of `smlm` builds each read, inside the range, since the Pico W's Bluetooth keys lie behind it.

## Verification

| What is shown | How | Seed that must fail |
|---|---|---|
| The order of operations | `spec/tla/Rows.tla` over the memory of `Store.tla`, the two rules assumed and a cut page unsettled: cuts in every operation and in a row, a cut clear, failures, a range of any bytes. The C on a host, cut inside and around each operation | A start that goes on in the unit it found; a page written twice; an erase of a unit that holds a page: each in the model, and planted in C |
| The reader takes any bytes | A fuzz target: pages that pass the check and are wrong inside, a torn last page, a unit without its head between two good ones | A length used unbounded; rows given the head of the unit before |
| When a page is written | In logical time: sixteen rows are one write; one row is one write sixteen minutes later; a store's erase meanwhile; a failed write; rows without room, counted | A deadline that each row starts anew; the store always first |
| The program | This section's, in the evaluator and compiled, with equal rows: a failed reading, a renamed column, three numbers for two columns | A head without the columns; a count not compared |
| The fetch | A recorded range of two programs, three starts and two lists of columns against its files, byte for byte; a name that is taken | A read outside the range; a file replaced |
| A board | Before the writer: pages that a test firmware wrote come back through the loader byte for byte. Then the hub's switch cuts through writes and erases, each start's fetch held against an account kept off the board; a day of rows, unplugged, fetched; a hundred a second, the gaps measured | A firmware that writes a page twice; one that drops each hundredth row |

## Costs

Each has a counting test.

| What | Cost |
|---|---|
| `Rows.add` | One copy of the row into the open page |
| A page | One write and its reading back; each fifteenth also an erase and a head |
| A start with a table, or a fetch | One pass over the range |
| A program without a table | No RAM, no pass, no operation |

## Alternatives considered

- **Rows written into the open page as they come.** An unplugging then costs nothing but in the instant of a write, when it can cost the same page. It needs a write of a part of a page, which pico-sdk's routine does not take; a check for each row; and a promise about a page that is written sixteen times and then cut, of which no sheet speaks.
- **A mark of a finished clear**, behind which a start erases one unit and trusts the rest. It spares fast rows their erases, and needs a unit for the mark, the loader's write of it, which pads and erases a whole unit, and a command before a board's first row.
- **A write when `smlm` asks for the loader**, for a board that kept its power. That request is served above the loop (section 28; tracker `rows_written_before_the_loader`).
- **One head for a start**: damaged later, it takes the columns of weeks. **One file with the columns of all**: many heads make a file far larger than the range.
- **Dates from the computer**: the report would have to name a start that a reset before the loader cannot repeat.

## Risks and open questions

The owner's:

1. **An unplugging always costs the rows that wait**, where the owner was told that a cut may cost a page (tracker `rows_unplugging_costs_the_waiting_rows`). Recommended: as designed, since the promise then rests on the store's rules alone.
2. **The file has no column `time` in 0.1** (tracker `rows_file_without_dates`). Recommended: none until a date has a source.

Open in the design:

- **Whether the Pico's memory keeps the two rules.** A breach in its cuts ends the board's offer of rows.
- **Fast rows pause for an erase each 2.4 seconds** (tracker `rows_erase_among_fast_rows`).
- **A supply that fails inside each start's first erase** wears one unit; **a sleep that restarts the program** reaches no page (tracker `rows_figures_unread`).
