# 4. Cases in the place of classes

Many things are one of a few kinds: a light is red, or green, or it blinks. In Python that is an `Enum`, a few classes,
or a text and an `if`. In SML/M you write down the kinds, and the compiler tells you which function forgets one. In this
chapter a traffic light changes, and then blinks before it turns red.

## In Python

```python
from enum import Enum

class Light(Enum):
    RED = 1
    GREEN = 2
    BLINKING = 3

light = Light.RED
left = 0  # the rounds that are left, and only if it is BLINKING
```

The second variable belongs to one of the three kinds. Only the note says so, and nothing stops you from reading `left`
while the light is red.

## Red and green

The red light is an LED at GP15. The green one is the Pico's own, called `LED`: green on a real Pico, red in the
drawing. (On a Pico W no program can use that one: join a second LED, and write its pin.) `lights.toml`:

```toml lights.toml
[devices]
red = "GP15"
green = "LED"
```

And `lights.sml`:

```sml lights.sml
datatype light = Red | Green

fun next Red = Green
  | next Green = Red

(* Whether the red lamp is on, and whether the green one is. *)
fun lit Red = (true, false)
  | lit Green = (false, true)

fun run (red, green, light) =
  let
    val (isRed, isGreen) = lit light
  in
    Pin.set (red, isRed);
    Pin.set (green, isGreen);
    Process.sleep (Time.fromSeconds 2);
    run (red, green, next light)
  end

fun main {red : Pin.output, green : Pin.output} = run (red, green, Red)
```

![The red light is on](pictures/4-cases-1.svg)

- `datatype` makes a new type with two values, `Red` and `Green`, and no third. No text `"rde"` can get in.
- `next` and `lit` have a line for each, and the lines read like a table.
- `(true, false)` is two values together, as a tuple in Python, and `val (isRed, isGreen)` takes them apart.

**Change it:** let the traffic light begin with green. One word in the last line does it.

**Break it:** forget what comes after green, and take out this line:

```sml without
  | next Green = Red
```

```text
smlmc build: lights.sml:3:5: the clauses of this function are not exhaustive: no clause matches Green
3 | fun next Red = Green
        ^^^^^^^^^^^^^^^^
```

The program would have run well for four seconds.

## It blinks before it turns red

Now a third kind comes in, and it carries a number: how many rounds of blinking are left.

```sml lights.sml
datatype light = Red | Green | Blinking of int

fun next Red = Green
  | next Green = Blinking 5
  | next (Blinking 0) = Red
  | next (Blinking left) = Blinking (left - 1)

(* Whether the red lamp is on, and whether the green one is. *)
fun lit Red = (true, false)
  | lit Green = (false, true)
  | lit (Blinking left) = (false, left mod 2 = 0)

fun wait (Blinking _) = 300
  | wait _ = 2000

fun run (red, green, light) =
  let
    val (isRed, isGreen) = lit light
  in
    Pin.set (red, isRed);
    Pin.set (green, isGreen);
    Process.sleep (Time.fromMilliseconds (wait light));
    run (red, green, next light)
  end

fun main {red : Pin.output, green : Pin.output} = run (red, green, Red)
```

![The red light is dark, and the green one on the Pico is on while it blinks](pictures/4-cases-2.svg)

- `Blinking 5` is a light that blinks and has five more rounds to go before it is red, each of 300 thousandths of a
  second. The number belongs to this kind alone: `Red` has none, and no line can ask for it.
- A pattern takes the number out. `Blinking 0` fits when nothing is left, and `Blinking left` gives the name `left` to
  any other number.
- `left mod 2` is the rest of a division by two, as `left % 2` in Python. At 5, 3 and 1 the green light is off, and at
  4, 2 and 0 it is on.
- `_` fits everything. `wait _` says: for any other light, two seconds.

**Why it is so.** All that a light can be stands in one line, and all that `next` does with it stands in one place. With
a class for each kind, the work of `next` would be spread over the classes. That is better where others add kinds to
your program, and worse where you ask a new question of all of them.

**Change it:** let it blink longer, with `Blinking 9`.

**Break it, and let the compiler lead you.** A traffic light has a yellow lamp too. Add the kind, and nothing else:

```sml from
datatype light = Red | Green | Blinking of int
```

becomes

```sml to
datatype light = Red | Yellow | Green | Blinking of int
```

```text
smlmc build: lights.sml:3:5: the clauses of this function are not exhaustive: no clause matches Yellow
3 | fun next Red = Green
        ^^^^^^^^^^^^^^^^
smlmc build: lights.sml:9:5: the clauses of this function are not exhaustive: no clause matches Yellow
9 | fun lit Red = (true, false)
        ^^^^^^^^^^^^^^^^^^^^^^^
```

It names both functions that do not know of yellow. Let `Red` lead to `Yellow`, and give each of them its line:
`| next Yellow = Green`, and with both lamps on `| lit Yellow = (true, true)`. Then the program is whole.

`wait` was never named. Its `_` fits `Yellow` as well, so yellow lasts two seconds, whether you thought of it or not.
**A `_` is short, and it takes away the compiler's help at that place.** Use it where any new kind would really want the
same.

**Break it once more:** misspell a kind.

```sml from
  | next Green = Blinking 5
```

becomes

```sml to
  | next Gren = Blinking 5
```

```text
smlmc build: lights.sml:4:10: there is no constructor `Gren` here: did you mean `Green`?
4 |   | next Gren = Blinking 5
             ^^^^
```

The compiler calls a kind a **constructor**. A name in a pattern is either that, or a name for any value, as `times` was
in [chapter 2](2-a-name-keeps-its-value.md). A capital is always a kind, and a name for a value
begins with a small letter. Without that rule `Gren` would fit every light, as `_` does.

## What is harder than in Python

`light = Red` looks as if it should work, and in the first program it does. Once one of the kinds carries a value, it is
refused:

```sml from
    Pin.set (red, isRed);
```

becomes

```sml to
    Pin.set (red, light = Red);
```

```text
smlmc build: lights.sml:20:19: `=` does not apply to a datatype with a constructor that takes an argument; compare these with a function that matches both
20 |     Pin.set (red, light = Red);
                       ^^^^^^^^^^^
```

Ask with a function in cases, as `lit` does.

## All of it

[Kinds of your own](the-language.md#kinds-of-your-own) and [Choices](the-language.md#choices) have every form of a
pattern.

Two kinds come with the language, and you have met them: `option` is `SOME` and `NONE`, and `result` is `Ok` and `Err`.
[A value that may be missing](the-language.md#a-value-that-may-be-missing) goes on from there, and [two things at
once](../guide/5-two-things-at-once.md) has a program of two processes.
