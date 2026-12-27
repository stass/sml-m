# 39 What a program says to the person at the computer

## Decisions every reader needs

- **A program says a text with `Log.text`, from any function, and never waits for a reader.** `Log.text : string -> unit` is one step that puts the text into a ring of its app's own memory and returns. It answers nothing, and its price in fuel is fixed by the text's length and the ring's size, never by how full the ring is. Given the same intakes a program computes the same and is scheduled the same whatever became of its text (section 11).
- **Every byte that an app says has a position, and a reader sees what it is missing.** The app counts the bytes it has said since it was loaded. A text is kept whole in the ring with the position of its first byte, or not kept; either way the count moves on. Each line that carries text to a reader states its position, so a gap between two lines is a loss, wherever the bytes were lost: in the ring, in a console's buffer, on the wire or in the reader. Nothing else reports a loss.
- **The text waits in the app's own memory, and only an app that says anything has a ring.** The image states the ring's size. A program without `Log.text` reserves none. A firmware gains no buffer for text: its lines are made in the one line that the report's writer already holds.
- **The engine hands text to nobody; the host program takes it, by its own policy.** The ring is the app's. Whether text leaves the engine is decided by the host program and by nothing in an image: the ready-made firmware carries it on its console, `smlm` on a computer shows it as a diagnostic, a replay shows none unless asked, and a product's firmware takes none unless its author has it take some.
- **On the wire a text is the last field of a line that the firmware began, and no byte of it is a control byte.** Text lines are a kind of `spec/slot`'s, cut at each newline of the program's and at the line's bound, with every byte outside printable ASCII written as an escape. A report that is due goes out first, and states the app's position, so a reader knows which text belongs before the report's news and whether it has all of it.
- **Text is made on the board, by the Basis's own conversions.** `Int.toString` and the rest of section 4 give the same bytes on a board, on a computer and in the evaluator, so no tool formats a value a second time.

## Context and requirements

With `smlm run` a person puts a program on a board (section 28) and cannot see one value of it. A program that reads a sensor shows what it read only by an LED, and a mistake in a formula is found by reasoning alone. People who use MicroPython and CircuitPython print a sensor's value in their first hour and find their mistakes that way; the study of the first hour names the console as what a person looks at (`records:research/2026-12-24-first-hour-with-a-board.md@b2c50c8`).

What is given:

- Text exists on a board. `string` is immutable validated UTF-8, `^` and `concat` join texts, every integer structure has SML's `toString`, and `Real` and `F32` have `toString` and `fmt` (section 4, "Basis"). They are SMLMicro code over the operations of section 9, so they give the same bytes on every target and in the evaluator.
- Section 28 has settled how a program's bytes stand on a board's console: as the last field of lines of a kind of their own, cut at each newline of the program's and at the line's bound, with a report that is due going out before them ("The loader over a serial port"). This section fills that in.
- The ready-made firmware's loop does bounded work in each pass: one grant of the engine and at most one report. Its one writer makes a line at a time and hands it to the console as the console has room; no writer of it waits. The running firmware reads nothing from the computer but a request to enter a loader (section 28).
- The firmwares promise programs an arena, and the RP2040's stand 8 to 72 bytes above their promise (tracker `rp2040_ready_at_its_floor`). On that chip the interpreter's steps lie in RAM (section 23). A byte of RAM that a firmware gains is a byte that every program loses, whether it says anything or not.
- A log record is a process event (section 17, "Process events and the evaluator"): a trace carries it, and the comparison with the evaluator covers it.
- What an app computed reaches its host only as a message on a bound route, a program's output on a computer is a console stream that policy binds, and no authority is ambient (sections 10 and 21). No text of an image reaches a board's console (section 28, "Invariants"). This section changes the first and the last, which is the owner's to allow ("Risks and open questions").

The requirements, each with what breaks without it:

| Requirement | Without it |
|---|---|
| One short line of a program shows a text and a value, from any function | A person threads a device through every function to see one number, and does not |
| The same line works on every board with a console, under `smlm` on a computer and in the evaluator | A program is debugged on the computer with one tool and on the board with none |
| A program never waits for a reader | A lamp that says its readings stops when the cable is pulled, or runs at the speed of a terminal |
| A reader knows what it did not get | A person reasons from lines that are not all the lines |
| No text of a program can be taken for a line of the console's protocol, be obeyed by the firmware, or change a terminal | A program states that another program runs, asks for the loader, or hides what `smlm` said |
| Where text goes is the host program's decision | An image sends what it can read to a place nobody granted it |
| A program that says nothing reserves nothing | Every blink loses memory for a feature it does not use |

Left out, since the case needs none of them: text over Bluetooth, text kept across a reset or in flash, a level or a filter on text, input from the person to the program, a time written by the board, an exact place of a fault among the text, and events with binary arguments that a computer formats ("Alternatives considered").

### What other systems do

Each is read at a pinned release (appendix C, "What a program says").

| System | With a reader that keeps up | With a slow reader | With no reader |
|---|---|---|---|
| SML's Basis [O1] | `print s` writes `s` to the standard output and flushes it | The stream's doing, which the Basis leaves to it: a write to a pipe or a terminal waits | The same |
| MicroPython on USB [O2] | Written | It waits up to a time limit for each part, then gives up the rest of the text and says nothing | Written into the USB buffer without waiting |
| CircuitPython on USB [O3] | Written | It waits until all is written | Nothing is written, and nothing says so |
| Espruino [O4] | Written | It waits while the transmit buffer is full; from an interrupt it drops and sets an error flag | The USB buffer is cleared when the cable is found gone |
| defmt over RTT [O5] | A frame of an identifier and binary arguments, formatted at the computer | Blocking mode, which the probe selects: it waits, and "may block forever" if the probe leaves. Otherwise the frame is cut | Cut |
| rtt-target [O6] | Written | By the channel's mode: the whole write skipped, cut to what fits, or waited for | The same |
| Zephyr's deferred logging [O7] | Queued, written later by a thread | The oldest message is dropped, or the new one by configuration; a backend is told the number dropped | The same |
| Erlang's `io` and `logger` [O8] | `io` sends a request and takes a reply; `logger` sends without waiting | `logger` makes the sender wait past one queue length, drops new events past a second and says in the log when it starts and stops dropping | The same |

Two things follow. A system that waits has a case in which the program stops for a reader that has stopped or gone: CircuitPython and defmt's blocking mode wait without limit, and MicroPython bounds the wait by time. And the systems that drop mostly do not say so; Zephyr and Erlang's `logger` do, with a count or a notice. Only defmt formats at the computer: it buys small frames at the price of a decoder that must have the program's file.

## Overview

### The surface

A program says a text from any function, with no device in its hands:

```sml
fun loop (sensor, inbox) =
  case Process.receive inbox of
    Tick => ( Log.text ("temperature " ^ Int.toString (Temperature.read sensor) ^ "\n")
            ; loop (sensor, inbox) )
```

`Log.text` is a diagnostic: what a program says to whoever develops it. The texts of a process reach a reader in the order in which it said them, and a newline of the program's ends a line. It is not SML's `print`, and does not take its name, because it does not do what that name promises ("Alternatives considered"): it returns before anything is written, it can lose text, it goes where the host program sends diagnostics and not to the standard output, and what is shown is escaped and labeled. `print` stays refused, with a diagnostic that names `Log.text`. The name is the owner's ("Risks and open questions").

`Log.text` at the top level of a program is refused, as every operation is whose effect depends on the moment (section 4, "Static and dynamic rules"): a top-level value is computed by the build.

### The text ring and positions

An app whose program holds a `Log.text` has one **text ring**. It lies in the app's reservation and is one of the app's sizes (section 12, "Manifest"): the image states its bytes, the build writes a default where the project file states none, and the shared heap is what the settled sizes, the ring among them, leave. A program in which the build finds no `Log.text` gets no ring, and a figure that its project file states is then unused, which the build says. The key, its range and its default are `spec/budget`'s.

The app has a **position**: the count of the bytes it has said since it was loaded, kept or not. `Log.text` is one instruction, which `spec/isa` states. It tests its operand as every instruction that reads a view does (section 7, "Two bounds"; section 9), before and apart from anything of the ring, so an invalid operand faults the same whatever the ring holds. Then, for a text of n bytes, it looks at the room that the ring has left. A text that fits is copied in whole, with the number of the process slot that said it and the position of its first byte. A text that does not fit, or that is longer than the ring itself, is not kept. In both cases the position grows by n. An empty text does nothing.

So the ring holds whole texts in the order in which they were said, each with its position, and a gap between the end of one and the position of the next is exactly the bytes that were said and not kept. There is no record of a loss and no count to carry: the positions are the account. A position that passes its greatest value starts again from zero, and a reader computes gaps within that range; `spec/slot` states it.

The newest text is the one not kept, not the oldest. Making room for the newest would remove whole texts from the front, work that grows with what is removed, in a step whose work must be bounded; and the words that a program says in the second after it starts are the ones that `smlm run` must not miss, since it opens the console only after the board has come back. A person who attaches late reads what the ring kept, then learns how much it could not, then reads what is said from then on.

The ring belongs to the app and not to a process: a text outlives the process that said it, so the last line of a process that then faults is still there to read, and it outlives the app's end for as long as the engine does.

### The price, and what a reader can change

The step is priced by the bytes it can copy at most: the text's length, up to the ring's size. Both are known before the step runs, and neither is a state of the ring. The price is taken whether the text is kept or not. So for the same intakes a program spends the same fuel, gets the same turns and computes the same values whatever the host does with its text (section 11).

That is a statement about intakes, not about time. Copying a text takes longer than not copying it, and a firmware that writes lines does work that one with a closed console does not, so the moment of the next observation can differ, as it differs with every interrupt. A program that reads the clock can see that; it cannot see more, since `Log.text` answers nothing. What the design promises beyond section 11's determinism is the operational rule: no step and no pass of the firmware waits for a reader.

The step's work is bounded by the ring's size, which `spec/budget` bounds so that one copy stays inside the work that one unit may do (section 16). The step allocates nothing and never collects.

`Log.text` is a process event (section 17): in a trace build the trace carries it with its text, and the comparison with the evaluator is over these events. So what a program said is checked in full, whatever the ring kept and whatever a host took. A replay says the same texts because it takes the same intakes; what a host did with them in the recorded run is no part of the trace.

### Who takes the text

The engine gives text to nobody. One interface of `include/smlmicro.h` lends the host program the oldest text of an app's ring, with its process slot and its position, and the host says how many of its bytes it used; the rest is lent again. Bytes that the host used are gone from the ring, and no byte is given up twice. The interface is called on the engine thread between two runs, as every call but the two of an interrupt handler is (section 14), so a take and a `Log.text` never run at once. Taking is the host's work and costs no app any fuel. `smlm_health_app` gives the app's position and the bytes of it that the ring did not keep.

**Where text goes is host policy.** An image that states a ring says that its program speaks. Nothing in an image says to whom. The host program decides, as it decides every grant (section 21):

| Host program | Policy |
|---|---|
| The ready-made firmware | Carries its app's text on the console. It is a firmware for development, whose policy already lets any app name any entry of the board (section 13) |
| `smlm IMAGE` on a computer | Shows the text of the images that its command line names, as diagnostics on its standard error. It shows none under a schedule unless its command line asks |
| A product's firmware, or a program that embeds the runtime | Takes none unless its author has it take some. The ring then fills and nothing leaves the engine |

This is a second way for what an app computed to reach its host, beside a message on a bound route (section 10). It differs from a console stream of section 21 in that the program holds no device for it and cannot choose its destination, learn of its fate or wait on it.

### What the ready-made firmware does

The firmware's one writer of console lines makes the program's lines too (section 28). A **text line** opens with the firmware's tag and carries the process slot, the position of its first byte of text, and as its last field the text: the bytes of one text up to and including a newline of the program's, or up to the line's bound or the text's end. So one line of a program is one line of the console where it fits, and a longer one continues on the next text line. In each pass of the loop, after the engine's grant, the writer goes on as far as the console has room and no further.

- *A report goes first.* A report that is due is written before any text line, as section 28 states, and no text line stands inside a report. After a start the firmware's first lines are a report, so a reader learns which program it hears before it hears it. A report states the app's position as it was when the report's first facts were read. The report never waits for text, and a program that says text without end delays it by at most the line that is on its way.
- *The bytes of a text leave the ring when the console has taken their line whole.* Until then they are only lent. So the firmware holds no text but the line on its way, in memory it already has, and a console that is opened anew starts that line again.
- *What a console drops, the positions show.* A console's buffer can be cleared at a closing or an opening, and a transfer can be cut, as the ports' consoles do for a report, whose lines are sent again. The firmware does not learn of it and does not need to: the next line a reader gets states a later position than the reader expects.
- *A console that is known to be closed is given nothing.* The writer hands out lines only while the console is open, where the firmware can tell, as on USB. The text stays in the ring, the ring fills, and what is said meanwhile is not kept. A UART sends at its rate whether or not anybody listens, so there the ring drains to nobody; a reader who attaches later sees from the first position it gets how much was said before.
- *While a program is loaded there is no text.* The slot is written only while no engine exists (section 28). Text that is in the ring when the board resets is gone with the program, and the positions of the next start begin again, behind a report that says which start it is.

### The wire

`spec/slot` states the text line, its fields, its bound and its escapes, and the app line's position. This section states what they must achieve.

- *No byte of a program is a control byte or a byte of the protocol's own.* The text field carries printable ASCII as itself, the backslash excepted, and every other byte as an escape. The program's newline is the end of the line's text and is written as a field, never as a byte of the program's. So the console's stream stays printable ASCII and newlines, as the report's lines are.
- *A line begins with the firmware's word, and a reader believes a line only after a newline that it read itself.* That holds for every reader, each time it is started: the reader of single lines and the reader of reports alike. Whoever opens the console in the middle of a text line reads the rest of that line first, and those bytes are a program's.
- *Nothing that the board sends can be a request.* The firmware obeys one line from the computer, the request to enter the loader (section 28). `spec/slot` gives that line a byte that no line of the board's holds, which is possible because the board's lines are printable ASCII and newlines alone. So what a terminal echoes back to the board, whole lines or a line cut anywhere, a program's text among it, is never a request, and the argument no longer rests on the echo keeping the firmware's tag.
- *What a person sees in a plain terminal* is the protocol's lines: the report, and for each line that the program said one line with the tag, the slot, the position and the text. It reads without `smlm`.

**What damage can do.** `spec/slot`'s lines carry no check. A wire that damages bytes can turn a byte of a program's text into a newline, and what follows then reads as a line: of a report, an identity, or a text at another position. A reader can therefore be told something false by a program on a damaged wire, about the board that the program itself runs on. What does not rest on such a line is every change to a board: `smlm` writes a slot only behind the loader's own checked lines and the identity it reads there (section 28, "What `smlm` learns, and how"), and a command's result rests on the evidence that section 28 states for each way of loading. Alignment, which the newline rule gives, is not integrity, and this section claims none.

### What `smlm` shows

`smlm run` shows the text of the program it loaded while it stays (section 28, "The commands"), and `smlm IMAGE` shows the text of the apps it runs. Both show it one way.

- *Each line of a program is shown as a line of its own, begun with `smlm`'s name for the speaker.* The name is the tool's, from the image it holds, worded as the process of a fault is (section 28). The text behind it passes the terminal sink's escaping funnel as attributed text does (root rules, "Text from untrusted sources"): every byte outside printable ASCII is shown as an escape, a tab among them, and a newline ends the shown line. A program therefore cannot begin a shown line, so it cannot write a line that reads as another speaker's or as `smlm`'s own. The funnel takes a length, since a text can hold a zero byte.
- *A line is shown when it is whole.* `smlm` holds each speaker's unfinished line, up to the line's bound, until its newline comes; a line longer than the bound is shown in parts, each marked as continued. A text without a newline is therefore shown when the newline follows.
- *A gap is said where it is.* Where a line's position is past what `smlm` expects, it says how many bytes of the program's text it did not get, before the line. A line at a position that it has shown already, as after a console was opened anew, is not shown twice.
- *Only the text of the program it knows.* `smlm run` shows text only behind a whole report that carries the evidence of its own command (section 28) and names the digest it wrote. Text lines before that report are not shown and not kept; they are of an earlier start or of a program it cannot name.
- *A report's news is shown after the text that was said before it.* A report states the app's position. `smlm` shows what the report adds, a fault's line among it, once it has shown the text below that position, or knows from a later line that it will not come, or a stated time has passed. So a person reads the last line that a process said above the line of its fault. Two cases remain that order does not settle: section 28 reads each process when its own line is made, so a fault that happens while a report is written can be stated ahead of that process's last texts; and what a process said after it started again can stand above the fault's line. "Risks and open questions" has what would settle them.
- *The end.* `smlm run` ends when a report says that the app has ended or was stopped (section 28). That report states the app's last position, so `smlm` knows whether it has everything. It waits a stated time for the rest, then says how many bytes it did not get.

**`smlm` never waits on its own output either.** It reads the console all the time from the report on that identifies the program: one reader owns the console for the rest of the command, and no phase of the command discards a line that another needed. What its output stream does not take, it keeps up to a bound, then drops whole lines and says how many bytes, as a gap. On a computer, where the engine and the output are in one program, it takes from a ring only what its output accepted, so the ring is the one buffer there and a stalled terminal stops no app.

**Where.** `smlm run` writes the text where it writes its other words about the program. `smlm IMAGE` writes it to its standard error, since the standard output there can be a program's own stream (section 21).

**The time.** The board writes no time. The computer's clock says when a line was received, which is not when it was said: a text can wait behind a report or in a full buffer.

### The evaluator

The evaluator has no ring. A `Log.text` is a process event of its run, as of the engine's (section 17), so the texts that a program says, with their processes and their order among each process's other events, are part of what the two are compared on. The ring, the positions that are not kept, and what a host shows are the runtime's own, with tests of their own.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| For the same intakes, what a program computes and how it is scheduled do not depend on what became of its text | `Log.text` answers nothing; its price reads the text's length and the ring's size; its operand is tested apart from the ring; taking is the host's work between runs | A price, a result or a fault that reads the room left | One program under one schedule with a host that takes always, never, and at scripted moments: equal traces and fuel; an invalid operand faults alike with the ring empty and full |
| Every byte said has one position; a text is in the ring whole or not at all; no byte is given up twice | The step adds the length to the position in both cases and copies whole; the take releases what the host used, once | Copying what fits; a position that moves only when a text is kept | A small ring with scripted takes: the positions of what is lent, and the gaps between, account for every byte said |
| A reader that has two text lines knows how many bytes it lacks between them | Each line states its position, wherever bytes were lost | A line without its position; a position that restarts without a report | Lines dropped in the ring, in a scripted console, on a scripted wire and in `smlm`: each gap shown with the right count; a repeated line shown once |
| A program without `Log.text` has no ring, no instruction of it and no added reservation | The build writes a ring only where it emits the instruction | A default written for every app | The image built with and without the unused key is the same, and states no ring |
| An image with the instruction has a ring | Admission refuses the instruction in an image that states none | A step that must decide what to do with no ring | A forbidden sample, refused with that rule's reason |
| No byte of a text is a control byte or a byte above ASCII on the wire, and a text ends no line but its own | One encoder writes every text line | A second writer; a byte passed through | The encoder over every byte value and over text that spells a report: an aligned reader takes no report from it and decodes the same bytes |
| Nothing the board sends is a request | A request holds a byte that the board's lines never hold | A request of printable ASCII alone | Every line of a report and of text, echoed whole and from every cut: the request reader obeys none |
| The firmware never waits and holds no text but the one line on its way | One writer, one line; a text's bytes stay the ring's until their line is taken; a report is never held for text | A writer that loops; a second line; text written before a due report | A console that never has room: passes go on with bounded work; a program that says text without end: a due report comes within a line |
| Text leaves the engine only by the host program's doing | The engine has no call that sends text; the take is the one way out | A port function that the step calls | The chokepoint check: only the take reads a ring |
| Text reaches a terminal only as attributed lines through `smlm`'s funnel | The decoded bytes are of the untrusted text type that only the funnel accepts | A direct write of decoded bytes; text shown before its label | The negative compile test of the type; a text of control sequences, of newlines and of another speaker's label, each shown under its true label |

## Interfaces

- **The program's:** `Log.text : string -> unit`.
- **The project file's:** one key under `[app]` for the ring's size, beside the app's other figures (section 12, "Manifest"); `spec/budget` states its range and default.
- **The image's:** the ring's size among the app's figures (`spec/image`), and the instruction (`spec/isa`), with the admission rule that ties them. A new instruction changes the instruction table, and with it the minor version of every image (section 10).
- **The host's:** the take of an app's text in `include/smlmicro.h`; the app's position and the bytes not kept in `smlm_health_app` (section 14).
- **The console's:** the text line, the position on the app's line of a report, and the request's byte that the board never sends (`spec/slot`); the rule that a reader believes a line only after a newline it read.

## Failure handling

| What happens | What follows |
|---|---|
| The ring has too little room for a text, or the text is longer than the ring | The text is not kept; the position moves on; the program goes on unchanged. A reader sees the gap |
| The operand of the step is no valid view | The step faults as any instruction on such an operand does, whatever the ring holds (section 7) |
| The console is closed, or its reader has stopped | The firmware writes nothing and waits for nothing; the ring fills |
| A console drops bytes that it had accepted | The next line's position shows the gap |
| The process that said a text ends or faults | Its text stays in the ring and is shown |
| The app ends or is stopped by an escalation | The report that says so states the last position; `smlm run` waits a stated time for the text below it and says what it did not get |
| The board resets or loses power | The ring's content is gone with the program. The next start's report comes before its text, and positions begin again |
| `smlm` is interrupted | It sends nothing; the program runs on |
| `smlm`'s output does not take text in time | `smlm` goes on reading, drops whole lines past a bound and says the bytes as a gap |
| A text line that `smlm` cannot decode, or a position that makes no sense | `smlm` says that a line of the program's text was damaged and shows nothing of it; it never guesses a text |
| An image states a ring outside the format's range, or has the instruction and no ring | Refused at admission, as every malformed image is, with nothing reserved (section 10) |

## Security

An image is untrusted, and so is everything a board says to a computer (root rules, "Untrusted input").

- **Authority.** Text leaves an app only into its own ring, and leaves the engine only where the host program takes it. No image names a destination, and no step calls out. This narrows two commitments, which the owner decides: that what an app computed reaches its host only on a bound route (section 10), and that no text of an image reaches a board's console (section 28). A process can say whatever it can read; a host that must not let that out takes no text.
- **What a program can do with `Log.text`:** fill its own ring, at its own cost in fuel, and have lines shown under its own name to whoever reads its host's diagnostics. It cannot make the firmware or another app wait, cannot write a line of the protocol on an undamaged wire, cannot have the firmware obey anything, cannot begin a shown line or send a control sequence to a terminal, and learns nothing from the computer.
- **Between apps:** a ring is inside its app's reservation, and the step is paid from the fuel of the process that says the text. How a firmware of several apps shares its console among their rings is that firmware's contract; the ready-made firmware has one app, and this section states none for others.
- **Toward the computer:** `smlm` treats a text line as bytes from a peer. Its reader bounds a line's length, refuses an escape it does not know, keeps a bounded amount of unfinished lines and of output, and holds no text of a program it has not identified.
- **No byte of an earlier program is shown.** The ring is lent only what `Log.text` wrote since the load that made it.
- **Residual:** on a wire that damages bytes a program can make a reader take a false line ("What damage can do").

## Verification

Each passing case is paired with a seeded fault that it catches.

| Case | Seed |
|---|---|
| A program of two processes that say texts: the process events of the engine, at every fuel count and with a collection at every reservation, equal the evaluator's | A step that records the wrong process or one byte too few |
| One program and schedule under a host that takes always, never and at scripted moments: equal fuel and decisions; an invalid operand faults alike with the ring empty and full | A price taken only when the text is kept; an operand tested only when it is copied |
| A small ring with scripted takes: the positions lent and the gaps account for every byte said; no text is in the ring in part | A step that keeps what fits; a position that stands still for a text not kept |
| The image of a program without `Log.text` states no ring, with and without the key in its file | A build that writes the default ring always |
| The forbidden sample: the instruction in an image that states no ring | The admission rule removed |
| `spec/slot`'s cases for the text line and the position of the app's line; the readers' and the writer's fuzz targets take them; the encoder over every byte value | An encoder that lets a newline through: an aligned reader accepts a report that a text spelled |
| Each reader, started in the middle of a text line whose rest reads as an identity line, takes nothing from it | A reader that takes its first bytes for a line |
| Every line of the board's, echoed to the request reader whole and from every cut: none is obeyed | A request of printable ASCII alone |
| A console that never has room: passes go on, each with bounded work; a console opened anew in the middle of a text line: no byte is missing behind the opening and none is shown twice; a program that says text without end: a due report within a line | A writer that waits for room; bytes given up when their line was made; text written before a due report |
| Bytes dropped in a scripted console and on a scripted wire: `smlm` says each gap with its count | A reader that ignores positions |
| A text, then a fault: the text is shown above the fault's line; a text, then the app's end: `smlm run` ends having shown it, or says the bytes it lacks | News of a report shown on arrival; an end that does not compare positions |
| Text before the report of the command: not shown; a second load of the same image: nothing of the first start shown | A reader that goes by the digest alone |
| `smlm`'s display: control characters, an override, invalid UTF-8, a tab, a newline and another speaker's label inside a text, each shown under the true label | A direct write of decoded bytes, which the type refuses to compile; a label written only where the speaker changes |
| An output that takes nothing: `smlm` reads on and says the gap; on a computer no app stops | A blocking write of text |
| A replay under a schedule shows no text unless asked | A take in the replay's loop |
| On each board with a console that can tell an opening: the port closed for a time and opened, a gap with the right count; on every board the example's lines seen by `smlm run` | None: a board check confirms what the host cases prove |

The counting tests are the copies and the allocations of "Costs", each naming the boundary it counts. A status that `smlm` shows of text, a gap, a damaged line and an end with bytes lacking, has a test each (root rules, "Never fabricate").

## Costs

For one `Log.text` of a text of n bytes that is kept and read:

| Where | Work | Least possible |
|---|---|---|
| The step | One copy of the n bytes from the process's memory into the ring; no allocation | One copy: the text must leave memory that a collection can move and a process's end frees. A text that is not kept is not copied |
| The firmware | The encoding from the ring into the writer's line, and that line, which escapes can make longer than n, into the console's transmit buffer; a console opened anew repeats one line; a port may copy once more into its own transfer | One pass. The second pays for having one writer and one line for every kind of line, which costs no memory |
| The wire | The text, more for each byte that is escaped, and the tag, the slot, the position and the newline of each line | n |
| `smlm` | One decode, one pass of the funnel, and the hold of an unfinished line | The same |

A counting test fails when the step copies a kept text more than once or allocates, and when the firmware's writer passes over a byte more than twice between the ring and the console's writer.

**Memory.** The ring's bytes and its bookkeeping are in the app's reservation, and so come out of the shared heap of a program that states no sizes. A program that says nothing reserves none of it. The default, about half a kilobyte, and the greatest ring are `spec/budget`'s to state and rest on no measurement yet (tracker `text_ring_default_unmeasured`).

**What every firmware pays is not known, and is measured first.** The step, the take and the writer's new lines are code in every firmware, and the engine's record of an app and the frames of a load can grow by the ring's figure. On the RP2040 the interpreter's steps lie in RAM and the firmwares stand 8 bytes above their promise, so the step's body is rare work that lies in flash, out of the loop, and even then a table of the loop can grow. Whether the firmwares keep their promise, and what a firmware that never prints loses in RAM and cycles, is measured on the RP2040 before the instruction is committed to (plan F1.12; tracker `text_step_cost_on_rp2040`). If the promise cannot be kept, the arena's floor is the owner's to change.

What the program pays to make the text is section 4's: `Int.toString` is one allocation, and each `^` one allocation and one copy of both operands, so the line of "The surface" makes three short objects that the next collection frees.

## Alternatives considered

**What a person writes.** Three forms were weighed for the line that shows a sensor's value.

| Form | On the board | In the image | On the wire | What it needs |
|---|---|---|---|---|
| A text made on the board: `Log.text ("t " ^ Int.toString t ^ "\n")` | The conversion and the joins: three short allocations, and a copy of the text into the ring | The literal and the calls; the Basis functions it uses, once | The text | One instruction. The language as it is |
| An event of an identifier and binary arguments that a computer formats, as defmt does [O5] | A copy of the values: a few bytes, no allocation, no conversion | The identifier; the literal stays in the debug section | A few bytes, unreadable without the image | A formatter in `smlm` for every type, which must give the bytes that `Real.toString` gives; a surface for typed arguments; nothing in a plain terminal |
| A list of parts: a function over `[Text "t ", Int t]` | The list and its cells, then as the first form | The constructors | The text | A datatype and a function of the Basis; more allocation than the first form |

The first is chosen. Its costs fall where they matter least: a person says text at the rate at which a person reads, and the conversions exist. The second is the cheapest on the board and the dearest everywhere else: its formatter would be a second implementation of the Basis's text of numbers, in C, held to the first by tests alone. It is the right tool for a product that logs thousands of events a second, which no case of 0.1 has, and it can be added over the same ring and positions when one does (plan, "After 0.1"). The third pays the first form's costs and more.

**The name `print`.** Not taken. SML's `print` writes to the standard output and flushes [O1], and an SML programmer relies on more of it than its type: that a long string is written whole when the reader keeps up, where here a text longer than the ring is never kept; that the text arrives unchanged, a carriage return for a progress line included, where here it is escaped and labeled; that it shares its stream and its order with the program's other output; that `print ""` flushes; and that `val _ = print "starting\n"` at the top level works, where here the build computes the top level. The root rule "familiar only where true" gives an operation whose model differs a name of its own. MicroPython, CircuitPython and Espruino call theirs `print` [O2] [O3] [O4], and their users may look for the word; the refusal of `print` names `Log.text`.

**Waiting for the reader.** Rejected. A program that can wait for its reader stops when the reader does, and each system that waits carries a rule for the reader that has gone [O2] [O5]. A wait would also be an intake, since a replay would have to know when room came.

**A record of each loss in the ring, with a count.** Rejected for positions. A count in the ring accounts only for what the ring refused; bytes that a console's buffer dropped at a closing, that a wire lost or that the reader could not show would each need a counter of their own, and some of those places cannot count. One position on every line accounts for all of them at the reader, and a late reader learns from its first line how much was said before.

**Text ahead of a report.** Rejected. Writing the ring's text before a due report would put the last line of a process above its fault with no work in `smlm`, at the price of a report that waits for a program's text, an end of the ring to fix and keep, and longer waits wherever `smlm` listens for a board. Section 28's order stands, and the report's position lets `smlm` order what it shows.

**Losing the oldest text.** Rejected for 0.1; Zephyr's default [O7]. It shows a late reader the newest text. It costs work that grows with the texts removed, and it loses the first words after a start (tracker `text_ring_keeps_oldest`).

**The console as a device of the kind `Stream.writer`.** The mechanism exists (section 13), and a computer's standard output is one. Rejected for what a person writes and for where the bytes lie. The device would be named in the project file, taken in `main`'s record and handed to every function that speaks, and each send answers `Busy` to be handled. A driver's buffer is the board's static storage (section 13, "Operations and lent bytes"), which every program would pay for on firmwares that stand at their promise. And a writer's room is a state of the reader that the program can see.

**A need in the project file that policy binds.** A line by which an app asks for a destination for its text, bound or refused at load as a device is. Not taken: the ring in the image already says that the program speaks, and the host program already decides; the line would be one more thing for a first program to get wrong, and it would add no decision that the host does not have.

**Showing a single speaker's text bare, as it arrives.** Rejected. Text without a label can begin lines, so it can read as `smlm`'s own words, and two display rules would stand where one does. The price is that a text without a newline is shown when its line ends.

**A check on each line.** Left out. It would give integrity on a damaged wire, for every line of `spec/slot` or for none; no decision that changes a board rests on a running board's lines.

**A time written by the board.** Left out: bytes in the ring and on the wire for every text. Zephyr stamps each message because it writes it later [O7].

## Risks and open questions

**Decisions of the owner's.** Each is also an `asks` of its tracker item. The text above and the edits to sections 4, 10, 12, 13, 17, 21 and 28 are written to the recommendations and stay provisional until answered.

1. *Authority* (tracker `text_leaves_app_by_host_policy`). May text that a program computed leave its app with no binding, where the host program takes it: on the ready-made firmware's console, and on `smlm`'s standard error on a computer, with a replay silent unless asked? It narrows section 10's rule that what an app computed reaches its host only on a bound route, and section 28's invariant that no text of an image reaches the console. *Recommended: yes*, as the host program's policy and never the image's. The other choice is a need in the project file that policy binds:

   ```toml
   [app]
   text = "console"
   ```

2. *Scope* (tracker `log_text_scope`). Does release 0.1 have the text that a program says, in every profile, in place of the events with typed binary arguments that sections 4 and 17 promised and nothing builds? *Recommended: `Log.text` in 0.1, binary events after it.* The line of a program in each form:

   ```sml
   Log.text ("temperature " ^ Int.toString (Temperature.read sensor) ^ "\n")
   Log.event ("temperature", [Log.int (Temperature.read sensor)])
   ```

3. *The name* (tracker `log_text_name`). *Recommended: `Log.text`*, a diagnostic's own name, with `print` refused by a diagnostic that names it; "Alternatives considered" has what `print` promises that this does not do. The other choice is `print`, with those differences stated in the language reference; the structure `Log` then leaves the Basis until it has another function.

   ```sml
   fun loop (sensor, inbox) =
     case Process.receive inbox of
       Tick => ( Log.text ("temperature " ^ Int.toString (Temperature.read sensor) ^ "\n")
               ; loop (sensor, inbox) )

   fun main ({sensor : Temperature.sensor}, inbox) =
     ( Process.sendEvery (inbox, Time.fromSeconds 1, Tick); loop (sensor, inbox) )
   ```

4. *The project file's key for the ring's size* (tracker `text_ring_key_name`). *Recommended: `text_bytes` under `[app]`*, spelled as `mailbox_bytes` and `heap_space_bytes` are, and right whatever the function is called:

   ```toml
   [app]
   text_bytes = 2048

   [devices]
   sensor = "TEMPERATURE"
   ```

**Open, and not the owner's.**

- *What every firmware pays* is measured before the instruction is committed to, on the RP2040 first (tracker `text_step_cost_on_rp2040`).
- *The default ring and the greatest ring* rest on no measurement (tracker `text_ring_default_unmeasured`).
- *A fault in its exact place among the text.* Two cases remain in which text and a fault are shown out of order. An item in the ring for the end of a process would settle both; it is not built until a person is seen to be misled (tracker `text_fault_in_place`).
- *`smlm run` opens the console several times* in its phases today and can drop lines between them; this section needs one reader from the identifying report on (tracker `smlm_run_one_console_reader`).
- *Text outside ASCII is shown as escapes*, by the funnel as it is (tracker `text_shown_ascii_only`).
- *Hearing a board without loading it.* `smlm run` is the only command that stays, and it loads (tracker `smlm_listen_without_loading`).
- *The specifications and sections 14, 16 and 19 lag this section* (tracker `text_specs_lag`).
