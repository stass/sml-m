# Saying a line of text

`Log.line` lets a program say one line of text to the person who works on it: a value
that a sensor gave, or that a certain place in the program was reached. `smlm run` puts
the program on a board and shows each line as it comes
([What `smlm run` shows](#what-smlm-run-shows)).

```sml
Log.line "ready"
```

It works in any function of the program, and needs no device and no line in the
project file. For the programs of this page, delete both lines that `smlm new` writes into
the project file: they switch no pin.

## An example

This program counts, and says the count once a second:

```sml
fun count n =
  ( Log.line ("count " ^ Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (n + 1) )

fun main () = count 1
```

In the directory of the project, `smlm run` then shows:

```text
Running. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
main: count 1
main: count 2
main: count 3
```

- `(a; b; c)` does one thing after another.
- `"count " ^ ...` joins two texts into one.
- `Int.toString n` makes a text of the number `n`. A number below zero is written with
  `~`, as in a program: `~5`.
- `count (n + 1)` begins again with the next number. This is how a loop is written.

`Log.line` takes a text and nothing else. `Log.line 5` is refused when the program is
built; `Log.line (Int.toString 5)` says `5`.

## What `smlm run` shows

Each line stands behind the name of the process that said it. A program that you do not
divide into processes has one, `main`. Where a project file gives a process several
slots, the number of the slot is there too: `worker 3: ready`.

`smlm run` stays until one of these happens:

- You press Ctrl-C. That ends the command and not the program, which runs on without
  anybody who listens. `smlm stop` takes it off the board.
- The program ends or a fault stops it. `smlm run` shows what the program said until then,
  says which of the two it was, and ends.
- The board is unplugged, or whatever reads the output of `smlm run` has ended.

Between the lines of the program `smlm run` says in lines of its own:

- `3 lines that the program said are missing here.` The program said them, and they did not
  arrive: it said more than the board can send, or a line was damaged on the way. Say
  less, or wait between two lines.
- `The program started again.` The board was reset, or lost its power for a moment.

The output can go to a file or to another program, as in `smlm run > log.txt`: the lines
are the same, and the command still stays until the program ends. `smlm run blink.img`,
with an image that is built already, only loads the program and ends. It shows no more
than the lines that came until then, with the number of the process for a name.

If you stop the output, with Ctrl-S in many terminals, the program does not wait. The
lines collect in its queue, and those for which there is no room are counted as missing.

A plain serial terminal shows the lines too, each behind some numbers that `smlm` reads.

Characters outside English are shown as they are. One that would move the cursor, change
colors or stay invisible is written as its bytes instead, such as `\x1b`.

## One call is one line

- A text needs no newline at its end, and the next call begins the next line.
  `Log.line ""` says an empty line.
- A newline inside a text does not start another line. It is a part of this one, written
  `\n`. To say two lines, call twice.
- To say several things in one line, join them with `^` first.

## A line is cut at 100 bytes

A line shows at most 100 bytes of its text. What is behind them is lost, and the line is
marked with `[cut]` at its end. A letter from `a` to `z`, a digit, a blank or a sign such as `+` takes one
byte. `é` takes two and `€` three. A character is never cut in two: one that would end
behind the 100 bytes is left out whole.

## When nobody takes the lines

A program never waits for a reader. `Log.line` puts the line into a small queue in the
program's own memory and returns at once. Whatever runs the program can take the lines
out of it: the ready-made firmware of a board does, and sends them over the board's
serial console, for `smlm run` or a serial terminal. `smlm IMAGE`, which runs a program on
the computer, does not show them yet. If and where the lines are shown is not decided by
the program, and the program cannot find out.

While nobody takes them, the lines stay in the queue until it is full. From then on:

- a line for which there is no room is dropped, and the ones that were said first stay;
- the dropped lines are counted, so whoever takes lines later learns how many are missing;
- the program goes on exactly as before.

The queue has 512 bytes. A line takes the bytes of its text and at least 12 more, so
some twenty lines as short as `count 1` fit, or four of the longest.

The queue lies in the program's memory. Where the project file does not say how much
memory the values of a process have, they have that much less. A program without
`Log.line` has no queue and gives up nothing.

## Only while the program runs

A value that a program defines outside its functions is worked out when the program is
built, on the computer. Nobody could be told anything then, so this is refused:

```sml
val said = Log.line "ready"
fun main () = ()
```

Put the call into a function that runs on the board, such as `main`:

```sml
fun main () = Log.line "ready"
```

`print`, which other languages have for this, is not offered. Its error names `Log.line`.
