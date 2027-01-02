# 42 The store: values kept without power

## Decisions every reader needs

- **A kept value is a device with a name**, which a line of the project file's table `[store]` states and a field of the program's record holds. The program reads and writes RAM, and no call waits for the memory.
- **A value is kept under its project's name and its own.** It lasts through every edit of the program, and beside the values of other programs.
- **One snapshot holds all that a board keeps**, whole, under one check. A save puts the running program's values in front of everybody else's and cuts the sequence where the slot ends.
- **A save writes only into a unit that the same start erased.** The first save of a start erases the unit behind the newest snapshot's; later saves fill it. So nothing has to be known of what a power cut left in a slot.
- **A failed operation ends saving until the board starts again.** The program runs on from RAM, and nothing is tried twice.
- **Wear has one bound**: an allowance of saves that is full at a start and that powered time refills. A program that saves too often is slowed and told, never stopped.
- **The promise names its memory.** After a power cut at any instant a start reads the values of the last save that ended, or of the one under way, whole, on a memory that keeps three stated rules. No maker's sheet states them, so a board is offered with kept values only while its own cuts have shown no breach.

## Context and requirements

Hobbyists keep a few bytes: a best score, a lamp's color, a calibration. They are part of 0.1 on the fully supported boards and on hosts (section 20). A study of other platforms (`records:research/2027-01-01-how-others-keep-values-and-files.md@2de5595`) found that no other value store loses values at an edit, and that every serious engine appends and erases seldom.

Required:

- A value outlives an edit of its program, or a calibration is gone at every `smlm run` of a changed source.
- A program is handed a value only as the kind it was kept as, and no longer than its line states.
- Programs on one board leave each other's values: a calibration survives an evening's game.
- A power cut leaves the values of one save, whole.
- The wear that a program can cause is bounded, and a careless one is told.
- A save is short, what it stops is stated for each chip, and a program that keeps nothing pays nothing.

## Overview

### What a program writes

**A game that keeps its best score:**

```toml
# presses.toml.  On a Raspberry Pi Pico: a button with one leg to GND and the other to GP14.
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }

[store]
best = 0
```

```sml
(* How often can you press the button in five seconds?  The best count stays
   when the board is unplugged. *)

(* The presses of five hundred looks at the button, a hundredth of a second
   apart. *)
fun count (button, state, presses, left) =
  if left = 0 then presses
  else
    let
      val state = Button.step (state, Button.down button)
      val presses = if Button.pressed state then presses + 1 else presses
    in
      Process.sleep (Time.fromMilliseconds 10);
      count (button, state, presses, left - 1)
    end

fun rounds (button, best) =
  let
    val presses = count (button, Button.released, 0, 500)
  in
    Store.set (best, Int.max (presses, Store.get best));
    Log.line ("presses " ^ Int.toString presses
              ^ ", best " ^ Int.toString (Store.get best));
    rounds (button, best)
  end

fun main {button : Pin.input, best : Store.number} = rounds (button, best)
```

**A lamp that keeps its color**, and has it again after a power cut with no phone near, adds the line `saved = { bytes = 3 }`. It writes `Store.write (saved, value)` where it shows a color that the phone sent, and it starts with this:

```sml
case Store.read saved of
  <<c:u24>> => Strip.fill (strip, c)
| _ => ()                    (* nothing kept yet: stay dark *)
```

**A calibration made once** is one value, `ends = { bytes = 4 }`, since the two ends of a knob's turn are right only together. Both programs stand whole in tracker `store_surface_words`, for the owner and then for the guide.

What surprises:

- A value is on flash a moment after it is set, not when `set` returns.
- A fault or a save can fall between two calls of `set`, so what is right only together is one value of bytes.
- The project file's name is the program's name on the board. Two projects that are both `lamp.toml` share each value that has one name in both, and nothing else. At the worst one's calibration `saved` is replaced by the other's color `saved`, and nothing says so.
- A board has room for a few programs' values. A program tried on it can push out what was saved longest ago, as silently.

### A kept value

A kept value is a device (section 13) of one of two kinds. Its state is its value, in RAM, and whether it is **kept**.

| Kind | Its line | Operations |
|---|---|---|
| `Store.number` | `best = 0`: the first value, an `int` | `Store.get v` answers the value; `Store.set (v, n)` makes it `n` |
| `Store.bytes` | `saved = { bytes = 3 }`: the greatest length. Its first value is no bytes | `Store.read v` answers a copy; `Store.write (v, value)` answers `Ok ()`, or `Err Store.TooLong` with nothing changed |

- A value is its **first value** until its program sets it, and again wherever nothing that was kept fits its line.
- It is **kept from its first `set` or `write`**, whatever is set. From then on an edit of the line's first value says nothing of it, and a `set` to what it already is costs nothing.
- Each `set` or `write` takes effect whole, so neither a save nor a fault ever sees a part of one.
- The one end policy is `keep`: a process that restarts reads what the one before set. It signals nothing.

### Whose values

What a board keeps is **entries**: a key, a kind and the bytes of a value. The build makes the **key** from the project's name (section 28, "The commands") and the value's name, by a digest that `spec/store` states, and writes it into the request. A start hands a value the entry of its key if the kind is the value's and the length is one that the line admits. Otherwise the value is its first value, and the entry stays where it is until the program sets the value. Of two entries of one key, which only foreign bytes have, the first counts.

| Event | Kept values |
|---|---|
| A power cut, a reset, a fault, `smlm stop`, `smlm run` after any edit of the program | Stay |
| A value or a project renamed | Start from their first values. The old name's entries wait for a program that states them again, while there is room |
| A value given another kind, or a length too short for what is kept | Starts from its first value. The old entry waits, and goes when the program sets the value |
| Two projects of one name | Share the values that have one name in both |

Two names whose digests are equal are one value to the store, and nothing worse.

### The snapshot

The store holds one **sequence** of entries in RAM: all that the board keeps. A **snapshot** is that sequence in a slot, with a turn, under a CRC-32. A start takes the sequence from the newest snapshot.

A save makes the sequence anew. In front stand the running program's kept values; behind them the other entries, in their order, without those whose keys stand in front. The sequence is cut before the first entry that does not fit, and what is cut is gone for good: the store has no other record of it. So an entry leaves only when a value is set under its key or when room runs out, oldest saved first, one at a time. A start, and a program that sets nothing, write nothing.

A snapshot takes seventeen numbers, or one value of 234 bytes. The build and the load hold a program's values, at their greatest lengths, to the room of one snapshot, so they always fit.

### The range

The store's **range** is sixteen erase **units** of the board's flash, on every chip. Each is divided into **slots** of 256 bytes, and a snapshot is one slot's. A slot is **whole** if its bytes pass the check, it states this release's format and every length lies within it; each is judged by itself, where it lies.

**The reader** takes the newest whole snapshot: the one of the greatest turn, and of equal turns the one that lies last in the range. That is one order for any bytes. A range with no whole snapshot keeps nothing.

**The writer** erases a unit before the first save of a start: the one behind the newest snapshot's unit, going round, or the first unit where there is no snapshot. It writes the snapshot into that unit's first slot, and each later save of the start into the next slot. When the unit is full the next save erases the unit behind it and starts there as the first did. Each save takes the turn after the last one's, or after the newest snapshot's, or the first where there is none. So equal turns are foreign bytes alone. Every write goes to a slot that this start erased, and no erase falls on the newest snapshot's unit.

### The memory that the promise needs

Behind an erase that completed, each slot takes one write: every sheet states that. Of operations that did not succeed, because a cut ended them, the chip refused them or a write did not read back, the writer needs three rules, and the promise holds on a memory that keeps them. The table says cut for all of these.

| Rule | Without it |
|---|---|
| **Confined.** A cut changes nothing outside the slot being written or the unit being erased, but for the slots of that unit whose own write was cut | A cut can take the newest snapshot |
| **Settled.** A slot reads the same at every start until the next operation on its unit, also after a write that was cut | A cut write reads whole at one start; on the strength of that the unit with the last ended save is erased; a second cut comes before the new save has ended, and the first cut one then reads broken |
| **Not forged.** A cut leaves no whole snapshot but the one that stood in the slot or the one being written there; to a slot whose own write was cut a later write into its unit may bring that one back, an erase never | A program is handed a value that nothing set. The check makes that unlikely of chance remains and states no odds |

What a cut write left in a slot is held by Settled alone, so a later operation on its unit, one that is cut too, may change it again. Were an erase to make it whole, a start would take for the newest what an earlier one read as nothing, and the last save that ended would be erased on the strength of it. A unit whose erase did not complete need not be settled: the writer erases no unit that holds the newest snapshot, and writes into none before an erase of it has completed. What another system left is the exception: where a cut ended its erase, a slot may read otherwise from start to start, and the first saves may not last, as behind a `forget` that was cut.

### Why a cut leaves the old or the new

A cut in an erase, or between the erase and the write, leaves the newest snapshot as it was. A cut in a write leaves one slot that is whole and the newest, or is not and stays so; no other slot has changed. Any number of cuts in a row repeat these cases, since each start that saves begins with its own erase. Nor does a start that goes round the range leave anything newer than its last save, since each save's turn is above every one in the range.

**What decides for a board.** Its row cuts its power some thousands of times in the middle of saves and holds what the range then reads against the rules. A breach ends the board's offer of kept values. Without one its page says, beside the board, the fitted part, the firmware and the count of cuts:

> SML/M saves changes in the background. Unplugging the board can lose recent changes. On this board we tested power loss during writes and erases and recovered the old or new saved values in every recorded test. The flash maker does not guarantee this behavior. Keep another copy of a calibration you cannot repeat.

The count is evidence and no proof.

### When a save begins

A save is **owed** when a value has changed or has become kept since the last one. It begins once the values have rested for a quarter of a second, and at the latest five seconds after the first change that is not saved, if the allowance holds a write. It writes the values as they then stand; a change meanwhile owes the next. A save that is due begins behind the operation under way, which may be one of the rows' where the program has a table (section 52, "When a page is written"), and the loop wakes for a save's time as for a timer's, also while the program sleeps.

- **Rest** makes one save of a color dragged on a phone. **The latest time** is for a value that never rests, such as a noisy reading kept in every pass.
- **The allowance** is a count of writes. A start has sixteen, as many as the unit that its first save erases; powered time earns one for each **pace**, up to sixteen; each write spends one before it begins.
- **The pace** is derived: ten years of power, over the writes that the range takes in its life, which are its slots times the erases that the part's sheet states for a unit, rounded up to a whole second.

So powered time takes no more erases than ten years allow. Each start that saves adds one, and a second where it saves more often than a unit has slots, since it can leave the unit that it began last unfilled. Sixteen units last through 1,600,000 starts of up to sixteen saves each on a flash good for 100,000 erases, 160,000 on the nRF52 parts and 80,000 on the nRF54L15: at twenty such starts a day, eleven years on the least of them, and half of that where every start goes on past its sixteenth save. A ready-made firmware that hangs does not add to them: the start that its watchdog brings runs no program (section 28).

A program that changes values faster is saved at its chip's pace, and `smlm run` says so once (section 28).

### Where the work runs, and what stands still

The store is portable code with no effect of its own. Between two runs the host's loop hands it the time and how its last operation ended, and it names the next: a read of the range, a write of one slot or an erase of one unit. The port carries it out, one at a time, by one of two ways:

- **Inside the loop's call**, on the RP2040 and the RP2350. Their flash cannot be read during an operation, so the image is unreadable for that span, which section 14 admits while nothing reads it ("Who owns the memory"): no engine, handler, constant, fault entry, DMA transfer or second core.
- **On a thread of the port's**, under Zephyr and on a host. Zephyr's driver may hold its caller for half a minute while it waits for the radio, and the loop goes on feeding the watchdog and running the engine. On the ESP32-S3 the span of section 14 holds as well, since its flash cannot be read either.

No operation keeps the watchdog unfed past its deadline: the operation's longest time counts where the loop carries it out, and what the board's row measures of the loop's feeding where a thread does.

**Work that an operation would break.** Each chip's section says of each kind of unit that its work runs on through an operation, with the blemish stated, or that the load refuses it beside a kept value. No operation waits for a unit to be quiet: a program that keeps a bus busy would hold its own saves off without end.

### Where the range lies, and what a command does to it

`spec/slot` gives each chip its range: whole units behind the app slot that share none with the firmware, the slot or Zephyr's storage. Every chip has sixteen free there but the micro:bit's, whose slot gives them up and keeps 100 KiB for an image.

| Who acts | What it does to the range |
|---|---|
| `smlm run`, `smlm stop`, `smlm fetch`, `smlm forget --rows`, the chip's loader | Nothing |
| `smlm forget --all` | Erases it all, for every program, while no engine exists (section 28). Cut short, it leaves old values, older ones or none, and a save made then may not last; it is run again |
| An installation of the firmware | Nothing, where the installer writes only what its file names; all is gone where it erases the whole flash, as the micro:bit's drive does |
| A firmware with another layout of the store, or another system | Its bytes are judged like any. Values can be gone, and can return with the former firmware; 0.1 promises nothing of values across releases |

### On a POSIX host

A file system confines a cut to no slot, so a host keeps the same snapshot in one file that each save replaces whole (section 21, "Kept values"). The kinds, the keys, the reader of a snapshot, rest and the rule of a failed save are the board's; the range's writer and the allowance have no place there.

### What 0.1 leaves out

Files, values of other types (`store_values_of_any_type`), kept values of two apps in one firmware (`store_for_several_apps`), a way for a program to learn that a save has ended, a list of what a board keeps, and a command that clears one program's values. Text is kept as bytes.

## Invariants

| Invariant | Why it holds | What breaks it | Checked by |
|---|---|---|---|
| On a memory that keeps the rules, a start reads the save that ended last, or one that was cut or failed behind it, and what a start has read stands until a later save | One order names the newest; the erase falls on the unit behind it; a range that was not read whole is never written | The first whole slot taken; a failed read taken for an empty range | `OldOrNew`, `LaterSaveStands`, `OneAnswer`, `UnreadIsFirst` |
| A save keeps the other entries in their order, up to the first that has no room, and what it drops does not return | One function makes the sequence, and there is no other record | Entries kept beside the sequence | `OthersStay`, `StartChangesNothing` |
| Each write goes once to a slot that this start erased, and the newest's unit is never erased | The first save of a start erases, and saving goes on only behind operations that succeeded | A save into a unit that the start found; an erase taken as done because it reads erased | `WrittenOnce`, `HeadStays` |
| A program is handed what is kept under its keys, and no entry of another key or kind, or of a length that its line does not admit, which for a number is any but its own | The entry states all three, and they are compared whole | A kind or length taken on trust | `KeptIsHanded`, `NoForeign`, the fuzz target |
| Powered time and starts that save bound the erases | Only a value that was set owes a save, every write is charged before it begins, and a unit is left only when full | A start that saves what it read; a second try behind a failure; a pace written by hand | `OnlySetsWrite`, `EraseEarned`, the counts in logical time |
| The store changes no byte outside its range | Operations name a unit and a slot, no address | A range that shares a unit with the slot | `spec/slot`'s broken sample; the build check that admits flash routines in the store's port file alone |
| Any bytes in the range are read within bounds, and a turn never wraps | One function reads a slot, with checked arithmetic | A length used before it is bounded | The fuzz target, `TurnsRise` |

## Failure

### A memory that fails

An operation has succeeded when the port answers so, and a write only when its slot then also reads back as written. A refusal by the chip is an answer and never a fault of the firmware.

**An operation that fails ends saving until the board starts again**, and so does a newest snapshot whose turn has no successor, which only foreign bytes can state. The program reads and sets RAM as before. So a memory that takes no write costs a start one erase and one write.

- **A write that failed may have reached the memory.** The next start then reads it, as it may a write that was cut.
- **A start that could not read the whole range** hands out first values, whatever it did read, and writes nothing: a part of the range is no account of what is newest.

`smlm run` says that the save could not be confirmed, or that the board could not read what it keeps (section 28). It names no cause.

**Other failures.** Where a snapshot is damaged later, an earlier save is read, or first values: the store cannot tell lost values from values never kept. Where the engine ends on a board, changes not yet saved are lost.

## Interfaces

- **The kinds** `Store.number` (parameters `key`, `first`) and `Store.bytes` (`key`, `bytes`), at the board's one entry for each, `STORE`, which occupies no pad. The build writes the key and the entry into the request; no line states them.
- **The unit's check** at the load (section 13), over all bindings of `STORE`, policy's among them: no key twice, lengths within the bound, all values within one snapshot, one app.
- **`spec/store`**: the snapshot's layout and format number, a key's derivation, the bounds, and each part's erases with its pace. **`spec/slot`**: each chip's range and the store's state in the report.

## Refusals

| Where | What is refused |
|---|---|
| `smlmc build` | A line that is not its kind's form; a number outside `int`; a length of nothing or past the bound; values that do not fit one snapshot; a field without its line, or a line without its field. |
| The load | A kept value where there is no `STORE`; whatever the unit's check finds; a unit that its chip does not bind beside a kept value |
| `smlm forget` without an option | The command: it says what each option clears (section 28) |

## Security

- **The range and the host's file are untrusted input.** Whatever the bytes, the store does bounded work within its range, and hands a value only an entry of its key, its kind and an admitted length.
- **The check catches accidents and gives no authority.** Whoever can write the memory decides what the next start hands out, so a program takes any value of its line's kind. They could replace the program as well (section 3), so nothing is signed or encrypted. A secret is not for the store.
- **A name is a claim.** An image that states another's key is handed its value. The ready-made firmware runs what its person loads; a product binds keys by policy.
- **A grant of `STORE` gives** the values under the stated keys, the room that the lines declare, which others' entries lose, and saves at the allowance's rate with their pauses. It gives no address, no file and no reading of another's entry.

## Verification

| What is shown | How | Seed that must fail |
|---|---|---|
| The order of operations | `spec/tla/Store.tla`, with the three rules as assumptions: cuts in every operation and in a row, a cut `forget`, operations that fail, other programs between, and a range that begins with any bytes | A broken writer or reader for each property; plan row V1.0a names them |
| What each rule of the memory carries | The same model over a memory that spreads, is unsettled, or forges | Each fails `OldOrNew`; one that passes strikes its rule |
| The C code keeps the order | On a host, over a memory of bits: every script of sets, saves, starts and programs up to a bound, cut before, inside and behind every operation, each also with a start behind every save | The model's faults, planted in C |
| The reader takes any bytes | A fuzz target, with snapshots that pass the check and are wrong inside | A length used unbounded |
| Whose values | In the evaluator and compiled, over one memory: edits, renames and back, another kind and back, two projects of one name, a shorter line and the longer again | A key made without the value's name; a save of the program's entries alone; a save that drops an entry whose value was not set |
| The load's check | Hand-assembled images: a key twice, values past a snapshot, a second app | A comparison removed |
| When a save begins | In logical time: fifty changes in a second are one save; a value changed in every frame for a day is saved within the allowance; the seventeenth save at once waits | Rest removed; a write not charged |
| The counts of "Costs" | Operations counted for a start, a first save, a later one, and a program that keeps nothing | A read with no value bound |
| A memory that fails | Fakes that refuse each operation, one that refuses an erase and reads erased, and one that refuses the read of the newest unit: nothing follows the failure in that start, and the next start reads the newest snapshot | The end of saving removed; a refused read taken for an empty range |
| The host's file | Each step of a save cut, and each made to fail alone | The rename before the sync |
| A board's memory and its promise | The supply cut in the midst of operations by a second board, which measures how it falls; each start's readings held by the model's rules against an account that is kept off the board; the ordinary firmware cut through a thousand saves | A firmware that writes one byte outside its slot |

## Costs

| What | Cost |
|---|---|
| `get`, `set`, `read`, `write` | One copy of the value, and the allocation of what `read` answers. A `write` has one more copy: its bytes go into the device's room, and into the value once all are there. No operation on the memory |
| A start, where an app has a kept value | One pass over the range. The two snapshots of RAM take turns, so none is copied |
| A save, other programs' values included | One write of one slot and its reading back. One erase before it at a start's first save and once in sixteen behind it |
| A program that keeps nothing | Nothing. The firmware has the store's code, the range, two snapshots of RAM, and a stack where a thread does the work; a firmware that knows its one program before it makes the engine gives such a program the snapshots' room (section 23) |

The pace is 13 seconds on a flash good for 100,000 erases of a unit, the Pico's [N7] and the T-Deck's by Espressif's table [H10, table 5-11]; 124 seconds on the nRF52 parts, good for 10,000 [H88, 4.3.10.1; H87, 4.3.11.1]; and 247 seconds on the nRF54L15, where a save writes each line of the memory twice [H26, 11.16.1].

On a Pico a write stops all that runs from flash, the program, USB and every handler among it, for 0.4 ms and at most 3 ms, and an erase for 45 ms and at most 400 ms [N7]. Each chip's section states its own pauses, measured by its board's row; what is read so far stands in tracker `store_figures_unread`.

## Alternatives considered

- **An erase at every save**, with two snapshots in turn. Every save would pause as an erase does, and wear sixteen times as much.
- **Saves appended to the unit that a start finds**, which spares the start's erase. Nothing that the writer can read says that a slot which it did not erase takes a write, and no test on a board can show it.
- **A turn for each erased unit**, which its slots share. The place in the unit must then order the saves of a start, and a turn of 32 bits has no need to be spared.
- **A snapshot for each program**: what is kept then depends on where old slots lie. **Groups of entries dropped whole**: an edit, or a second project of the name, splits the group.
- **Trying again behind a failure.** It needs rules for spent slots and for the erases that it costs, against a failure that no board has shown to pass (tracker `store_one_bad_unit_ends_saving`).
- **A delay of a second in place of rest.** One condition fewer; but sixteen seconds of dragging spend the allowance, and the lamp's last color then waits four minutes.
- **A first save that waits until the program has run for a while**, against a board that restarts again and again. A watchdog's start runs no program, so only a failing supply is left; and to set, unplug and plug in is what a person tries first.
- **The kind, the first value or the image's digest in the key.** The entry states the kind; a person who edits a default does not mean to delete a calibration; and a digest loses every value at every edit.
- **A first value for bytes.** The program's match needs a case for other bytes anyway, and that case says it.
- **An engine in place of our own**: Zephyr's NVS and ZMS, the ESP-IDF's NVS, FlashDB, `sequential-storage`, or a file system, littlefs [N1] [N2] [N3]. Each works inside the program's call, and none states what it needs of a memory at a cut. What is needed is smaller than the glue.

## Risks and open questions

The owner's, each in the tracker with its options; each is recommended as designed:

1. The words: `[store]`, the two kinds, their four functions, and `smlm forget --all` (tracker `store_surface_words`).
2. A value is kept under its project's name and its own, with no line written (tracker `store_owner_is_the_project_name`).
3. A program that saves too often is slowed and told, the range is held to ten years of power, and a failure ends saving until the next start (tracker `store_careless_program`).
4. A board keeps other programs' values while there is room, and an installation leaves them alone (tracker `store_values_of_other_programs`).

Open in the design:

- **Whether each part keeps the three rules**, and what each pause does to USB, a bus, a strip, a connection and a sound. Each board's rows decide (tracker `store_figures_unread`).
- **Whether a failure passes**, as beside a radio, so that saving ends for a start without need (tracker `store_one_bad_unit_ends_saving`).
- **A supply that fails again and again** wears the range (tracker `store_wear_by_starts`).
