# Numbers by chance

`Random.below n` is one of the numbers from 0 to `n - 1`, each as likely as any other. It is for a
die, a shuffled deck, a lamp that flickers, a ball that starts anywhere.

**This runs everywhere**, and the project file says nothing about it. For the program below, delete
both lines that `smlm new` writes into the project file: it switches no pin.

## The program

```sml
fun throw () = Random.below 6 + 1

fun main () =
  Log.line ("you throw " ^ Int.toString (throw ()) ^ " and " ^ Int.toString (throw ()))
```

`smlm run` shows a line such as `main: you throw 2 and 5`.

## What to know

* **Each run draws other numbers**, on a computer and on a board. SML/M asks the chip once, as the
  board starts, and there is nothing to set up. Only the Alif boards draw the same numbers at every
  start, and so does a chip whose source of chance does not answer: it runs your program all the same.
  There a game can draw one number at each look for the press that starts it, so that how long the
  player took decides what comes after.
* **Never use it for a password or a key.** Whoever sees enough of the numbers can work out the
  ones that follow.
* **Each process draws its own numbers.** Two processes that both throw dice do not disturb each
  other, and one that starts again after a fault draws other numbers than before.
* A count below 1 stops the process with the fault `Bounds`: there is no number below 0 to give.
* Draw where the number is used, in a function: `val die = Random.below 6` at the top of a
  program is refused, since that line is worked out once, when the program is built.

| You want | Write |
|---|---|
| A throw of a die | `Random.below 6 + 1` |
| A coin | `Random.below 2 = 0` |
| A number from `a` to `b` | `a + Random.below (b - a + 1)` |
| One of the pictures in a vector | `Vector.sub (pictures, Random.below (Vector.length pictures))` |
