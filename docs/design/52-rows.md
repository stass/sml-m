# 52 Rows: measurements that a board keeps and a computer fetches

## Decisions every reader needs

- **A table is a device with a name**, which a line of the project file's `[rows]` states with its columns. `Rows.add` hands it a row of whole numbers, and no call waits for the memory.
- **A page is written once**, whole: when it is full with sixteen rows or fewer wide ones, when it holds more rows than its start added before it, or when a row has waited sixteen minutes. So a written page stays, and a cut costs the rows that wait in RAM: sixteen at the most, and about half of a start's first rows.
- **A start writes only into a unit that it has erased itself**, behind every page that it found, as the store does (section 42), and a clear erases from the range's end. So rows stand in the order of their adding, whatever a cut left, and behind a clear that was cut too; two such clears can mix them until one ends.
- **Each unit says whose rows it holds**: its first page names the project, the table and the columns, so `smlm fetch` needs no program.
- **A full board stops, and only a person clears it**: neither the firmware nor `smlm run` erases a page of rows.
- **The engine is a small log of our own**, over the store's three operations of the port; `smlm` reads and erases it through the board's loader [H20, `main.cpp`, 1061 to 1071].

## Context and requirements

One person logs temperature and humidity each minute for weeks with no computer near; another takes fast readings of a motion for some seconds. Logging is the larger half of what hobbyists write to flash (`records:research/2027-01-01-how-others-keep-values-and-files.md@2de5595`, section 6).

Required:

- One command gives a file that a spreadsheet opens, from a board that holds any program or none.
- Unplugging ends logging: its cost is small and plainly said, and a logger tried for ten minutes leaves rows.
- Rows of several starts stay in order, but for what two clears leave that were both cut, and a restart shows.
- A program without a table spends no RAM and no time.

The owner chose sixteen rows to a page: a Pico then holds four weeks of one row a minute, where a page for each row holds two days. The shape is the micro:bit data logger's [Z1] [Z2] (appendix B, with the engines [Z3] to [Z6]).

## Overview

### What a program writes

```toml
# logger.toml.  A DHT11 on a Pico: its VCC to 3V3, its data leg to GP17, its GND to GND.
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }

[rows]
readings = ["temperature", "humidity"]
```

```sml
(* Writes down the room's temperature and humidity each minute: whole degrees
   Celsius and whole percents, rounded down. *)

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

`Rows.add (table, row)` takes an `int list` and answers at once. It is a function of the Basis over the kind's one operation, a fill (section 13): the program's own code walks the list, under fuel, into room for one row that the table keeps apart from its pages, so no fill holds a page or is declined for want of one. At the fill's close the driver takes the row, gives it that time, and judges its count, whoever wrote the image: another count than the columns' is one that the driver does not take, and ends the process with the fault `Bounds` at the program's line of the `Rows.add` (section 13, "Scoped resources"). A fill left open adds nothing.

A DHT11 answers what it measured before the call (section 37), so a row's numbers are a minute or more older than its time; numbers in another order than the columns are not caught.

### What a person types

```
$ smlm fetch
The board restarts. Rows that it has not yet written, sixteen at the most, are lost.
logger-readings.csv: 38,400 rows of 3 starts.
The board's room for rows is 93 percent full. "smlm forget --rows" clears it.
$ head -3 logger-readings.csv
start,seconds,temperature,humidity
1,60.027,21,40
1,120.027,21,40
```

- **`smlm fetch`** reads the whole range, then writes a file for each project, table and list of columns in it, into the current directory: `PROJECT-TABLE.csv`, or the first of `PROJECT-TABLE-2.csv` and so on that does not exist. A file appears whole or not at all. The command checks that it can write there before it asks for the loader, and changes no flash.
- **`smlm forget --rows`** erases every program's rows and leaves kept values and the program; `--all` erases both (section 28).
- **`smlm run`** says how many more rows fit, and once that the board is full or that rows cannot be written.

**The file** is CSV in UTF-8 with one header line: `start`, `seconds`, then the columns. `start` counts the file's starts in their order on the board; `seconds` is the time since that start, to the thousandth. A board knows no date, and 0.1 takes none from the computer.

### What each event costs a person

- **A cut, an unplugging, a reset, `smlm fetch`, `smlm run`, `smlm stop`**: the rows that wait. At one row a minute, an unplugging after 2, 10 and 60 minutes keeps 1, 7 and 47 rows.
- **The start behind it**: the room left in the last unit, 112 rows on average and 224 at the most, and three pages for its small first ones, 48 rows.

### Pages and units

The rows' **range** is whole erase units behind the store's (`spec/slot`), each of sixteen **pages** of 256 bytes. A page is **whole** if it passes its CRC-32. A whole page is a head or a rows page if it says so by its layout's number and keeps the bounds of one (`spec/rows`); any other is passed over.

- A unit's first page is its **head**: the start's **number**, the place of its first unit, the project's and the table's names, and the columns.
- The other fifteen are **rows pages**: sixteen rows at the most, each with its time, and the count of rows that the start added before them.

**The writer.** A start's pass over the range finds the last unit that holds a whole page. Rows that are added before the pass has ended wait for it, and are dropped where it finds the range full. When the first page is due, the writer erases the unit behind that one and writes a head and the page. Later pages fill the unit; then it erases the next and writes a head with the same number. It erases only a unit in which the pass found no whole page, and writes only behind its own erase. The board is **full** when no unit is left.

The start behind a cut begins with its own erase: of the same unit where the cut left no whole page, of the next where it left one. No two starts have one number, since none begins where a page stands.

**The clear** erases unit by unit from the range's end, a request to the loader for each: the loader's own erase of a range begins at its first unit [H24, `bootrom/async_task.c`, lines 77 to 85 and 155 to 163]. It goes on to the next unit only when one has read back erased, so a refused erase ends it as a cut does. Cut short, it has left the oldest rows, and a start writes behind them, so no mark need tell one log from the next. One unit may then read either way. A second cut clear, behind rows that were added in between, can leave two: a start that finds both without a page writes into the first, and the older rows of the other may be fetched behind its own. Then the order waits for a clear that ends. The same holds of one cut clear over bytes that another system left, and, without a clear, where that system's own erase was cut.

**The memory that the promise needs.** Of the store's three rules rows rest on two: a cut changes nothing outside the page being written or the unit being erased, and leaves no whole page there but one that stood in it or the one being written. The third, that a page whose write was cut reads alike at every start, they need for one thing: without it one cut clear is enough to lose the order, since a head that was cut may be the other unit. A unit whose erase was cut need not read alike: that decides only which unit the next start takes, and whether a fetch shows old rows of it.

**The reader** of `smlm fetch` judges each unit by itself; a start's pass asks of a page only whether it is whole, by the same check:

- A rows page is read under its own unit's head, if each row has as many numbers as the head has columns. Any other page is passed over and counted.
- A unit goes on with the start of the unit before it only if both have a head and the two state one number, and that is not the unit's own place: there a start begins, whatever bytes of another system state before it.
- A jump in the count of rows added shows rows missing inside a start.

### When a page is written

Rows wait in the **open page** in RAM. It is **due** when it is full, with sixteen rows or as many as its columns leave room for, when it holds more rows than the start added before it, or when its oldest row has waited sixteen minutes.

- **More rows than before it** makes a start's first pages small: one row, two, four, eight, then sixteen. Each page's own count decides it: the memory holds nothing more, and no page has a second write.
- **The deadline** makes a slow table's rows due in sixteen minutes. Nothing is written at rest, which would close a page behind each slow row.

**Due is not yet written.** Rows share the store's port and its rule of one operation at a time (section 42). The loop takes the store's operations and the rows' in turn while both have one that is due, and wakes for a page's deadline as for a timer. A due page that opens a unit is written behind its erase, its head and three operations of the store's at the most: within two seconds at the sheet's limits [N7]. Each of a due save's operations waits for one of the rows' likewise. Rows join a due page until its write begins; one that finds the page full is dropped, and the next page's count shows it.

### What stands still

On a Pico all that runs from flash stands still for an operation: 0.4 ms and at most 3 ms for a write, 45 ms and at most 400 ms for an erase [N7]. One row a minute has an erase each four hours, a hundred a second one each 2.4 seconds. A pause shows as a gap in `seconds`.

Beside a table an operation stops, and the load refuses, what they do beside a kept value (section 23). A clear takes 8 seconds in the loader, 69 at the sheet's limit.

### Room and wear on a Pico

The range is 173 units: the 175 behind the store's, less the two of pico-sdk's Bluetooth storage [Z7].

| | Rows of two numbers |
|---|---|
| 173 units of 15 rows pages of 16 rows | 41,520 |
| One row a minute, no restart | 28.8 days |
| One row a minute, a restart each day | About 26 days: a restart costs the room of 160 rows on average |
| One row an hour | 2,595, a page each: 108 days |
| A hundred rows a second | 6.9 minutes |

More columns leave fewer rows to a page. Every start that adds a row takes a unit: 173 starts fill a Pico however short, in 29 hours if it restarts each ten minutes. One that is cut between its head and its first page leaves a unit without a row.

A unit is erased once by its start and once by a clear, of the 100,000 erases that the flash takes [N7]; a supply that fails between each start's erase and its head wears one unit by its starts. How long a battery lasts is unknown: 0.1 has no low-power sleep (section 14).

### The engine

The other base was littlefs [N2]; its release 2.11.3 was measured over an emulated Pico's flash (`records:research/2027-01-01-littlefs-measured.md@069c4d3`). For 10,000 rows it erases 10,603 units with each row synced [N2, `lfs.c`, 2922 to 2958], or 349 with a sync for 32 rows, which a cut then costs; a log of our own erases 42. Its longest call at the sheet's limits is 1,254 ms against 400, and its code on a Cortex-M0+ 19,578 bytes against an estimated 1 to 2 KB. It lost nothing in a million cuts, and is the base once programs write files into a board's flash.

### Behind 0.1

A column with a decimal point; dates; `Rows.full`; several tables; every other board, of which the Pico 2's Bluetooth storage is a unit larger on revision A2 [Z7]; a POSIX host.

## Invariants

| Invariant | Why it holds | What breaks it | Checked by |
|---|---|---|---|
| A page whose write ended is fetched until a person clears it | It is written once, into a unit that its start erased; the firmware erases only a unit in which its pass found no whole page | A row added to a written page; a start that goes on in the unit it found | `PagesStay`, `WrittenOnce`; the cut test |
| Rows are fetched in the order of their adding, each start apart, also behind a cut clear, up to a second one behind rows added since | A start writes behind every whole page and is numbered by its first unit; a clear erases from the end | A clear from the first unit, or one that goes on behind a refused erase; a number taken from the unit before | `InOrder`, `StartsApart`, `NumbersApart`; the cut test |
| No row gets columns that its own unit's head does not state, and only `Rows.add` adds a row to what the range held at first | Each unit is read alone, each page under its check and its head | A head carried into the next unit; a page that carries rows of the one before | `OwnHead`, `OnlyAdded`; the fuzz target |

## Failure

- **A failed operation ends writing until the board starts again**, as in the store; a write has succeeded only when its page reads back. **A start that could not read the whole range** writes nothing.
- **What a board can tell afterwards.** Full shows by place, and rows dropped by the next page's count. A cut and a refused write end a start alike, so `smlm fetch` says when each start's last row was, never that it is complete.
- **A clear that is cut short** says that it did not end, and is run again; it has ended when every unit read back erased. Until then the board holds the oldest of its rows, all or none, as section 42's clear leaves old values. The unit in which it was cut may show its rows in one fetch and not in the next, and a clear cut inside its first erase may leave the board full. Rows added meanwhile are kept until a clear reaches them, and stand behind the old ones; if the next clear is cut too, later rows may stand before some of them until one ends.
- **A fetch whose read did not end** writes no file and says that the cable or the loader failed, which is not a damaged page.
- **A whole page of any layout**, known or not, keeps its unit from an erase.

## Interfaces

- **The kind** `Rows.table`, with one operation, the fill of one row, at the entry `ROWS`. The build writes the names into the request, and the load holds them to `spec/rows` again, since an image can state any.
- **`spec/rows`**: the two layouts, what a head asks of its rows, the names' grammar and the bounds. **`spec/slot`**: each chip's range, the loader's read and erase, and the report's line for rows (section 28): the room left, full, rows dropped, writing ended.

## Refusals

| Where | What is refused |
|---|---|
| `smlmc build` | A line that is not a list of names; no column, or too many; a name outside the grammar, the table's and the project's too; a column `start` or `seconds`, or one twice; a second table; a field without its line, or the reverse |
| The load | A table where there is no `ROWS`; names or columns outside `spec/rows`; a unit that its chip does not bind beside a table |
| `smlm fetch` | A board without the range; a directory that it cannot write; a loader that it cannot reach; a range that it could not read whole |

## Security

- **The range is untrusted input.** The reader does bounded work whatever the bytes, and a unit gives one head and fifteen pages of rows at the most, so the range bounds the files.
- **One grammar holds every name**, at the build, the load and the fetch: letters, digits and `_` behind a letter. So no name begins a formula or chooses a path, and every other cell is a number that `smlm` prints. File names are compared without regard to case, and refused bytes pass the escaping funnel (section 28).
- **Names and numbers are claims.** A second program that states the same names adds rows to the same file, and whoever wrote the range decides what a fetch finds.
- **A grant of `ROWS` gives** rows until the board is full, with their pauses: one program can cost the next its room. It gives no reading and no erase. Anybody with the cable reads every row. One function of `smlm` builds each read and erase, inside the range (`spec/slot`): the Pico W's Bluetooth keys lie behind it.

## Verification

Plan rows Q1.1 to Q1.16 name each case and seed.

| What is shown | How | Seed that must fail |
|---|---|---|
| The order of operations | `spec/tla/Rows.tla` over the memory that `Store.tla` has too (`Memory.tla`), its rules assumed: cuts in every operation and in a row, a clear cut in each erase with its unit read either way, failures, a range that begins with any bytes. The C on a host under the same cuts | A broken writer, reader or clear for each property, in the model and in C |
| When a page is written | In logical time: a start's pages of one, two, four, eight and sixteen rows; a slow row's page; a store's erase at a page's deadline and the reverse; a fill left open over a due page | The small pages removed; the store always first |
| The program | This section's, in the evaluator and compiled, with equal rows; a row of another count, also from an image that is not the Basis's | A count not judged at the close |
| The reader, the fetch and the clear | A recorded range against its files; half a range, which gives no file; a cut clear, which says so; the reader's fuzz target | A read outside the range; a file replaced; a length used unbounded |
| A board | The hub's switch cuts through writes, erases and clears, each fetch held against an account kept off the board; a day of the program's rows and ten minutes of them, unplugged; numbered rows at a hundred a second | A firmware that writes a page twice; one that drops each hundredth row |

## Costs

Each has a counting test.

| What | Cost |
|---|---|
| `Rows.add` | Two copies of the row: the program's into the table's room, the driver's into the open page |
| A page | One write and its reading back; each fifteenth also an erase and a head |
| A start's first fifteen rows, a minute apart | Four pages |
| A start with a table | One pass over the range at the most: from its end to the last unit that holds a whole page |
| A fetch | One read of the range; the reader then goes over the copy once for each table, and compares each head with those before it |
| A table | RAM of two pages, the open one and one that a start's pass reads into and each head is made in, and of a row |
| A program without a table | No RAM, no pass, no operation |

## Alternatives considered

- **Rows written into the open page as they come.** An unplugging then costs nothing but in the instant of a write. It needs a write of a part of a page, which pico-sdk's routine does not take; a check for each row; and a promise about a page that is written sixteen times and then cut, of which no sheet speaks.
- **Small pages by the clock**: a page due one minute behind its oldest row, then two, four and eight. A start shorter than a minute then takes no unit; but it needs a count of the start's pages, a logger that is tried keeps nothing for two minutes, and what an unplugging keeps turns on which side of a deadline a row fell.
- **A mark of a finished clear**, behind which a start trusts the range: a unit for the mark, the loader's write of it and a command before a board's first row.
- **One head for a start, one file for all columns**: a damaged head takes the columns of weeks, and many heads make a file far larger than the range.

## Risks and open questions

The owner's:

1. **An unplugging always costs the rows that wait** (tracker `rows_unplugging_costs_the_waiting_rows`). Recommended: as designed; the promise then rests on the store's rules alone.
2. **The file has no date in 0.1** (tracker `rows_file_without_dates`): the report would have to name a start that a reset before the loader cannot repeat. Recommended: none until a date has a source.

Open in the design:

- **Whether the Pico's memory keeps the rules.** A breach of the first two in its cuts ends the board's offer of rows.
- **Fast rows pause for an erase each 2.4 seconds** (tracker `rows_erase_among_fast_rows`).
- **Starts that cost much** (tracker `rows_figures_unread`): a supply that fails between each start's erase and its head; a program, or a sleep, that restarts often.
