# The language, piece by piece

What a program in SML/M is made of, for whoever has followed [the guide](../guide/README.md) and wants to
write programs of their own. Read it from the top, or look up the piece you need:

| Piece | For |
|---|---|
| [Names](#names) | Giving a value a name |
| [Kinds of values](#kinds-of-values) | Numbers, texts, yes and no |
| [Signs](#signs) | Adding, comparing, joining |
| [Functions](#functions) | Steps and results under a name |
| [Choices](#choices) | `if` and `case` |
| [Several steps](#several-steps) | One thing after another |
| [Again and again](#again-and-again) | Loops |
| [Values together](#values-together) | Tuples and records |
| [Lists](#lists) | As many values as you like |
| [A value that may be missing](#a-value-that-may-be-missing) | `option` and `result` |
| [Kinds of your own](#kinds-of-your-own) | `datatype` and `type` |
| [Values that change](#values-that-change) | `ref` and arrays |
| [Names in a group](#names-in-a-group) | `structure` |
| [What stops a program](#what-stops-a-program) | A number too large, a list too short |
| [Coming from another language](#coming-from-another-language) | What to write in the place of `==`, `for` or `return` |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project
that needs no parts:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`: these programs switch no pin. Then put the example into `try.sml`, in the
place of all that is there, and type `smlm run`. Each line that a program says comes behind `main:`, the name of the
process, which this page leaves out.

## Names

`val` gives a value a name.

```sml
val room = "kitchen"
val warm = 25

(* Everything between these signs is a note for people. *)
fun main () =
  let
    val limit = warm + 3
    val text = "in the " ^ room
  in
    Log.line (text ^ ": " ^ Int.toString limit)
  end
```

```text
in the kitchen: 28
```

- A program is a row of declarations, `val` and `fun`. It begins with the function `main`. Here `main` has empty
  parentheses, since these programs need nothing from the board.
- `let ... in ... end` gives names that hold only between `let` and `end`. What stands behind `in` is the
  result.
- The name behind `val` begins with a small letter. A capital there is a case, such as `SOME` or one of [your
  own](#kinds-of-your-own).
- A name can be used only below the place that declares it.
- A name keeps its value. Nothing changes `warm` later. For a value that changes, see [Values that
  change](#values-that-change).
- A `val` outside every function is worked out on your computer, when the program is built. So it can hold a
  number, a text or a list, but not `Log.line "x"`: nobody could hear it.

## Kinds of values

The compiler finds out the kind of each value, its **type**, by itself. You meet the names of types in messages,
and you can write one behind a `:` where you want to be sure, as in `val warm : int = 25`.

| Type | A value | What it is |
|---|---|---|
| `int` | `25` | A whole number from -2147483648 to 2147483647 |
| `int` | `~5` | The sign of a number below zero is `~` |
| `int` | `0x3C` | The number 60, written as makers of parts write it |
| `real` | `21.5` | A number with a point. `2` is no `real`, and `2.0` is one |
| `bool` | `true` | Yes, and `false` is no |
| `string` | `"warm"` | A text |
| `char` | `#"w"` | One character of a text |
| `u8` | `200` | A whole number from 0 to 255: one byte, as parts send them |
| `unit` | `()` | Nothing to tell. A step such as `Log.line "x"` gives it |
| `int list` | `[3, 1, 2]` | A list of whole numbers |
| `int * string` | `(3, "warm")` | Two values together |

Whole numbers and numbers with a point do not mix by themselves:

```sml
fun main () =
  ( Log.line (Real.toString (Real.fromInt 3 / 2.0))
  ; Log.line (Int.toString (Real.round 21.7))
  ; Log.line (Int.toString (Real.floor 21.7)) )
```

```text
1.5
22
21
```

`Real.fromInt` makes a `real` of an `int`. `Real.round` gives the nearest `int`, and of two that are
equally near the even one: 2.5 gives 2, and 3.5 gives 4. `Real.floor` gives the one below. [Numbers](numbers.md) has
the other types, and every function for them.

In a text, `\n` is a new line, `\"` is a quotation mark, and `\\` is one `\`. [Text](text.md) has the others, and every
function for texts and characters.

## Signs

| You write | It gives |
|---|---|
| `2 + 3 * 4` | `14` |
| `(2 + 3) * 4` | `20` |
| `5 - 8` | `~3` |
| `7 div 2` | `3` |
| `7 mod 2` | `1` |
| `~7 div 2` | `~4` |
| `~7 mod 2` | `1` |
| `7.0 / 2.0` | `3.5` |
| `~(2 + 3)` | `~5` |
| `3 < 4` | `true` |
| `3 >= 4` | `false` |
| `3 = 4` | `false` |
| `3 <> 4` | `true` |
| `"apple" < "pear"` | `true` |
| `3 < 4 andalso 4 < 5` | `true` |
| `3 > 4 orelse 4 < 5` | `true` |
| `not (3 = 4)` | `true` |
| `"warm" ^ "er"` | `"warmer"` |
| `size "warm"` | `4` |
| `1 :: [2, 3]` | `[1, 2, 3]` |
| `[1] @ [2, 3]` | `[1, 2, 3]` |

- `div` and `mod` divide whole numbers and give the whole part and the rest. `div` rounds down below zero too, as
  Python does and C does not. `/` divides numbers with a point.
- `=` compares and never changes anything. It works for whole numbers, texts, characters, `bool` and
  [kinds of your own](#kinds-of-your-own) of which no case carries a value. For another
  value the message says what to do, and [the table at the end](#coming-from-another-language) has examples.
- `=` has to know what it compares. A function that does nothing else says so: `fun same (a : int, b) = a = b`.
- `andalso` looks at its right side only if the left one is true, and `orelse` only if it is false.

## Functions

`fun` gives a function a name. What stands behind the `=` is its result. There is no word for "return".

```sml
fun double n = 2 * n

fun area (wide, high) = wide * high

fun fahrenheit (celsius : real) = celsius * 1.8 + 32.0

fun main () =
  ( Log.line (Int.toString (double 21))
  ; Log.line (Int.toString (area (3, 4)))
  ; Log.line (Int.toString (double (area (3, 4))))
  ; Log.line (Real.toString (fahrenheit 20.0)) )
```

```text
42
12
24
68
```

- A function stands before its value, with a blank between: `double 21`. Parentheses are needed only
  around a value that is itself worked out: `double (area (3, 4))`.
- `double n + 1` is `(double n) + 1`: the function comes first.
- Several values go in together, in parentheses, with a `,` between.
- `+`, `-` and `*` work for `int` where nothing says otherwise. A function for another type says so with a `:`, as
  `fahrenheit` does. There the `1.8` would have said it too.
- Two functions that use each other are joined with `and` in the place of the second `fun`.

A function can be a value too. `fn` makes one that needs no name:

```sml
fun twice (f, n) = f (f n)

fun main () =
  ( Log.line (Int.toString (twice (fn n => n * 10, 7)))
  ; List.app (fn name => Log.line ("hello " ^ name)) ["Ada", "Alan"] )
```

```text
700
hello Ada
hello Alan
```

## Choices

`if` needs its `else`, since it always gives a result:

```sml
fun feel n = if n > 25 then "warm" else if n < 15 then "cold" else "good"

fun main () =
  ( Log.line (feel 30)
  ; if feel 20 = "good" then Log.line "stay" else () )
```

```text
warm
stay
```

`()` is "do nothing".

`case` compares a value with one pattern after another and takes the first that fits:

```sml
fun name n =
  case n of
    0 => "none"
  | 1 => "one"
  | n if n < 0 => "less than none"
  | _ => "many"

fun main () = List.app (fn n => Log.line (name n)) [1, ~4, 12]
```

```text
one
less than none
many
```

- `_` fits everything. A name with a small letter fits everything too, and holds the value behind the `=>`.
- `if` in a pattern asks for one thing more.
- The patterns must leave nothing out. The compiler names what is missing:

```sml
fun name n =
  case n of
    0 => "none"
  | 1 => "one"

fun main () = Log.line (name 1)
```

```text
smlmc build: try.sml:2:3: this match is not exhaustive: no rule matches 2
2 |   case n of
      ^^^^^^^^^
```

- A `case` inside a `case` stands in parentheses. Without them the inner one takes the patterns that follow.

A function can have the patterns in itself, each behind a `|` and its name again:

```sml
fun name 0 = "none"
  | name 1 = "one"
  | name _ = "many"

fun main () = Log.line (name 5)
```

```text
many
```

## Several steps

Steps stand in parentheses, with a `;` between. The result is that of the last one.

```sml
fun noisy n =
  ( Log.line "working"
  ; Log.line "done"
  ; n + 1 )

fun main () = Log.line (Int.toString (noisy 4))
```

```text
working
done
5
```

Between `in` and `end` the `;` works without the parentheses. There is no `;` behind the last step.

Several steps behind `then`, `else`, `do` or `=>` need parentheses of their own. Without them only the first
step belongs there, and what follows is done in any case:

```sml
fun main () =
  let
    val n = 3
  in
    if n > 5 then Log.line "big" else Log.line "small";
    Log.line "always";
    if n > 5 then (Log.line "very"; Log.line "big") else ()
  end
```

```text
small
always
```

Without the parentheses around its steps a function ends at the first `;`, and the compiler takes the next
step for something that belongs to no function:

```sml
fun main () =
  Log.line "one";
  Log.line "two"
```

```text
smlmc build: try.sml:3:3: SML/M has no bare top-level expression: write `val _ = e`
3 |   Log.line "two"
      ^^^^^^^^^^^^^^
```

What helps here is not the `val _ = e` of the message but a `(` before the first step and a `)` behind the last.

## Again and again

A function that ends with itself is a loop. What changes from round to round goes in as a value:

```sml
fun down 0 = Log.line "go"
  | down n = (Log.line (Int.toString n); down (n - 1))

fun sum (n, total) = if n = 0 then total else sum (n - 1, total + n)

fun main () =
  ( down 3
  ; Log.line (Int.toString (sum (1000, 0))) )
```

```text
3
2
1
go
500500
```

Such a loop can run for ever and takes no more memory in each round, as long as the call of itself is the
last thing it does. `n + sum (n - 1)` is different: the `+` waits for each round to end, and the many that wait can
fill [the memory](#what-stops-a-program).

There is no `for`. For each value of a list there is [`List.app`](#lists). `while` is there, for [values that
change](#values-that-change).

## Values together

A **tuple** holds a few values in their order. A **record** gives each a name.

```sml
type size = {wide : int, high : int}

fun area {wide, high} = wide * high

fun taller (s : size) = {wide = #wide s, high = #high s + 1}

fun split n = (n div 10, n mod 10)

fun main () =
  let
    val card = {wide = 8, high = 5}
    val (tens, ones) = split 47
    val {high, ...} = taller card
  in
    Log.line (Int.toString (area card));
    Log.line (Int.toString tens ^ " and " ^ Int.toString ones);
    Log.line (Int.toString high)
  end
```

```text
40
4 and 7
6
```

- A pattern takes the values out: `(tens, ones)`, or `{wide, high}` with the names of the fields. `...` stands for
  the fields that you do not need.
- `#high s` is the field `high` of `s`. Other languages write `s.high`, which SML/M refuses.
- `#high` and `{high, ...}` need to know the whole record. If the function does not show it, say its type, as
  `taller` does.
- A record is never changed. `taller` makes a new one.

## Lists

A list holds any number of values of one type.

```sml
fun total [] = 0
  | total (first :: rest) = first + total rest

fun main () =
  let
    val temperatures = [21, 24, 19]
  in
    Log.line (Int.toString (total temperatures));
    Log.line (Int.toString (length temperatures));
    List.app (fn n => Log.line (Int.toString n)) (List.filter (fn n => n > 20) temperatures);
    Log.line (String.concatWith ", " (List.map Int.toString temperatures))
  end
```

```text
64
3
21
24
21, 24, 19
```

`[]` is the list without values. `first :: rest` is a list whose first value is `first`, and `rest` is the
list of the others.

| You write | It gives |
|---|---|
| `List.map (fn n => n * 2) [1, 2, 3]` | `[2, 4, 6]` |
| `List.filter (fn n => n > 1) [1, 2, 3]` | `[2, 3]` |
| `List.foldl (fn (n, sum) => n + sum) 0 [1, 2, 3]` | `6` |
| `List.tabulate (4, fn n => n * n)` | `[0, 1, 4, 9]` |
| `List.rev [1, 2, 3]` | `[3, 2, 1]` |
| `List.exists (fn n => n > 2) [1, 2, 3]` | `true` |
| `List.nth ([5, 6, 7], 0)` | `5` |

The first value has the number 0. [Many values, or none](many-values.md) has every function for lists, and says when to
take a vector or an array.

## A value that may be missing

A text need not be a number, and a list need not have what you look for. Then a function gives an
`option`: `SOME` with the value, or `NONE`.

```sml
fun read text =
  case Int.fromString text of
    SOME n => Log.line ("the number " ^ Int.toString n)
  | NONE => Log.line "no number"

fun main () =
  ( read "42"
  ; read "warm"
  ; Log.line (Int.toString (getOpt (Int.fromString "warm", 0))) )
```

```text
the number 42
no number
0
```

`getOpt (x, 0)` is the value in `x`, or `0` if there is none.

A `result` also says why there is no value: `Ok` with the value, or `Err` with the reason. Some functions for
parts give one. `val*` takes the value out of an `Ok`. At an `Err` the function ends there, and the `Err` is
its result:

```sml
fun half n = if n mod 2 = 0 then Ok (n div 2) else Err (Int.toString n ^ " is odd")

fun quarter n =
  let
    val* once = half n
    val* again = half once
  in
    Ok again
  end

fun say (Ok n) = Log.line (Int.toString n)
  | say (Err why) = Log.line why

fun main () = (say (quarter 12); say (quarter 6))
```

```text
3
3 is odd
```

## Kinds of your own

`datatype` makes a new type out of the cases that you name. A case can carry a value behind `of`.

```sml
datatype weather = Sun | Rain | Wind of int

fun advice Sun = "take a hat"
  | advice Rain = "take a coat"
  | advice (Wind speed) if speed > 60 = "stay at home"
  | advice (Wind _) = "take a kite"

fun main () = List.app (fn w => Log.line (advice w)) [Rain, Wind 20, Wind 90]
```

```text
take a coat
take a kite
stay at home
```

If you add a case later, the compiler names each place that leaves it out. A `_` leaves
nothing out, so it hides such a place.

Let each case begin with a capital. A capital in a pattern is always a case, so the compiler finds `Rian`, where
`rian` would be a name for any weather.

`type` gives a type that is there already a second name, as in `type size = {wide : int, high : int}`.

## Values that change

Most programs need none: a loop hands on what changes. Where you do want one, `ref` makes a place that holds a value.
`!` reads it, and `:=` puts another in.

```sml
fun main () =
  let
    val count = ref 0
    val rows = Array.array (3, 0)
  in
    while !count < 3 do
      ( Array.update (rows, !count, !count * 10)
      ; count := !count + 1 );
    Log.line (Int.toString (!count));
    Log.line (Int.toString (Array.sub (rows, 2)))
  end
```

```text
3
20
```

The parentheses behind `do` hold both steps of a round. Without them `count` would never
change, and the loop would never end.

An array is a row of such places. `Array.array (3, 0)` makes three, each with a `0`, and they have the numbers 0, 1
and 2.

A `ref` or an array is made inside a function. Outside, where everything is worked out before the program runs,
it is refused.

## Names in a group

A `structure` puts names that belong together under one name. `List`, `Log` and `Pin` are such groups.

```sml
structure Lamp = struct
  val name = "desk"
  fun say on = name ^ (if on then " on" else " off")
end

fun main () = Log.line (Lamp.say true)
```

```text
desk on
```

## What stops a program

Some mistakes show only when the program runs. It stops there, and `smlm run` says what happened. Of a program with
several processes the one that made the mistake stops.

| You write | The program stops, since |
|---|---|
| `1000000 * 1000000` | `a number left the range of its type (Overflow)` |
| `10 div (5 - 5)` | `it divided by zero (DivideByZero)` |
| `List.nth ([5, 6, 7], 3)` | `it went past the end of something (Bounds)` |
| `hd []` | `it went past the end of something (Bounds)` |
| `valOf NONE` | `it went past the end of something (Bounds)` |
| `let fun up n = 1 + up (n + 1) in up 0 end` | `it ran out of stack (StackLimit)` |
| `length (List.tabulate (100000, fn n => n))` | `it ran out of memory (HeapLimit)` |

Nothing in the process can catch this, so ask first: is the divisor 0, is the list empty?

Numbers of the type `u8` never stop a program that adds or takes away. They go round:

```sml
val last : u8 = 255

fun main () = Log.line (Int.toString (U8.toInt (last + 1)))
```

```text
0
```

## Coming from another language

| You wrote | The compiler says | Write |
|---|---|---|
| `a == 1` | `` there is no name `==` here; equality is written `=` `` | `a = 1` |
| `a != 1` | `` there is no name `!=` here; inequality is written `<>` `` | `a <> 1` |
| `a && b` | `` there is no name `&&` here; `andalso` joins two conditions that must both hold `` | `a andalso b` |
| `a or b` | `` there is no name `or` here; `orelse` joins two conditions of which one must hold `` | `a orelse b` |
| `not a = 1` | `` type mismatch in the two sides of `=`: expected bool * bool, found bool * int `` | `not (a = 1)` |
| `a % 2` | `` there is no name `%` here; `mod` gives the remainder of dividing two integers `` | `a mod 2` |
| `a / 2` | `` `div` divides integers `` | `a div 2` |
| `-a` | `` the sign of a negative number is `~`, as in `~1` `` | `~a` |
| `a += 1` | `` there is no name `+=` here; `:=` changes what a `ref` holds, as in `r := !r + 1` `` | `a := !a + 1` |
| `1 + 2.5` | `` a whole number is written with a point there, as 3.0 for 3 `` | `1.0 + 2.5` |
| `3000000000` | `` this literal is outside the range of int, -2147483648 to 2147483647 `` | `3000000000.0` |
| `"n " + "m"` | `` `+` does not apply to string; `^` joins strings `` | `"n " ^ "m"` |
| `"n " ^ 5` | `` `Int.toString` makes a string of an int `` | `"n " ^ Int.toString 5` |
| `'n'` | `` a string stands in double quotes, as `"a"`, and a character is written `#"a"` `` | `"n"` |
| `print "n"` | `` `print` is not offered, since a program on a board has no terminal: `Log.line` says one line of text `` | `Log.line "n"` |
| `val SIZE = 3` | `` there is no constructor `SIZE` here: a name for a value begins with a small letter `` | `val size = 3` |
| `return a` | `` there is no name `return` here; a function gives the value of its body, with no word for it `` | `a` |
| `if a then Log.line "n"` | `` an `else` is missing `` | `if a then Log.line "n" else ()` |
| `for n in a do Log.line n` | `` `in` is not expected here `` | `List.app (fn n => Log.line n) a` |
| `1.5 = 2.5` | `` `=` does not apply to floats; compare them with `Real.==` `` | `Real.== (1.5, 2.5)` |
| `[1] = [2]` | `` `=` does not apply to lists; compare them with `List.collate` `` | `List.collate Int.compare ([1], [2]) = EQUAL` |
| `(1, 2) = (1, 3)` | `` `=` does not apply to tuples; compare their components `` | `1 = 1 andalso 2 = 3` |
| `raise a` | `` SML/M has no exceptions, so no `raise` `` | `Err a` |
| `val SOME n = Int.fromString "5"` | `` this val pattern does not match every value: it does not match NONE `` | `val n = getOpt (Int.fromString "5", 0)` |
| `val count = ref 0` | `` creating a ref, which build-time evaluation may not run `` | `fun main () = let val count = ref 0 in count := !count + 1 end` |

A count that several functions use is made once, in `main`, and handed to them, as in `press count`. A function
that makes the `ref` itself makes a new one at each call, and it never gets past 1.

Notes in the way of C, `//` and `/* */`, are refused too. A note is `(* ... *)`.

A message has the place in front, and often a second hint behind. [A change, and a
mistake](../guide/3-a-change-and-a-mistake.md) shows how to read one.

## Know more

- You know Standard ML already: [Coming from Standard ML](standard-ml.md) tells what is different.
- Every type of number and every function for it: [Numbers](numbers.md).
- Every line that a `.toml` can have: [The project file](project-file.md).
- Texts, characters and every function for them: [Text](text.md).
- Lists, vectors, arrays, `option` and `result`, and every function for them: [Many values, or none](many-values.md).
- What a sensor or a radio sends, and what it wants to be sent: [Bytes](bytes.md).
- Processes that send each other messages: [Waiting for messages](waiting.md), and every function for them:
  [Processes and time](processes.md).
- Lines of text for you: [Saying a line of text](log.md).
- Pins and parts: [Where to go next](../guide/8-where-to-go-next.md#join-another-part), and every operation of each:
  [Every device](every-device.md).
