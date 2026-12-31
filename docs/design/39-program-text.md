# 39 What a program says to the person at the computer

## Decisions every reader needs

- **One call says one line.** `Log.line : string -> unit` works from any function, with no device in the program's hands. A call makes one **record**: the text, the process that said it, and the count of the records that the app said before it. It returns at once, answers nothing and has one fixed price. Nothing is joined across calls, so no line is ever unfinished.
- **A record stays whole from the step to the screen.** The app's **text queue** keeps a record whole or refuses it, the host takes records whole, the console carries one in one line that has a check, and `smlm` shows each when it reads it, under the speaker's label. A longer text than a record holds is kept cut, and shown as cut.
- **Every record has a number, kept or not, and every line that carries text states one.** A reader that gets a number above the one it expects knows how many lines it missed, wherever they were lost. The count is also said when no text follows, and by every report, so a loss at the end is not silent.
- **The queue is the app's own memory, in the storage of a mailbox, and only a program that says anything has one.** Its size is one figure of `spec/budget`, with no key in the project file. A firmware gains no buffer for text: its lines are made in the one line that the report's writer holds.
- **The engine hands text to nobody; the host program takes it, by its own policy.** The ready-made firmware carries it on its console, `smlm` on a computer shows it as a diagnostic, and a product's firmware takes none unless its author has it take some. No trace carries a program's text.
- **A report carries the text that the queue held when the report began, above its processes.** So the last line that a process said stands above the line of its fault by the order of the bytes, and the report that says a program has ended holds the rest of what it said.
- **Text is made on the board, by the Basis's own conversions**, so no tool formats a value a second time.

## Context and requirements

With `smlm run` a person puts a program on a board (section 28) and cannot see one value of it. People who use MicroPython and CircuitPython print a sensor's value in their first hour; the study of the first hour names the console as what a person looks at (`records:research/2026-12-24-first-hour-with-a-board.md@b2c50c8`).

What is given:

- Text exists on a board. `string` is immutable validated UTF-8, `^` joins texts, and every number has a `toString` (section 4, "Basis"), in SML/M code that gives the same bytes on every target and in the evaluator.
- A mailbox's ring already keeps whole records of any length up to a bound, refuses one that does not fit, shows the oldest and removes it, and a send copies a whole message into it in one step (section 12; `spec/mailbox`).
- The ready-made firmware's loop does bounded work in each pass. Its one writer makes a line at a time and hands it to the console as the console has room; no writer of it waits. A reader takes a report only whole. On a UART, whose opening the firmware cannot see, a report follows the last one after a stated interval, counted from its end (section 28). Only a board that loads over its serial port reads the console at all, for one line, the request to enter its loader (section 28).
- `smlm IMAGE` writes its apps' faults to its standard error from its loop, and waits for each write. No port has a driver of the kind `Stream.writer`, a computer's included, nor a thread that writes for one (section 21 designs both).
- The RP2040's firmwares stand some 700 bytes above the arena that they promise programs (tracker `rp2040_ready_at_its_floor`), and there every function that the engine's run can reach lies in RAM, which the build derives (section 23, "Code that stays in flash"). A byte of RAM that a firmware gains is a byte that every program loses.
- The comparison of a compiled program with the evaluator can observe process events in a recorder of the host's tests, with no change of the runtime (tracker `process_events_in_trace`).
- What an app computed reaches its host only as a message on a bound route, and no text of an image reaches a board's console (sections 10 and 28). This section changes both, by the owner's decision (section 20).

The requirements, each with what breaks without it:

| Requirement | Without it |
|---|---|
| One short line of a program shows a text and a value, from any function | A person threads a device through every function to see one number, and does not |
| What a call says is seen, with nothing more to write | A person who forgot a newline sees nothing, and takes the program for dead |
| A program never waits for a reader | A lamp that says its readings stops when the cable is pulled, or runs at the speed of a terminal |
| A reader knows what it did not get, also when nothing follows | A person reasons from lines that are not all the lines |
| No text of a program can be taken for a line of the console's protocol or change a terminal | A program states that another program runs, or hides what `smlm` said |
| Where text goes is the host program's decision | An image sends what it can read to a place nobody granted it |
| A program that says nothing loses no memory to it | Every blink loses memory for a feature it does not use |

Left out, since the case needs none of them: several calls joined into one line, a text longer than a line, text over Bluetooth or kept across a reset, a level or a filter, input from the person to the program, a time written by the board, and events with binary arguments that a computer formats ("Alternatives considered").

### What other systems do

Each is read at a pinned release (appendix C, "What a program says"). A system that waits stops the program for a reader that has stopped or gone: SML's `print` writes and flushes, and its stream waits [O1]; CircuitPython waits until all is written [O3], Espruino while its transmit buffer is full [O4], defmt's blocking mode "may block forever" if the probe leaves [O5], and MicroPython bounds the wait by a time, then gives up the rest of the text and says nothing [O2]. The systems that drop mostly do not say so: rtt-target skips or cuts a write by its channel's mode [O6], and defmt cuts a frame [O5]. Zephyr's deferred logging and Erlang's `logger` drop whole messages and tell the reader, by a count or a notice [O7] [O8], as this section does.

## Overview

### The surface

The whole program of a board that says its chip's temperature once a second, and its project file:

```sml
datatype message = Tick

fun degrees t =
  if t < ~100000 then "no reading"
  else Int.toString ((t + 500) div 1000) ^ " C"

fun loop (sensor, inbox) =
  case Process.receive inbox of
    Tick =>
      ( Log.line ("chip " ^ degrees (Temperature.read sensor))
      ; loop (sensor, inbox) )

fun main ({sensor : Temperature.sensor}, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 1, Tick)
  ; loop (sensor, inbox) )
```

```toml
[devices]
sensor = "TEMPERATURE"
```

`smlm run` then shows, for as long as it stays:

```text
main: chip 24 C
main: chip 24 C
main: chip 23 C
```

`Temperature.read` answers thousandths of a degree, and the least `int` for a sensor that did not answer (`docs/language/temperature.md`), so `degrees` rounds to whole degrees and names a failed reading. Below zero `Int.toString` writes SML's `~5`.

What `Log.line` promises:

- *One call is one line.* A text needs no newline, and `Log.line ""` is an empty line. A newline inside a text starts no other line: it is shown as `\n`, as every control character is shown as an escape. A person who wants two lines calls twice.
- *A long text is cut, and the cut is shown.* A record shows at most a hundred bytes, on every target and in the evaluator: one figure (`spec/isa`), which the step and the evaluator read and for which `spec/slot`'s line has room. A longer text is shown up to that bound, between two characters, and shown with a mark that it was cut. An image can say bytes that are no characters, so a cut looks back over three bytes at most for one that begins a character, and falls three bytes back where none does.
- *The lines of an app are shown in the order in which it said them*, each under the name of the process that said it.
- *It is a diagnostic*, said to whoever develops the program, and not SML's `print`, whose name promises what this does not do ("Alternatives considered"). `print` stays refused, with a diagnostic that names `Log.line`.

`Log.line` at the top level of a program is refused, as every operation is whose effect depends on the moment (section 4, "Static and dynamic rules").

### Records, the queue and numbers

An app whose program holds a `Log.line` has one **text queue**. It lies in the app's reservation and is one of the app's sizes (section 12, "Manifest"): the image states its ring's bytes, behind a feature bit that no other image sets, so an image without a queue holds nothing of it; the build writes there the one figure that `spec/budget` has for it, and the shared heap is what the settled sizes, the queue among them, leave. Admission refuses a larger ring than that figure, so the text that one report carries has a bound. A program in which the build finds no `Log.line` gets no queue. Admission refuses an image that has the instruction and states no queue; one that states a queue and never speaks wastes its own bytes, and no rule guards that.

The queue is the ring of a mailbox, with no markers (section 12). A record takes a message's place in it: its text where a message has its encoding, the speaker's process slot where a message has its sender, and its number where a message has its arrival time. Of a text longer than the bound the record keeps one byte more than is shown, so its length alone says that it was cut, and no bit is taken from the number. Nothing of the ring is new: the same code appends, shows the oldest and removes, under the tests it has, where a ring of the queue's own would be that code a second time. A message's sender is 16 bits, so a program that says anything has at most 65,536 process slots: a load of more is refused for memory, before anything is reserved, since a slot cut to 16 bits would name another process as the speaker. A silent program is not held to it.

The app counts the records that it has said since it was loaded, kept or not; a record's **number** is that count before it. `Log.line` is one instruction, which `spec/isa` states. It tests its operand as every instruction that reads a string does, before and apart from anything of the queue, so an invalid operand faults the same whatever the queue holds. What it tests is that the view lies inside its owner. It hands the view whole to nobody, so it asks no more than that: of one that is not whole bytes, which no compiled program has, it takes the whole bytes that its rounded offset and length give, and an empty one says an empty line. It copies no more than the bound and that one byte, and looks at none of them: where the last whole character ends is found by the take, which lies in flash and has time. A record that the queue has room for is appended whole; one that it has no room for is not kept. In both cases the count grows by one, so the numbers of two neighbors in the queue say how many records between them were not kept, and no loss is recorded apart. The number has 64 bits, the width of the time whose place it takes, so it never wraps in the life of a board.

The newest record is the one not kept, not the oldest. Making room for the newest would remove whole records from the front, work that grows with what is removed, in a step whose work must be bounded; and the words that a program says in the second after it starts are the ones that `smlm run` must not miss, since it opens the console only after the board has come back. The queue belongs to the app and not to a process, so the last line of a process that then faults is still there to read, and it outlives the app's end for as long as the engine does.

### The price, and what a reader can change

The step pays one fixed price: that of appending the longest record. The text's length is state of the process, so no price that depends on it is fixed, and the row charges the worst, as each step of a message's walk pays for the most that a step does and an allocation of computed length for a whole chunk (section 9, "Operands and prices"). The price is taken whether the record is kept or not, and the step allocates nothing and never collects. So for the same intakes a program spends the same fuel, gets the same turns and computes the same values whatever the queue holds and whatever the host does with its text (section 11). That is a statement about intakes, not about time: a firmware that writes lines does work that one with a closed console does not, so a program that reads the clock can see a difference, as with every interrupt, and no more.

The step's work is the append of one bounded record, no more than a send does that puts a message of that length into a mailbox. On the slowest core the longest append, across the ring's end, takes less than half of the time that one unit of fuel is worth there, by that core's table of instruction times; a board confirms it before the price and the bound are fixed ("Costs").

### Who takes the text

The engine gives text to nobody. One interface of `include/smlmicro.h` shows the host program the oldest item of an app's queue, with the count of the records said so far, and lets it release what it was shown. A release names the count up to which the item told the host: of a record that is its number and one more, however many were said since, and of a bare count that count. It removes no record from there on, and one not kept after it is told of later, whatever the program said in between; a release beyond the item shown is refused. An item is a record, with its number, its speaker, its text up to the end of the last whole character within the bound, and whether it was cut; or, when the queue holds no record and records were refused since the last item, the bare count. So a host learns of a loss at the end by the rule of one in the middle, and the engine's report of an app's health gains no word. A host that must know what the queue held at a moment has the interface mark the count there, and finds the mark beside each item: it lies with the queue, so no firmware has a figure of its own for it. The interface is called on the engine thread between two runs (section 14), so a take and a `Log.line` never run at once, and taking costs no app any fuel.

**Where text goes is host policy.** An image that states a queue says that its program speaks. Nothing in an image says to whom. The host program decides, as it decides every grant (section 21):

| Host program | Policy |
|---|---|
| The ready-made firmware | Carries its app's text on the console. It is a firmware for development, whose policy already lets any app name any entry of the board (section 13) |
| `smlm IMAGE` on a computer | Shows the text of the images that its command line names, as diagnostics on its standard error, in a replay as in a run |
| A product's firmware, or a program that embeds the runtime | Takes none unless its author has it take some. The queue then fills and nothing leaves the engine |

This is a second way for what an app computed to reach its host, beside a message on a bound route (section 10). Unlike a console stream of section 21, the program holds no device for it and cannot choose its destination, learn of its fate or wait on it. The take is the only way out ("The evaluator and traces").

### What the ready-made firmware does

The firmware's one writer of console lines makes the program's lines too (section 28). A **text line** carries one item: a record with its number, its speaker and its text, or the bare count. In each pass of the loop the writer goes on as far as the console has room.

- *A record leaves the queue when the console has taken its line, and reaches a reader at most once.* Until then it is only shown to the writer, so the firmware holds no text but the line on its way. A line that a new opening of the console cuts is said again whole, and the part that went out is no record ("The wire"). A line counts as taken once the console has every byte of it before the newline, since any newline then ends it.
- *A report that is due begins behind the line on its way, and carries the text.* That holds for a change and for a UART's interval, which is counted from a report's end and cuts neither a line nor a report (section 28). Only a console that was opened anew starts a report at once. After its lines of the slot and of the app, the report of an app with a queue carries every record that the queue held when the report's first line was made, then the count as it stood then, then the processes and the rest. The writer has the take mark that count when a report begins, and keeps no figure itself. The count is always said, also where it is zero, so a report of an app without one is of an app without a queue. So a report is longer by at most a full queue, and a program that says text without end cannot keep it open. A record whose escapes make it longer than the line is cut there by the writer, between two characters again, and marked as any cut is; a text without escapes never is.
- *What follows from that order.* A process's last line stands above the line of its fault. A report that says the app has ended carries the rest of its text. A reader that opens the console late gets what the queue kept and the count of all that was said. And reports that are due one after another keep no text back.
- *Between reports* the writer sends each item as the console has room. A bare count follows the last record when records were refused after it, so a program that says one line too many and then waits for ever still has its reader told.
- *A console that is known to be closed is given nothing*, where the firmware can tell, as on USB. The queue fills, and what is said then is counted and not kept. A UART sends whether or not anybody listens, so there the queue drains to nobody, and a reader who attaches later sees from the first number how much was said before.
- *What a console drops, the numbers show.* A console's buffer can be cleared at a closing, and a transfer can be cut. The firmware need not learn of it: the next line states a higher number than the reader expects, and the next report states the count in any case.
- *While a program is loaded there is no text*, since the slot is written only while no engine exists (section 28). A reset takes the queue with the program, and the numbers of the next start begin at zero.

### The wire

`spec/slot` states the text line, its fields, its escapes and its place in a report's order. This section states what they must achieve.

- *No byte of a program is a control byte or a byte of the protocol's own.* The text field carries printable ASCII as itself and every other byte as an escape, a newline and the bytes that the field's own form uses among them. So the console's stream stays printable ASCII and newlines, as the report's lines are.
- *A text line has a check, and a reader takes a record only from a line whose check holds.* The check is the one that every line of the loader has (section 28): a field that holds the CRC-32 of the line's other bytes. A line that a report's opening cut short, two lines that ran together where bytes were lost, and a line with a changed byte are then one thing, no record, and the next number says that one is missing. A report's own lines stay without a check: a report states facts and is said again, a record is said once.
- *A reader believes a line only after a newline that it read itself*, each time it is started: whoever opens the console in the middle of a text line reads a program's bytes first.
- *No echo of the board's bytes is a request.* A board that loads over its serial port obeys one line from the computer, the request to enter the loader. The request begins with one byte that the board never sends: `spec/slot` names it, outside printable ASCII and the newline, which are all that the firmware puts on its console, and two bits at least from each of those, so that no single changed bit of an echo makes it. So what a terminal echoes back to the board is no request, wherever the echo begins and whatever is lost of it.
- *A plain terminal* shows for each line of the program's one line with the tag, the check, the number, the slot and the text, which reads without `smlm`.

**What stops an echoed request.** Neither the check nor the number does. The check on a loader's line keeps noise and a damaged line out; it is no secret, and whoever writes a text can compute it. The number keeps any text from standing for the loader or for a command's result (section 28, "One number for a command"), and a request with any number but the start's own is obeyed. So a text that spells a request, echoed, would be obeyed, and the byte prevents that with no rule for the writer to keep: a line that an opening cut, bytes that the console dropped behind the writer and a reset in the middle of a line leave an echo without the byte, as every echo is. For every byte on the console is a newline or comes from the firmware's one producer of lines, which writes its own words, digits and escaped text; the kernel's text is off, its record of a failure too, and no other loader of such a board speaks on that port (section 28). What is left is noise: a wire that makes this one byte, at its place, in the echo of a text made for it. The loader bounds that: the board enters its load mode, where no program runs and nothing is written without frames that carry the number and their checks, and at the load mode's deadline it starts its program again.

**What damage can still do.** A changed byte in a text line can become a newline, and what follows then reads as a line of a report, which has no check, or as the loader's line of a board that fell back, whose check a program can compute. So a program on a damaged wire can tell a reader something false about the board that the program itself runs on, at worst that it fell back, which ends `smlm run`. No change to a board rests on such a line: `smlm` writes a slot only behind the loader's checked lines and the identity that it reads there (section 28, "What `smlm` learns, and how").

### What `smlm` shows

`smlm run` shows the text of the program it loaded while it stays (section 28, "The commands"), and `smlm IMAGE` that of the apps it runs, in one way.

- *Each record is shown when it is read, as one line that begins with `smlm`'s name for the speaker.* The name is the tool's, from the image it holds: the name of the process's class, as the line of a fault has it (section 17), with the slot's number where the class has more than one slot, and the slot's number alone where `smlm` has an image and no project whose names it could use, and the image's name before it where the command line names several. The text passes the terminal sink's escaping funnel as attributed text does (root rules, "Text from untrusted sources"): the controls, a tab and a newline among them, the bidirectional overrides, the invisible format characters and bytes that are no UTF-8 are shown as escapes, and every other character as itself, for all the funnel's users. The invisible characters are Unicode's own list of those that a display ignores by default, with the separators of lines and paragraphs, and without the two marks that choose between the plain and the colored form of the character before them [O9]. The funnel takes a length, since a text can hold a zero byte. A text that was cut has `[cut]` behind it. So a program cannot begin a shown line, nor write one that reads as another speaker's or as `smlm`'s own.
- *A loss is said where it is.* `smlm` expects the number after the last it got. Where a line states a higher one, it says before that line how many lines of the program's did not arrive.
- *A number that falls is another start.* Numbers only grow while a program runs, and no record arrives twice. At a line with a lower number than expected `smlm` says that the program started again and expects zero, so what it missed of the new start is said by the same rule.
- *Only the text of the program it knows.* `smlm run` shows a record only behind the lines of a report that say whose it is: the evidence of `smlm`'s own command that section 28 states for the way of loading, and the line that names the digest it wrote. It need not wait for that report's end, since those lines carry what `smlm` itself made; the report's other facts are believed whole, as before, but for one. A person is told that the program runs ahead of its first line, so `smlm` says that when the first record comes, if the line of the app above it says that the app runs: a record whose check holds, under the lines that identify the program, is a program that spoke. Of an app that has ended by then it shows the text and the end, and does not say that it runs. Text lines ahead of the lines that identify the program are not shown and not kept, at each opening of the console and in each report anew: after a report in which those lines are damaged, the texts up to the next one are not shown and count as missing.
- *The end.* `smlm run` ends when a report says that the app has ended or was stopped (section 28). That report carried the rest of the text and the last count, so nothing remains to wait for. `smlm IMAGE` writes after its last run what each queue still holds, with its count, and the faults not yet said; there alone it waits for its standard error, and an interrupt ends that wait. A person ends the watching with Ctrl-C, which `smlm` said when it began to listen, and one line then says that the program runs on and how to stop it. A command that an interrupt ends, or `smlm run` at a board that is gone, says nothing of the lines that it did not show.

**`smlm run` stays or ends by what it was given, and not by where its words go.** With a project it stays until the program ends, an interrupt comes or nobody reads its words, at a terminal and into a pipe or a file alike; with an image alone it ends once the program runs, and shows no more of the text than came until then (section 28, "The commands"). So a script gets the same lines as a person, one that wants a program loaded and nothing else has the image for that, and one that wants the first lines ends the command or closes the pipe. MicroPython's `mpremote run` stays in the same way, whatever its output is, until the script ends [O2]. Its option to return at once has no counterpart here, since the image has that part.

**`smlm` has no buffer for text and no rule of loss of its own.** From the report that identifies the program to the end of the command, `smlm run` keeps the console open and every phase takes its lines from one reader, so none discards a line that it read. It opens the console anew only when no report came in the time it waits for one (section 28); what the console held then is lost, and counted. It writes a record as it writes its other words, and while its output takes nothing it reads nothing: a USB console fills, the firmware's writer finds no room, the queue fills, and the board counts what it then refuses; on a UART the computer's buffer overflows instead, and the numbers show it. The time in which its output takes nothing is a person's and none of the board's, so no wait of the command for a report ends by it. An interrupt ends the command meanwhile, and what the output does not take then is dropped.

**While apps run, `smlm IMAGE` writes nothing to its standard error in its loop.** One writer of its own, a thread apart from the loop, has one piece on its way: a record's line, the lines of a fault, or `smlm`'s own words about an app. When it is written the loop gives the writer the next, from each app in turn: the app's records, and a fault behind the records that the queue held when the loop saw it, by one figure for each app. A fault waits in the engine's record of its process slot, which keeps the slot's last end and the count of its faults (section 17, "What a host says of a fault"), so `smlm` holds no fault either and says those in between by their count. So a standard error that takes nothing stops no app: the queues fill and count what they refuse, and the work between two grants is bounded.

**Where.** `smlm run` writes the text where it writes its other words about the program, and `smlm IMAGE` to its standard error, since the standard output there can be a program's own stream (section 21). What is promised of a shown line holds for the lines that `smlm` writes: a terminal that policy also granted to a program as its stream is that program's to write to, between `smlm`'s lines too. The board writes no time.

### The evaluator and traces

The evaluator has no queue. A `Log.line` is an event of its run with the record as a host is shown it: the process, the text cut at the bound, and whether it was cut. The comparison of a compiled program with the evaluator observes the same in the recorder of the host's tests, where it observes the other events of a process, before the queue decides anything. So what a program said is checked whatever the queue kept and whatever a host took, and each event is bounded by the record.

The engine's trace carries no text of a program in 0.1, kept or refused: a host that enables a trace and takes no text gets none. A replay says the same records because it takes the same intakes, and they leave the engine in a replay as in a run, by the take.

## Invariants

Each check is paired with a seeded fault that it catches.

| Invariant | Why it holds | The check, and the seed it catches |
|---|---|---|
| For the same intakes a program computes and is scheduled the same, whatever became of its text | `Log.line` answers nothing, its price is fixed, its operand is tested apart from the queue, and taking is the host's work between runs | One program and schedule under a host that takes always, never and at scripted moments: equal events and fuel; an invalid operand faults alike with the queue empty and full. Seed: a price taken only when the record is kept |
| Every call has one number; a record is in the queue whole or not at all | The step counts in both cases and appends by the mailbox's one append | A small queue with scripted takes: the items' numbers and the bare counts account for every call. Seed: a count that stands still for a record not kept |
| A reader knows how many lines it lacks, also when nothing follows | Every text line states a number, a bare count follows a loss at the end, and every report states the count | Records refused in the queue, dropped in a scripted console and on a scripted wire, in the middle and as the last before silence: each loss said once, with its count. Seed: a writer without the bare count |
| A reader takes no record from a cut, joined or changed line, and none twice | The check; a record is released when its line was taken | A console opened anew at every byte of a text line, and a wire that drops every run of bytes of two lines: each record shown once or said as lost. Seeds: a reader that skips the check; a writer that releases a record when its line is made; a command that opens the console anew between two of its phases |
| A program without `Log.line` loses no memory to it | The build writes a queue only where it emits the instruction, and the queue holds its own bookkeeping | Its image states no queue; its load demand, its granted heap and its admission at a tight arena equal those under an engine without the instruction. Seed: a build that writes the queue always |
| An image with the instruction has a queue | Admission refuses the instruction in an image that states none | A forbidden sample, refused with that rule's reason |
| On the wire no byte of a text is a control byte or above ASCII | One encoder writes every text line | The encoder over every byte value and over text that spells a report: an aligned reader takes no report from it and decodes the same bytes. Seed: an encoder that lets a newline through |
| No echo of the board's bytes is a request | The request holds a byte that nothing on the board's console does | Every line of a report and of the load mode, and text of every byte value that spells a request, given to the request's reader whole, from every byte on and with every run of bytes dropped: none obeyed, and no line holds the byte. Seeds: a reader that does not compare the byte; an encoder that lets it through |
| The firmware never waits, holds no text but the line on its way, and ends every report | One writer, one line; a report carries only what the queue held at its first line | A console that never has room: passes go on with bounded work. A program that says text without end, on a console that reports by its interval: each report ends, the longest one too. Seeds: a writer that loops; a report that carries text until the queue is empty; an interval that starts a report over |
| A fault stands below the text that the queue held when its report began, and on a computer when the loop saw it | The report's order; the loop's figure for each app | A line, then a fault, on a board and on a computer: the line stands above. A program that faults in its first grant: `smlm run` ends having shown its text. Seeds: the processes written before the text; a fault handed to the writer when it is seen |
| Text leaves the engine only by the host program's doing | The take is the one way out; no trace carries text | The chokepoint check that only the take reads a queue; a host that takes none, with a trace and without: no byte of a text leaves. Seed: a trace record that copies the text |
| Text reaches a terminal only as attributed lines through `smlm`'s funnel | The decoded bytes are of the untrusted text type that only the funnel accepts | The negative compile test of the type; a text of control sequences, a newline, an override and another speaker's label, shown under its true label. Seed: a label written only where the speaker changes |

## Interfaces

- **The program's:** `Log.line : string -> unit`.
- **The image's:** the queue's size among the app's figures (`spec/image`), under a feature bit, written by the build from `spec/budget`'s one figure, and the instruction (`spec/isa`), with the admission rule that ties them: in an image without a queue the instruction is refused at its place, as an instruction that names a need the image does not state is. A new instruction changes the instruction table, and with it the minor version of every image (section 10).
- **The host's:** in `include/smlmicro.h`, the oldest item of an app's queue with the count, its release, and the mark of the count (section 14).
- **The console's:** the text line and its place in a report, and the byte that a request holds and no line of the board's does (`spec/slot`); the rule that a reader believes a line only after a newline it read.

## Failure handling

| What happens | What follows |
|---|---|
| The queue has no room for a record | It is not kept and the count grows; the program goes on unchanged, and a reader is told that one more line is missing |
| A text is longer than a record holds, or its escapes than the console's line | It is kept cut and shown as cut |
| The view that the step reads lies outside its owner, or the owner gives no bytes | The step faults with `Bounds`, as a load through such a view does, whatever the queue holds |
| The console is closed, its reader has stopped, or `smlm`'s output takes nothing | Nothing on the board waits, and no app on a computer; the queue fills and counts what it refuses |
| A console drops bytes, or a wire loses or changes them | No record is taken from a line whose check fails; the next number or count shows what is missing |
| A line inside a report cannot be read, a text line among them | The report states nothing and its facts come with the next one (section 28); the records of its other text lines stand |
| An image has the instruction and no queue, or a queue outside the format's range | Refused at admission with nothing reserved (section 10) |

## Security

An image is untrusted, and so is everything a board says to a computer (root rules, "Untrusted input").

- **Authority.** Text leaves an app only into its own queue, and leaves the engine only where the host program takes it. No image names a destination, no step calls out, and no trace carries text. This narrows two commitments, by the owner's decision (section 20): that what an app computed reaches its host only on a bound route (section 10), and that no text of an image reaches a board's console (section 28). A process can say whatever it can read; a host that must not let that out takes no text.
- **What a program can do with `Log.line`:** fill its own queue, at its own cost in fuel, and have lines shown under its own name. It cannot make the firmware or another app wait, write a line of the protocol on an undamaged wire, begin a shown line, send a control sequence to a terminal, or get an answer or an input.
- **Between apps:** a queue is inside its app's reservation, the step is paid by the process that speaks, and `smlm` on a computer serves the apps in turn and stops none for its output, an app's fault included. The ready-made firmware has one app; how a firmware of several shares its console is that firmware's contract.
- **Toward the computer:** `smlm` treats a text line as bytes from a peer. Its reader bounds a line's length, takes no record from a line whose check fails or that holds an escape it does not know, and shows no text of a program it has not identified or of an earlier load.
- **Residuals:** a false line of a report on a damaged wire, and a restart where a wire's noise makes the request's byte in the echo of a text ("The wire"); a reset that no report shows ("Risks and open questions").

## Verification

Beside the cases and seeds of "Invariants":

| Case | Seed |
|---|---|
| A program of two processes that say lines, a long one and an empty one among them: the events of the engine in the host's recorder, at every fuel count and with a collection at every reservation, equal the evaluator's | A step that records the wrong process, one byte too few, or a cut between the bytes of a character |
| `spec/slot`'s cases for the text line and its place in a report, which the readers' and the writer's fuzz targets take; each reader, started in the middle of a text line whose rest reads as an identity line, takes nothing from it | A reader that takes its first bytes for a line, or a text line where the report's order has none |
| Text ahead of the lines that identify the program is not shown; a second load of the same image shows nothing of the first start; at a number that falls `smlm` says another start and what it missed of it | A reader that goes by the digest alone |
| An output that takes nothing: `smlm run` reads nothing more, and shows the board's count of what it refused once the output takes text again; the wait for a report is no shorter for it; an interrupt ends it meanwhile | A reader that reads on and drops; a clock that runs on |
| Two apps on a computer that say lines without end, one of which also faults and starts again: each has a record shown in every round; with a standard error that takes nothing both run on, their queues count what they refuse, and the faults in between are said by their count. After the last run the queues' rest is written, and an interrupt ends the wait for it. The writer's hand-over also runs under ThreadSanitizer | A loop that drains the first queue before the second; a write in the loop that waits, a fault's too; an end that leaves a queue's rest unwritten |
| On a board whose console can tell an opening: the port closed for a time and opened, the first lines after the start shown and then the count of the rest; on every board the example's lines | None: a board check confirms what the host cases prove |

The counting tests are those of "Costs". Each status that `smlm` shows of text, lines that did not arrive, a cut text and another start, has a test (root rules, "Never fabricate").

## Costs

For one `Log.line` of a text of n bytes that is kept and read:

| Where | Work | Least possible |
|---|---|---|
| The step | One copy of the n bytes into the queue, beside three words of the record; no allocation. A record that is not kept is not copied | One copy: the text must leave memory that a collection can move and a process's end frees |
| The firmware | The encoding from the queue into the writer's line, with the check, and that line into the console's transmit buffer; a console opened anew repeats one line | One pass. The second pays for one writer and one line for every kind of line, which costs no memory |
| The wire | The text, more for each byte that is escaped, and the line's tag, check, number, slot and newline | n |
| `smlm` | One pass for the check, one that holds the line to its form and one that decodes it, one pass of the funnel | The same |

A counting test fails when the step copies a kept record more than once or allocates, and when the firmware's writer passes over a byte more than twice between the queue and the console's writer.

**A report with text** is longer by what the queue held, at most a full queue with every byte escaped, and a reader waits that much longer for its end. `spec/slot` derives the longest report, and with it the time that it takes at the console's slowest rate, some 1.2 s. `smlm` gives a report the time of two such and of the interval between them, since it may begin to listen just behind the first line of one. A text outside ASCII takes four bytes of the line for each of its own, so a board's console cuts it sooner than a computer does.

**Memory.** The queue's bytes and all its bookkeeping, the mailbox's words, the count and what the host was told, are in the app's reservation, and so come out of the shared heap of a program that states no sizes. The figure, about half a kilobyte, is `spec/budget`'s and rests on no measurement yet. A program that says nothing has no queue and is to pay nothing else: no word in the engine's record of an app or in an app's health. A firmware gains no static memory: the count at a report's beginning lies with the queue too, 8 bytes of the app that speaks.

**What every firmware pays.** The step, the take, and the writer's text lines with their check are code in every firmware. By the RP2040's placement rule as it stands the step lies in RAM, since the engine's run reaches it, beside the mailbox's append that is there already; the take and the writer run between two grants and stay in flash. Linked into the ready-made firmwares, the step costs 208 bytes of RAM, the figure of the queue among an app's sizes 8 of the stack's bound, and the rest 2.7 KB of flash by the probe. The margin above the promised arena has that, and some 700 bytes stay of it. The RP2350's firmware has the bytes, and the nRF54L15's gains no static RAM. An app that says nothing has the same engine tables, load demand and granted heap as without the feature, and no other instruction takes a cycle more. The instruction is committed to while the promise holds, as the link of the firmwares with the step in them shows (tracker `text_step_cost_on_rp2040`).

What the program pays to make the text is section 4's: `Int.toString` is one allocation, and each `^` one allocation and one copy of both operands.

## Alternatives considered

**What a person writes.** Three forms were weighed for the line that shows a sensor's value: a text made on the board, `Log.line ("chip " ^ degrees t)`; an event of an identifier and binary arguments that a computer formats, as defmt does [O5]; and a function over a list of parts, `[Text "chip ", Int t]`. The first is chosen: it needs one instruction, a person says text at the rate at which a person reads, and the conversions exist. The second is the cheapest on the board and on the wire and the dearest elsewhere: nothing of it reads in a plain terminal, and its formatter would be a second implementation of the Basis's text of numbers, in C, held to the first by tests alone. It is the tool for a product that logs thousands of events a second, which no case of 0.1 has, and it can be added over the same queue and numbers (plan, "After 0.1"). The third pays the first form's costs and the list's.

**A stream of text, cut into lines at the program's newlines.** Rejected for one call, one line. A stream lets a program build a line from several calls and say a text of any length. It needs a position for every byte, records taken in part, a line continued over several of the console's, and in the reader an unfinished line for every speaker. Each has a failure of its own: a text without a newline is never shown, a line joined across a loss or across two processes that held one slot shows a value that nobody said, and a fault stands ahead of the unfinished line before it. None exists when a call is a line. What is given up is a line built from several calls, which `^` builds as well, and a text longer than a line.

**A newline inside a text starts another line.** Rejected. One call would then make as many lines as its data holds, and an empty one after a newline at the end. Shown as `\n`, a newline costs nothing: the funnel escapes it in attributed text already.

**The name `print`.** Not taken. SML's `print` writes to the standard output and flushes [O1], and an SML programmer relies on more of it than its type: that `print "a"; print "b\n"` is one line; that a long string is written whole; that the text arrives unchanged, where here it is escaped and labeled; that it shares its stream and its order with the program's other output; and that `val _ = print "starting\n"` at the top level works. The root rule "familiar only where true" gives an operation whose model differs a name of its own. Users of MicroPython, CircuitPython and Espruino may look for the word [O2] [O3] [O4]; the refusal of `print` names `Log.line`.

**Waiting for the reader.** Rejected. A program that can wait for its reader stops when the reader does [O2] [O5], and a wait would be an intake, since a replay would have to know when room came.

**A report first, and the text behind it.** Rejected. It shows a fault above the last line that the faulted process said, unless `smlm` holds the fault back until the text has come, with a time after which it gives up and a comparison at the end. The order in the report costs the writer one figure and `smlm` nothing. The text ahead of the whole report would order as well, but a reader that opens the console would get text before it knows whose.

**A mark of the cut in the record, and the end of the last character found by the step.** Rejected. Both are work of the step, whose code lies in RAM on the RP2040: 80 bytes of every program's memory, for what the one byte more says as well.

**The record's bound derived from the line.** Rejected. The line has room for 117 bytes of plain text, and a bound that follows it would change with a field of the console's line, on every target, a computer that has no such line included. `spec/slot` refuses a line that has no room for the bound.

**Losing the oldest record.** Rejected for 0.1; Zephyr's default [O7]. It shows a late reader the newest text, at the costs that "Records, the queue and numbers" names (tracker `text_ring_keeps_oldest`).

**A key in the project file for the queue's size.** Left out. No case needs to tune it, and a key brings a range, a default and a note for a key that nothing uses.

**The console as a device of the kind `Stream.writer`** (section 13), for which no port has a driver, a computer's included. Rejected: the device would be named in the project file and handed to every function that speaks, each send answers `Busy`, a driver's buffer is static storage that every program would pay for, and a writer's room is a state of the reader that the program can see.

**A need in the project file that policy binds**, a line by which an app asks for a destination for its text. Not taken: the queue in the image already says that the program speaks, and the line would add one more thing for a first program to get wrong and no decision that the host lacks.

**An end on the text line that no request has, sent behind every text line that the writer begins.** Rejected for the byte in the request. The end is a rule that the writer must keep, and the writer does not have the last word: a console drops bytes that it had taken, and a reset comes in the middle of a line. The byte is a fact of what the board sends, for one constant of `spec/slot`, one comparison in the request's reader and one byte that `smlm` writes. It makes one line of the loader no printable text and changes the slot's format, which no release has fixed.

**A number of the start in every report, and a time on every record.** Left out. The first needs a count kept in flash, which section 28 keeps out, or a random number at each start, where a number that falls shows nearly all resets for nothing. The second is bytes in the queue and on the wire for every record.

## Risks and open questions

**Decided by the owner** (section 20): the name, with one call as one line; that text reaches the person with no line in the project file, by the host program's policy; and text alone in 0.1.

**Open.**

- *The queue's size* waits for a board (tracker `text_ring_default_unmeasured`). The price and the record's bound stand: on a Pico the longest append takes 2,783 cycles from a text in the flash and 1,305 from one in the heap, 232 and 109 for each of its 12 units, below the row `LI` of the bring-up slice (`records:measurements/2026-12-31-longest-load-and-steps-on-a-pico.md@7e309b8`).
- *A fault in its exact place among the text.* Each process is read when its own line of a report is made, so a process that says a line after the report's first line and faults before its own has its fault above that line. And a report states the last end of a slot and not its moment, so what the process that started again, or another, said before the report stands above the fault's line too. Neither is settled until a person is seen to be misled (tracker `text_fault_in_place`).
- *Who spoke, as far as it is said.* A record names a process slot, and `smlm` the slot's class. Two processes that held one slot one after the other speak under one name; the report's line of the first one's end tells them apart. And a board that resets where no report shows it, behind a bridge that stays open with the new start's report lost, is seen as a new start only when a number falls: if the new start has by then said more than `smlm` had shown, `smlm` counts a loss where a start was. The texts and their names are right in both cases (tracker `text_speaker_and_unseen_reset`).
- *Hearing a board without loading it.* `smlm run` is the only command that stays, and it loads (tracker `smlm_listen_without_loading`).
