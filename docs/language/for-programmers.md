# SML/M for programmers

You can program already, in Python, JavaScript or for an Arduino. This page takes some ten minutes, and needs no board.
It shows what is different in SML/M, and what you get for it: first a few lines of Python, then the same in SML/M. You
need to know nothing of microcontrollers. A board is a small computer that runs one program, yours, from the moment it
gets power.

**What it is good for:** a program that does several things at once, a button here and a motor there, and that has to
run for months with nobody beside it. The compiler finds many mistakes while the program is still on your computer,
which has a screen to say them on. **What it costs:** you think more before the first run, and there are far fewer
ready-made libraries. [The end of this page](#what-is-harder-here) says more on that.

To read the programs, you need these:

| Python | SML/M |
|---|---|
| `def double(n): return 2 * n` | `fun double n = 2 * n` |
| `f(x)` and `f(x, y)` | `f x` and `f (x, y)` |
| `f(a + b)` | `f (a ^ b)`, since `f a ^ b` is `(f a) ^ b` |
| `print(text)` | `Log.line text` |
| `str(n)` | `Int.toString n` |
| `-5` | `~5` |
| `"a" + "b"` and `a == b` | `"a" ^ "b"` and `a = b` |
| `def main():` | `fun main () =` |
| `match x:` `case 0: ...` `case _: ...` | `case x of 0 => ... \| _ => ...` |
| One step below the other | `( one step ; the next )` |
| `# a note` | `(* a note *)` |

A program begins at `main`. There is no `return`: what stands behind the `=` is the result.

## 1. A name keeps its value

```python
n = 3
while n > 0:
    print(n)
    n -= 1
print("go")
```

```sml
fun count 0 = Log.line "go"
  | count n =
      ( Log.line (Int.toString n)
      ; count (n - 1) )

fun main () = count 3
```

```text
3
2
1
go
```

In Python one `n` changes. In SML/M nothing does: `count` calls itself with the next number, and that call has an `n` of
its own. A function can have several cases, with a `|` before each further one: `count 0` says what to do at 0, and
`count n` what to do at any other number. (`for n in range(3, 0, -1)` hides the counting. Here you see it.)

**What you get:** where you read a name, you know its value from the line that made it. Nothing that runs in between can
have changed it. A value that can change exists too, and [its type says so](the-language.md#values-that-change).

Such a loop takes no more memory in its thousandth round than in its first, since the call is the last thing that a
round does.

## 2. Cases in the place of `if` and `elif`

A lamp is off, or on, or dimmed to some percent.

```python
from dataclasses import dataclass

class Off: pass
class On: pass

@dataclass
class Dim:
    level: int

def percent(lamp):
    match lamp:
        case Off(): return 0
        case On(): return 100
        case Dim(level): return level

print(percent(Dim(30)))
```

```sml
datatype lamp = Off | On | Dim of int

fun percent Off = 0
  | percent On = 100
  | percent (Dim level) = level

fun main () =
  Log.line (Int.toString (percent (Dim 30)))
```

```text
30
```

The first line says all that a lamp can be, and only a dimmed one has a level. Now forget a case, and take out this
line:

```sml without
  | percent On = 100
```

Python then gives `None` for a lamp that is on, and something goes wrong later and elsewhere. SML/M builds no program:

```text
smlmc build: try.sml:3:5: the clauses of this function are not exhaustive: no clause matches On
3 | fun percent Off = 0
        ^^^^^^^^^^^^^^^
```

**What you get:** add a fourth kind of lamp next month, and the compiler leads you to each function that lists the kinds
and lacks this one.

## 3. Types that you do not write

```python
def fahrenheit(celsius):
    return celsius * 1.8 + 32

print(fahrenheit(21.5))
```

```sml
fun fahrenheit celsius = celsius * 1.8 + 32.0

fun main () =
  Log.line (Real.toString (fahrenheit 21.5))
```

```text
70.7
```

You wrote no type, and there is one: `1.8` is a number with a point, so `celsius` has to be one too. A sensor's answer
often comes as text. Hand that on as it is:

```sml from
fahrenheit 21.5
```

becomes

```sml to
fahrenheit "21.5"
```

Python says so when it comes to that line, perhaps a month from now. SML/M says so before the first run:

```text
smlmc build: try.sml:4:39: type mismatch in the argument of `fahrenheit`: expected real, found string
4 |   Log.line (Real.toString (fahrenheit "21.5"))
                                          ^^^^^^
```

**What it costs:** `2` and `2.0` are of two types, and neither becomes the other by itself. `fahrenheit 20` is refused
as well. Write `20.0`, or `Real.fromInt n` for a whole number `n`.

## 4. What can fail says so

```python
def speed(wanted):
    if wanted > 100:
        raise ValueError("too fast")
    if wanted < 0:
        raise ValueError("no way back")
    return wanted

for wanted in [40, 300, -5]:
    try:
        print(f"speed {speed(wanted)}")
    except ValueError as why:
        print(why)
```

```sml
fun speed wanted =
  if wanted > 100 then Err "too fast"
  else if wanted < 0 then Err "no way back"
  else Ok wanted

fun say wanted =
  case speed wanted of
    Ok n => Log.line ("speed " ^ Int.toString n)
  | Err why => Log.line why

fun main () = List.app say [40, 300, ~5]
```

```text
speed 40
too fast
no way back
```

Python's `speed` looks as if it always gave a number. Whoever calls it has to know of the `ValueError`. Here the answer
is an `Ok` with the number or an `Err` with the reason, two cases as in section 2, and nobody gets at the number without
a word on the other. Try to calculate with the answer as if it were the number:

```sml from
  case speed wanted of
    Ok n => Log.line ("speed " ^ Int.toString n)
  | Err why => Log.line why
```

becomes

```sml to
  Log.line (Int.toString (speed wanted + 1))
```

```text
smlmc build: try.sml:7:27: `+` does not apply to (int, string) result
7 |   Log.line (Int.toString (speed wanted + 1))
                              ^^^^^^^^^^^^^^^^
```

Where no reason is needed, the answer is `SOME n` or `NONE`. That is Python's `None`, and a value that may be `NONE` has
a type of its own, so nobody takes it for a number.

**What it costs:** there are no exceptions, so an error does not find its way up by itself. Each function on the way
hands it on. For that there is [a short form](the-language.md#a-value-that-may-be-missing).

## 5. Two things at once

```python
import asyncio

async def tick(word, pause):
    while True:
        print(word)
        await asyncio.sleep(pause)

async def main():
    await asyncio.gather(tick("quick", 0.2), tick("slow", 0.5))

asyncio.run(main())
```

In SML/M these are two **processes**. A second file beside the program, [the project file](project-file.md), names the
function with which each begins:

```toml
[[process]]
entry = "main"

[[process]]
entry = "slow"
```

```sml
fun tick (word, pause) =
  ( Log.line word
  ; Process.sleep (Time.fromMilliseconds pause)
  ; tick (word, pause) )

fun main () = tick ("quick", 200)

fun slow () = tick ("slow", 500)
```

```text
quick
slow
quick
quick
slow
quick
```

Each is a plain loop that may wait, without `async`, callbacks or a comparison of `millis()`. An `asyncio` task has the
computer to itself until its next `await`, so one that calculates for long holds up the rest. A process that calculates
is interrupted, and the others get their turn.

**What you get:** the two share no value, so neither can spoil what the other works with. What one has to tell the other
it sends, [as a message](processes.md#a-process-and-its-mailbox).

## 6. One part fails, and the rest goes on

Here the second process divides by 2, by 1, and then by 0:

```toml
[[process]]
entry = "main"

[[process]]
entry = "share"
on_fault = "restart"
restart_limit = 5
restart_window_ms = 2000
```

```sml
fun tick () =
  ( Log.line "tick"
  ; Process.sleep (Time.fromSeconds 1)
  ; tick () )

fun divide n =
  ( Log.line (Int.toString (60 div n))
  ; Process.sleep (Time.fromSeconds 1)
  ; divide (n - 1) )

fun main () = tick ()

fun share () = divide 2
```

```text
tick
30
tick
60
tick
30
tick
60
```

At the third `tick` the second process divides by 0. It is stopped there, and begins again a moment later. Your
computer, as long as the board hangs on its cable, says so:

```text
try.sml:7: the process share stopped: it divided by zero (DivideByZero). It starts again; 1 so far.
```

In the Python of section 5 the same mistake ends the whole program. You can catch it, and start the part again in a loop
of your own. But what it had half changed in values that others see stays so. A process begins again with nothing of
what it knew, and no other process could see its values.

The last two lines of the project file are the bound: a sixth mistake within two seconds stops the whole program. This
part takes two seconds to fail, and so it goes on.

**What it costs:** a mistake such as a division by zero cannot be caught inside the process. Ask before you divide, or
let the process end.

## 7. A whole program for a board

A lamp with one button: off, dim, bright, and off again. Meanwhile a small light blinks, to show that the board is
alive. The project file, `lamp.toml`, says what is joined to which pin of a Raspberry Pi Pico. A pin is a contact at the
edge of the board that the program can read or switch:

```toml lamp.toml
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }
led = "GP15"
small = "LED"

[[process]]
entry = "main"

[[process]]
entry = "alive"
```

The program, `lamp.sml`:

```sml lamp.sml
datatype lamp = Off | Dim of int | Bright

fun next Off = Dim 10
  | next (Dim _) = Bright
  | next Bright = Off

fun percent Off = 0
  | percent (Dim level) = level
  | percent Bright = 100

(* The LED is on for a part of each millisecond, too fast for an eye to see.
   The two numbers are nanoseconds: a whole millisecond, and the part of it. *)
fun shine (led, lamp) = ignore (Pwm.set (led, 1000000, percent lamp * 10000))

fun run (button, led, state, lamp) =
  let
    val state = Button.step (state, Button.down button)
    val lamp = if Button.pressed state then next lamp else lamp
  in
    shine (led, lamp);
    Process.sleep (Time.fromMilliseconds 10);
    run (button, led, state, lamp)
  end

fun main {button : Pin.input, led : Pwm.output} =
  run (button, led, Button.released, Off)

fun blink (small, lit) =
  ( Pin.set (small, lit)
  ; Process.sleep (Time.fromMilliseconds 500)
  ; blink (small, not lit) )

fun alive {small : Pin.output} = blink (small, true)
```

- What stands in the braces of `main` is what it asks for. It is handed the two pins that the project file gives those
  names. Another board has another project file, and the program stays. `alive` cannot touch the LED: nobody handed it
  over.
- `let ... in ... end` names values on the way, between `let` and `in`, and then does the steps between `in` and `end`.
- `val lamp = ...` changes no value. It makes a new one and calls it `lamp` too, and from there on the name means the
  new one. The next round is handed that.
- `Dim _` fits a lamp dimmed to any level. The `_` says that the level is not needed.
- A button's metal bounces, so one press looks like several. `Button.step`, from a library, looks through that.
- `Pwm.set` answers with an `Ok` or an `Err`, since a board cannot make every wave. `ignore` says that nobody looks at
  it.

[A button](../guide/4-a-button.md) shows how the button and the LED are joined.

## What is harder here

- **The first run comes later.** Python runs a half-finished program up to its first mistake. Here every branch has to
  fit first, also the one that you would not have tried today.
- **Whole numbers end.** An `int` goes up to 2147483647, and a sum past that stops the process. Python's have no end.
- **A loop hands on all that changes.** With six such values, each round names six. There is [a value that can be
  changed](the-language.md#values-that-change), `ref`, for the few places where that reads better.
- **There is no prompt** at which you try one line. You change the program and run it.
- **Python has a library for everything.** Here there is one for [each of these parts](libraries.md). For any other you
  write it yourself, from the maker's papers.

## Where to go on

Four chapters take one idea each, with a program for a light that you change, and that you break on purpose:

1. [A program and its board](1-a-program-and-its-board.md)
2. [A name keeps its value](2-a-name-keeps-its-value.md)
3. [Functions, and types that you do not write](3-functions-and-types.md)
4. [Cases in the place of classes](4-cases.md)

Or go your own way:

- [The language, piece by piece](the-language.md) has every piece with a short program. Its table [Coming from another
  language](the-language.md#coming-from-another-language) has what you would write out of habit, what the compiler
  answers, and what to write here.
- [The first blink](../guide/1-first-blink.md) puts a program on a Raspberry Pi Pico. [The boards](../boards.md) has the
  page for another one.
- You know Standard ML or OCaml: [Coming from Standard ML](standard-ml.md) says what is left out and what is new.
- [Regions and locality](locality.md) is for later, when a program has to spare its memory.
- To look things up, take [the reference](README.md).
