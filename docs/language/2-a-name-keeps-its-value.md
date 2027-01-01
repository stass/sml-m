# 2. A name keeps its value

In Python a loop changes a variable. In SML/M a name keeps its value, and a loop is a function that calls itself with
the next one. In this chapter a light flashes three times, and then it counts from one to five.

## In Python

`led` is a pin, as in [the chapter before](1-a-program-and-its-board.md).

```python
def flash(led, times):
    while times > 0:
        led.on()
        sleep(0.15)
        led.off()
        sleep(0.15)
        times -= 1

flash(led, 3)
```

`times` is 3 in the first line, and something else further down. (`for _ in range(times)` hides the counting. This is
what goes on beneath it.)

## Three flashes

The project file stays as it was, `count.toml`:

```toml count.toml
[devices]
led = "GP15"
```

The program, `count.sml`:

```sml count.sml
fun flash (led, 0) = Log.line "done"
  | flash (led, times) =
      ( Pin.set (led, true)
      ; Process.sleep (Time.fromMilliseconds 150)
      ; Pin.set (led, false)
      ; Process.sleep (Time.fromMilliseconds 150)
      ; flash (led, times - 1) )

fun main {led : Pin.output} = flash (led, 3)
```

```text
done
```

![The LED is on, in the first of three flashes](pictures/2-a-name-keeps-its-value-1.svg)

- `flash` has two cases, with a `|` between. The first whose pattern fits is taken: with 0 there is nothing left to do,
  and any other number is called `times`. It is meant for numbers from 0 up: from -1 down it would never come to 0.
- The last step calls `flash` with one less. Nothing was changed: the 3 is still 3, and the next round has a `times` of
  its own, which is 2.

**Why it is so.** In a program that does several things, "who changed this, and when?" is the question that takes a
night to answer. Here it hardly comes up. A number, a text or a list that you handed to a function is the same
afterwards. In Python a list that two parts of a program hold can be changed by either of them, and the other finds out
later.

**What it costs in memory:** nothing, as long as the call of itself is the last thing a round does. The round is over
then, and its place is used again. So `blink` can run for years.

**Change it:** let it flash five times. One number in the last line does it.

**Break it, first way.** Write what the hand writes by itself:

```sml from
      ; flash (led, times - 1) )
```

becomes

```sml to
      ; times -= 1
      ; flash (led, times) )
```

```text
smlmc build: count.sml:7:15: there is no name `-=` here; `:=` changes what a `ref` holds, as in `r := !r + 1`
7 |       ; times -= 1
                  ^^
```

A `ref` is a place whose value can change, and `!r` is the value in it now. [It
exists](the-language.md#values-that-change), its type says what it is, and most programs need none.

**Break it, second way.** This one the compiler does not find:

```sml from
      ; flash (led, times - 1) )
```

becomes

```sml to
      ; times = times - 1
      ; flash (led, times) )
```

It builds, and the light flashes without end. Behind `fun` and `val` the `=` gives a name to something. Everywhere else
it compares, as `==` does in Python. So the line asks whether `times` is one less than itself, gets a `false`, and
nobody looks at it. Then `flash` is called with the same 3 again. **If a loop does not end, look at what it hands on.**

## From one to five

Now it flashes once, twice, up to five times, and then from one again. That needs a second loop around the first. In
Python it would be a second variable. Here it is a second function:

```sml count.sml
fun flash (led, 0) = ()
  | flash (led, times) =
      ( Pin.set (led, true)
      ; Process.sleep (Time.fromMilliseconds 150)
      ; Pin.set (led, false)
      ; Process.sleep (Time.fromMilliseconds 150)
      ; flash (led, times - 1) )

fun count (led, n) =
  let
    val next = if n = 5 then 1 else n + 1
  in
    Log.line ("now " ^ Int.toString n);
    flash (led, n);
    Process.sleep (Time.fromSeconds 1);
    count (led, next)
  end

fun main {led : Pin.output} = count (led, 1)
```

```text
now 1
now 2
now 3
now 4
now 5
now 1
```

![The LED is on again, in the first of two flashes](pictures/2-a-name-keeps-its-value-2.svg)

- `()` is the value for "nothing to tell". With no flash left, `flash` is done, and `count` goes on.
- `let ... in ... end` gives names to values on the way. `next` is worked out once, before the flashing, and holds until
  `end`. Between `let` and `in` stand only names, and behind `in` the steps, here without parentheses, since `in` and
  `end` hold them together.
- `count (led, next)` stands last, and so this loop can run for ever too.

**Change it:** let it count down from five to one and then from five again. Two places change, the line of `next` and
the last line:

```sml from
    val next = if n = 5 then 1 else n + 1
```

becomes

```sml to
    val next = if n = 1 then 5 else n - 1
```

and

```sml from
count (led, 1)
```

becomes

```sml to
count (led, 5)
```

```text
now 5
now 4
now 3
now 2
now 1
now 5
```

## What is harder than in Python

A loop has to hand on everything that changes. Here that is one number. A game hands on the place of the ball, its
direction, the bat and the score, and its loop has a long line of names. At first you will miss `times -= 1`.

Many loops need none of this. Something for each value of a list is `List.app`, as `for` is in Python, and a new list
from an old one is `List.map`.

## All of it

[Again and again](the-language.md#again-and-again) has loops, [Lists](the-language.md#lists) has the functions for a
whole list, and [Values that change](the-language.md#values-that-change) has `ref` and `while`.

Next: [3. Functions, and types that you do not write](3-functions-and-types.md)
