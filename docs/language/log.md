# Saying a line of text

`Log.line` lets a program say one line of text to the person who works on it: a value
that a sensor gave, or that a certain place in the program was reached. The program only
hands the line over. Whether it appears anywhere depends on what runs the program
([When nobody takes the lines](#when-nobody-takes-the-lines)).

```sml
Log.line "ready"
```

It works in any function of the program, and needs no device and no line in the
project file.

## An example

This program counts, and says the count once a second:

```sml
fun count n =
  ( Log.line ("count " ^ Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (n + 1) )

fun main () = count 1
```

The lines that it says are `count 1`, `count 2`, `count 3` and so on.

- `(a; b; c)` does one thing after another.
- `"count " ^ ...` joins two texts into one.
- `Int.toString n` makes a text of the number `n`. A number below zero is written with
  `~`, as in a program: `~5`.
- `count (n + 1)` begins again with the next number. This is how a loop is written.

`Log.line` takes a text and nothing else. `Log.line 5` is refused when the program is
built; `Log.line (Int.toString 5)` says `5`.

## One call is one line

- A text needs no newline at its end, and the next call begins the next line.
  `Log.line ""` says an empty line.
- A newline inside a text does not start another line. It is a part of this one, written
  `\n`. To say two lines, call twice.
- To say several things in one line, join them with `^` first.

## A line is cut at 100 bytes

A line shows at most 100 bytes of its text. What is behind them is lost, and the line is
marked as cut. A letter from `a` to `z`, a digit, a blank or a sign such as `+` takes one
byte. `é` takes two and `€` three. A character is never cut in two: one that would end
behind the 100 bytes is left out whole.

## When nobody takes the lines

A program never waits for a reader. `Log.line` puts the line into a small queue in the
program's own memory and returns at once. Whatever runs the program, such as the board's
firmware, can take the lines out of it. If and where it shows them is not decided by the
program, and the program cannot find out.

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
