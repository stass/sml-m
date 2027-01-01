# 3. Functions, and types that you do not write

In Python you write no types, and learn of a wrong one when the line runs. In SML/M you write almost none either, and
the compiler works them all out before anything runs. In this chapter a knob switches a light, and then dims it.

## In Python

```python
def percent(reading):
    return reading * 100 // 65535

def word(part):
    return "bright" if part > 50 else "dim"

for reading in [0, 20000, 65535]:
    part = percent(reading)
    print(f"{part} percent, {word(part)}")
```

Does `percent` take a number with a point? A text? You find out by trying, or you write types beside it and run a tool
that checks them.

## A knob and a light

The knob is a potentiometer: turn it, and the voltage at its middle leg goes from 0 to 3.3 volts. The board measures
that, and the program reads a number from 0 to 65535. [Reading a voltage](analog.md) has the wires. `knob.toml`:

```toml knob.toml
[devices]
knob = "GP26"
led = "GP15"
```

And `knob.sml`:

```sml knob.sml
fun percent reading = reading * 100 div 65535

fun word part = if part > 50 then "bright" else "dim"

fun follow (knob, led) =
  let
    val part = percent (Analog.read knob)
  in
    Log.line (Int.toString part ^ " percent, " ^ word part);
    Pin.set (led, part > 50);
    Process.sleep (Time.fromMilliseconds 500);
    follow (knob, led)
  end

fun main {knob : Analog.input, led : Pin.output} = follow (knob, led)
```

![The knob is turned past the half, and the LED is on](pictures/3-functions-and-types-1.svg)

- `div` divides whole numbers, as `//` does in Python. So `percent` takes an `int` and gives one. The compiler found
  that in the line itself, and holds each call to it.
- `if` is no step but a value, like Python's `a if b else c`. Both branches have to be of one type, and there is always
  an `else`: what would the value be without it?
- Only `main` has types. They are there for the reader: they say what the board has to have.

**Why it is so.** A board has no screen for a traceback, and a branch that is taken once a week fails once a week. What
the compiler checks is every line, also the one that has never run.

**Change it:** let the light go on at three quarters of the knob's way. `50` stands at two places.

**Break it:** forget that `part` is a number and no text:

```sml from
    Log.line (Int.toString part ^ " percent, " ^ word part);
```

becomes

```sml to
    Log.line (part ^ " percent, " ^ word part);
```

```text
smlmc build: knob.sml:9:15: type mismatch in the two sides of `^`: expected string * string, found int * string; `Int.toString` makes a string of an int
9 |     Log.line (part ^ " percent, " ^ word part);
                  ^^^^^^^^^^^^^^^^^^^
```

Python refuses `part + " percent"` too, once it comes to that line.

## A light that follows the knob

Now the light is as bright as the knob is turned. A pin is on or off and nothing between. So it is switched a thousand
times a second, and is on for a part of each turn, which an eye sees as dim. `Pwm` does that, and takes two times in
nanoseconds: the whole turn and the part of it. `knob.toml` stays.

```sml knob.sml
(* The part of the time for which the light is on, from 0.0 to 1.0. *)
fun share reading =
  let
    val turned = Real.fromInt reading / 65535.0
  in
    turned * turned
  end

fun follow (knob, led) =
  let
    val high = Real.round (share (Analog.read knob) * 1000000.0)
  in
    ignore (Pwm.set (led, 1000000, high));
    Process.sleep (Time.fromMilliseconds 20);
    follow (knob, led)
  end

fun main {knob : Analog.input, led : Pwm.output} = follow (knob, led)
```

![The knob stands at the half, and the LED is dim](pictures/3-functions-and-types-2.svg)

- A number with a point is a `real`. `Real.fromInt` makes one of an `int`, and `Real.round` goes back. `/` is for
  numbers with a point.
- `turned * turned`: to an eye, a light that is on for half of the time is much more than half as bright. Squared, the
  knob feels even.
- `Pwm.set` answers whether the board can make such a wave, and `ignore` throws the answer away.
- `led` is a `Pwm.output` now. It is the same pin in the same `knob.toml`, asked for in another way.

**Change it:** write `turned` in the place of `turned * turned`, and turn the knob slowly. To an eye, most of the change
is now in the first half of the way. On the drawn board too the LED is brighter with the knob at the half.

**Break it:** leave the `Real.fromInt` out, as you would in Python:

```sml from
    val turned = Real.fromInt reading / 65535.0
```

becomes

```sml to
    val turned = reading / 65535.0
```

```text
smlmc build: knob.sml:11:35: type mismatch in the argument of `share`: expected real, found int; a real is written with a point, as 2.0; `Real.fromInt` makes a real of an int
11 |     val high = Real.round (share (Analog.read knob) * 1000000.0)
                                       ^^^^^^^^^^^^^^^^
```

**The mark is not where the mistake is.** You changed line 4, and the message is about line 11. From `reading / 65535.0`
the compiler concluded that `share` takes a `real`. That is possible, and only the call does not fit. This is the price
of types that nobody wrote. When a mark puzzles you, write down what you meant, `fun share (reading : int) =`, and the
mark moves to the line that is wrong. Here and there the compiler asks for such a word by itself, as in
`fun same (a : int, b) = a = b`, where nothing else says what is compared.

## What is harder than in Python

Numbers. `2 * turned` is refused, and `2.0 * turned` is right. (The message speaks of `Real.round` there, which is the
other way out.) A program that calculates a lot has many a `Real.fromInt`. In Python `/` and a mixed sum do that for
you. Here you write each change from one type to the other, and so you see where it happens.

Messages about types take some getting used to. [Coming from another
language](the-language.md#coming-from-another-language) has those that everybody meets first.

## All of it

[Kinds of values](the-language.md#kinds-of-values) and [Functions](the-language.md#functions) have the rest, and
[Numbers](numbers.md) has every type of number.

Next: [4. Cases in the place of classes](4-cases.md)
