# Numbers

Which kinds of numbers there are, what each can hold, and every function for them. This page follows
[The language, piece by piece](the-language.md), which explains `val`, `fun`, `case` and the signs.

| Piece | For |
|---|---|
| [Which type to take](#which-type-to-take) | `int`, `real`, and the ones that parts ask for |
| [How a number is written](#how-a-number-is-written) | `~5`, `0x3C`, `2.0` |
| [Where a type ends](#where-a-type-ends) | What comes after the largest number |
| [Dividing](#dividing) | The whole part, the rest, and percentages |
| [From one type to another](#from-one-type-to-another) | `fromInt`, `toInt`, `toU8`, `truncate` |
| [Numbers with a point](#numbers-with-a-point) | Rounding, comparing, two places behind the point |
| [Single bits](#single-bits) | Switching one bit of a byte on or off |
| [By chance](#by-chance) | A throw of a die |
| [Every function for whole numbers](#every-function-for-whole-numbers) | `Int`, `I8` to `I64`, `U8` to `U64` |
| [Every function for numbers with a point](#every-function-for-numbers-with-a-point) | `Real`, `F32` |
| [Every function of `Math`](#every-function-of-math) | Angles, powers, roots |
| [What the compiler refuses](#what-the-compiler-refuses) | What to write in its place |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project
that needs no parts:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`, put the example into `try.sml`, in the place of all that is there, and type
`smlm run`. Each line that a program says comes behind `main:`, the name of the process, which this page leaves out.

To try a row of a table, make a text of what it gives. `Int.toString` does that for an `int`, `Real.toString` for a
`real`, `F32.toString` for an `f32` and `I64.toString` for an `i64`. A `u8` becomes an `int` first. For any other value,
such as `SOME 200` or `true`, ask with `case` whether it is the one you expect:

```sml
fun main () =
  ( Log.line (Int.toString (17 mod 5))
  ; Log.line (Real.toString (17.0 / 5.0))
  ; Log.line (Int.toString (U8.toInt (U8.truncate 300)))
  ; Log.line (case Int.toU8 200 of SOME 200 => "as expected" | _ => "something else") )
```

```text
2
3.4
44
as expected
```

## Which type to take

Take `int` for whole numbers and `real` for numbers with a point. Take another one when a part or a function asks
for it, or when you keep thousands of numbers and the memory gets short.

| Type | A value | What it is |
|---|---|---|
| `int` | `~2147483648` | A whole number from -2147483648 to 2147483647 |
| `i8` | `~128` | From -128 to 127 |
| `i16` | `~32768` | From -32768 to 32767, as many sensors send it |
| `i64` | `9223372036854775807` | Up to about 9 billion billions, and as far below zero |
| `u8` | `255` | From 0 to 255, one byte |
| `u16` | `65535` | From 0 to 65535, two bytes |
| `u32` | `4294967295` | From 0 to 4294967295, four bytes |
| `u64` | `18446744073709551615` | From 0 to about 18 billion billions |
| `real` | `21.5` | A number with a point, good to about 15 digits |
| `f32` | `21.5` | A number with a point, good to about 7 digits |

- The number in a name counts bits, and eight bits are a byte. An array of `f32` takes half the memory of
  one of `real`, and an array of `u8` a quarter of one of `int`.
- A `u` in front means "never below zero". These types are also the ones that have [single bits](#single-bits).
- Some have a second name: `i32` is `int`, `byte` is `u8`, `word` is `u32`, and `f64` is `real`.
- An `int` can count milliseconds for 24 days. For longer, count seconds, or take `i64`.

## How a number is written

| You write | It gives | What it is |
|---|---|---|
| `2 - 7` | `~5` | The sign of a number below zero is `~` |
| `0x3C` | `60` | A number in sixteens, as makers of parts write it |
| `1.5E3` | `1500.0` | 1.5 with the point moved three places to the right |
| `1.5E~3` | `0.0015` | And three places to the left |

A number has no type of its own until something asks for one. `200` is an `int`, and where a `u8` is asked for, the
same `200` is a `u8`. Where nothing asks, say it with a `:`

```sml
val full : u8 = 200

fun half (level : u8) = level div 2

fun main () =
  ( Log.line (Int.toString (U8.toInt (half full)))
  ; Log.line (Int.toString (U8.toInt (half 50))) )
```

```text
100
25
```

You may also meet `0w200` and `0wxC8` in programs of others. They are the same 200, for a type with a `u` only.

## Where a type ends

A number that is too large for its type is refused where you write it. One that only gets too large
while the program runs is another matter, and there the two families differ:

- `int`, `i8`, `i16` and `i64` **stop the program**.
- `u8`, `u16`, `u32` and `u64` **go round**: behind the largest number comes 0, and below 0 comes the largest. Nothing
  tells you.

```sml
fun up (n : u8) = n + 1

fun down (n : u8) = n - 1

fun main () =
  ( Log.line (Int.toString (U8.toInt (up 255)))
  ; Log.line (Int.toString (U8.toInt (down 0))) )
```

```text
0
255
```

| You write | The program stops, since |
|---|---|
| `2147483647 + 1` | `a number left the range of its type (Overflow)` |
| `100000 * 100000` | `a number left the range of its type (Overflow)` |
| `(100 : i8) + 100` | `a number left the range of its type (Overflow)` |
| `abs (~2147483647 - 1)` | `a number left the range of its type (Overflow)` |
| `7 div (5 - 5)` | `it divided by zero (DivideByZero)` |
| `7 mod (5 - 5)` | `it divided by zero (DivideByZero)` |
| `(7 : u8) div (5 - 5)` | `it divided by zero (DivideByZero)` |

So do sums with `int`, even about bytes, and make a `u8` of the result.

A `real` never stops a program by itself. `1.0 / 0.0` gives `inf`, which is larger than every number, and
`0.0 / 0.0` gives `nan`, which is no number at all. The program stops when you want a whole number of one of them.

## Dividing

| You write | It gives | What it does |
|---|---|---|
| `17 div 5` | `3` | The whole part |
| `17 mod 5` | `2` | The rest |
| `~7 div 2` | `~4` | `div` rounds down, below zero too |
| `~7 mod 2` | `1` | So the rest is never below zero, if you divide by a number above it |
| `Int.quot (~7, 2)` | `~3` | `Int.quot` cuts off what is behind the point, as C does |
| `Int.rem (~7, 2)` | `~1` | The rest that belongs to it |
| `30 * 255 div 100` | `76` | 30 percent of 255: multiply first |
| `30 div 100 * 255` | `0` | The other way round nothing is left |
| `17.0 / 5.0` | `3.4` | `/` is for numbers with a point |

## From one type to another

Types never mix by themselves. Four kinds of functions make one of another, and they differ in what they do with a number
that does not fit:

| You write | It gives | What it does |
|---|---|---|
| `U8.fromInt 200` | `200` | A `u8` of an `int`. **Stops the program** at a number that does not fit |
| `U8.toInt 200` | `200` | An `int` of a `u8` |
| `Int.toU8 200` | `SOME 200` | A `u8` of an `int`, if it fits |
| `Int.toU8 300` | `NONE` | It does not |
| `U8.truncate 300` | `44` | Keeps the lowest eight bits and drops the rest: 300 is 256 and 44 |
| `I8.fromBits 0xF0` | `~16` | The same eight bits, read as a number that can be below zero |
| `I8.toBits ~16` | `0xF0` | And back |

- Every type has its `fromInt` and `toInt`. Between two of the small types, `i8`, `i16`, `u8` and `u16`, go by `int`:
  `U16.fromInt (U8.toInt x)`. All that they hold fits into an `int`.
- An `i64`, a `u32` or a `u64` can be too large for an `int`, and then `toInt` stops the program. Take one of the
  functions of the next line for them.
- Every type has a `to` with the name of every other type, such as `Int.toI16` or `U32.toI64`. Each gives an `option`.
- `Real.fromInt` and `Real.round` lead to a number with a point and back.

```sml
(* A percentage as the brightness of a light, from 0 to 255. *)
fun brightness percent = U8.fromInt (percent * 255 div 100)

fun try n =
  case Int.toU8 n of
    SOME _ => Log.line (Int.toString n ^ " fits into a byte")
  | NONE => Log.line (Int.toString n ^ " does not fit")

fun main () =
  ( Log.line (Int.toString (U8.toInt (brightness 50)))
  ; try 255
  ; try 256 )
```

```text
127
255 fits into a byte
256 does not fit
```

| You write | The program stops, since |
|---|---|
| `U8.fromInt 256` | `a number left the range of its type (Overflow)` |
| `U8.fromInt ~1` | `a number left the range of its type (Overflow)` |
| `U32.toInt 3000000000` | `a number left the range of its type (Overflow)` |
| `Int.fromLarge 3000000000` | `a number left the range of its type (Overflow)` |

A number becomes a text with `toString`, and a text a number with `fromString`. **`U8.toString` and those of the other
types with a `u` write in sixteens**. For the usual digits make another type of the number first:

| You write | It gives | What it does |
|---|---|---|
| `U8.toString 60` | `"3C"` | In sixteens |
| `Int.toString (U8.toInt 60)` | `"60"` | For a `u8` or a `u16` |
| `I64.toString (valOf (U32.toI64 3000000000))` | `"3000000000"` | For a `u32`, which always fits into an `i64` |
| `I64.toString 9000000000` | `"9000000000"` | An `i64` needs nothing else |

## Numbers with a point

| You write | It gives | What it does |
|---|---|---|
| `Real.round 21.7` | `22` | The nearest whole number |
| `Real.round 2.5` | `2` | Of two that are equally near, the even one |
| `Real.floor 21.7` | `21` | The one below |
| `Real.floor ~21.7` | `~22` | Below zero too |
| `Real.ceil 21.2` | `22` | The one above |
| `Real.trunc ~21.7` | `~21` | Cuts off what is behind the point |
| `Real.fmt (StringCvt.FIX (SOME 1)) 21.0` | `"21.0"` | A text with one place behind the point |
| `Real.fmt (StringCvt.FIX (SOME 1)) 21.46` | `"21.5"` | Rounded |
| `Real.fmt (StringCvt.FIX (SOME 1)) 0.75` | `"0.7"` | A last 5 with nothing behind it is dropped, where C and `Real.round` may go up |
| `Real.toString 21.0` | `"21"` | A short text, without zeros at the end |
| `Real.toString 100000.0` | `"1E5"` | It may take the way with an `E`. `Real.fmt` with `FIX` never does |
| `Real.toString (2.0 / 3.0)` | `"0.666666666667"` | With twelve digits at the most |

`floor`, `ceil`, `trunc`, `round` and `real` work without the `Real.` too, and `real` is `Real.fromInt`.

Most numbers with a point are held only nearly. So ask whether two are close, not whether they are the same:

```sml
fun close (a, b) = abs (a - b) < 0.001

fun say yes = Log.line (if yes then "yes" else "no")

fun main () =
  ( say (Real.== (0.1 + 0.2, 0.3))
  ; say (close (0.1 + 0.2, 0.3))
  ; Log.line (Int.toString (Real.floor (0.29 * 100.0)))
  ; Log.line (Int.toString (Real.round (0.29 * 100.0))) )
```

```text
no
yes
28
29
```

| You write | The program stops, since |
|---|---|
| `Real.round 3000000000.0` | `a number left the range of its type (Overflow)` |
| `Real.floor (1.0 / 0.0)` | `a number left the range of its type (Overflow)` |
| `Real.trunc (0.0 / 0.0)` | `a number left the range of its type (Overflow)` |
| `Real.fmt (StringCvt.FIX (SOME ~1)) 21.0` | `it went past the end of something (Bounds)` |

## Single bits

A byte is a row of eight bits, each 1 or 0. Parts often give each bit a meaning of its own: bit 0 is "ready", bit 3 is
"battery low". Bit 0 is the last one and counts 1, bit 1 counts 2, bit 2 counts 4, and so on. In sixteens each sign
stands for four bits, which is why parts are described that way.

```sml
fun bit n = U8.shiftLeft (1, U32.fromInt n)

fun on (byte, n) = U8.orb (byte, bit n)
fun off (byte, n) = U8.andb (byte, U8.notb (bit n))
fun turn (byte, n) = U8.xorb (byte, bit n)
fun isOn (byte, n) = U8.andb (byte, bit n) <> 0

fun bits byte = String.concat (List.tabulate (8, fn n => if isOn (byte, 7 - n) then "1" else "0"))

fun main () =
  ( Log.line (bits 0x81)
  ; Log.line (bits (on (0x81, 3)))
  ; Log.line (bits (off (0x81, 0)))
  ; Log.line (bits (turn (0x81, 7))) )
```

```text
10000001
10001001
10000000
00000001
```

| You write | It gives | What it does |
|---|---|---|
| `U8.andb (0xF0, 0x3C)` | `0x30` | 1 where both have a 1 |
| `U8.orb (0xF0, 0x3C)` | `0xFC` | 1 where one or both have a 1 |
| `U8.xorb (0xF0, 0x3C)` | `0xCC` | 1 where the two differ |
| `U8.notb 0x0F` | `0xF0` | Each 1 becomes 0, and each 0 becomes 1 |
| `U8.shiftLeft (0x81, 1)` | `0x02` | Moves all to the left. What falls out is gone, and 0 comes in |
| `U8.shiftRight (0x81, 1)` | `0x40` | The same to the right |
| `U8.shiftRight (0x81, 8)` | `0` | Eight steps or more leave nothing |
| `U8.shiftRightArithmetic (0x81, 1)` | `0xC0` | To the right, and what comes in is a copy of the first bit |

How far to move is a `u32`. A number that you write is one by itself, and an `int` with a name needs `U32.fromInt`, as in
`bit`. None of these functions ever stops a program.

`int` has none of them. `Int.toBits` gives its bits as a `u32`, and `Int.fromBits` makes an `int` of them again.

Many sensors send a number in two bytes, the upper one first. This puts them together, and [Bytes](bytes.md) has a shorter
way:

```sml
fun joined (high, low) =
  U16.orb (U16.shiftLeft (U16.fromInt (U8.toInt high), 8), U16.fromInt (U8.toInt low))

fun reading (high, low) = I16.toInt (I16.fromBits (joined (high, low)))

fun main () =
  ( Log.line (Int.toString (reading (0x01, 0x10)))
  ; Log.line (Int.toString (reading (0xFF, 0xF0))) )
```

```text
272
~16
```

For a part whose number is never below zero, leave out `I16.fromBits` and write `U16.toInt (joined (high, low))`.

## By chance

`Random` has one function. `Random.below n` is one of the `n` numbers from 0 to `n - 1`, each as likely as any other. So a
throw of a die is `Random.below 6 + 1`.

| You write | It gives | What it does |
|---|---|---|
| `Random.below 1` | `0` | There is only one number below 1 |
| `Random.below 6 < 6` | `true` | It is always below the 6 |

| You write | The program stops, since |
|---|---|
| `Random.below 0` | `it went past the end of something (Bounds)` |

[Numbers by chance](chance.md) has more, and says what they are not good for.

## Every function for whole numbers

Each type has a group of functions with its name in capitals: `Int` for `int`, `I8` for `i8`, `U8` for `u8`, and so on. The
tables show the functions with one of them, and each row holds for every group in the head of its table.
`I32` is `Int` under a second name.

These are in every group:

| With `Int`, `I8`, `I16`, `I64`, `U8`, `U16`, `U32` or `U64` | It gives | What it does |
|---|---|---|
| `Int.max (3, 7)` | `7` | The larger one |
| `Int.min (3, 7)` | `3` | The smaller one |
| `Int.compare (3, 7)` | `LESS` | Or `EQUAL`, or `GREATER`, for functions that sort |
| `Int.fromInt 5` | `5` | Of an `int`. Stops the program at a number that does not fit |
| `Int.toInt 5` | `5` | An `int`. `I64`, `U32` and `U64` stop the program at a number that does not fit |
| `Int.toLarge 5` | `5` | The largest type of its family, `i64` or `u64`. Always fits |
| `Int.truncate 5` | `5` | Of the largest type of its family, the lowest bits, as many as the type has. Never stops |

These have a sign:

| With `Int`, `I8`, `I16` or `I64` | It gives | What it does |
|---|---|---|
| `Int.toString ~5` | `"~5"` | The number as a text |
| `Int.fromString "42 cm"` | `SOME 42` | The number at the beginning of a text. Blanks in front and a `~`, `-` or `+` may be there |
| `Int.fromString "warm"` | `NONE` | There is none |
| `Int.abs ~5` | `5` | Without the sign. Stops the program at the lowest number of the type. `abs` is the same |
| `Int.~ 5` | `~5` | The other sign. Stops there too. `~` is the same |
| `Int.sign ~5` | `~1` | 1 above zero, 0 at zero, ~1 below, always as an `int` |
| `Int.sameSign (3, ~7)` | `false` | Whether both have the same `sign` |
| `Int.quot (~7, 2)` | `~3` | Divides and cuts off. Stops the program at a 0, and where the lowest number is divided by ~1 |
| `Int.rem (~7, 2)` | `~1` | The rest of `quot`. Stops the program at a 0 |
| `Int.fromLarge 5` | `5` | Of an `i64`. Stops the program at a number that does not fit |
| `Int.toBits 5` | `5` | The same bits as the type with a `u` of the same size |
| `Int.fromBits 5` | `5` | And back |

`fromString` stops the program at a number too large for the type. A text from a person can be any length, so look at its
`size` first.

| You write | It gives | What it is |
|---|---|---|
| `Int.minInt` | `SOME ~2147483648` | The lowest `int` |
| `Int.maxInt` | `SOME 2147483647` | The largest `int` |
| `Int.precision` | `SOME 32` | How many bits an `int` has |
| `I8.minInt` | `SOME ~128` | The lowest `i8` |
| `I8.maxInt` | `SOME 127` | The largest `i8` |
| `I8.precision` | `SOME 8` | 8 bits |
| `I16.minInt` | `SOME ~32768` | The lowest `i16` |
| `I16.maxInt` | `SOME 32767` | The largest `i16` |
| `I16.precision` | `SOME 16` | 16 bits |
| `I64.minInt` | `SOME ~9223372036854775808` | The lowest `i64` |
| `I64.maxInt` | `SOME 9223372036854775807` | The largest `i64` |
| `I64.precision` | `SOME 64` | 64 bits |

They are an `option`, so `valOf Int.maxInt` is the number itself.

These have no sign:

| With `U8`, `U16`, `U32` or `U64` | It gives | What it does |
|---|---|---|
| `U8.toString 0x3C` | `"3C"` | The number as a text, in sixteens |
| `U8.fromString "3C"` | `SOME 0x3C` | Reads sixteens, with or without `0x` in front. Stops the program at a number too large for the type |
| `U8.fromString "warm"` | `NONE` | There is no number |
| `U8.andb (0xC, 0xA)` | `0x8` | 1 where both have a 1. See [Single bits](#single-bits) |
| `U8.orb (0xC, 0xA)` | `0xE` | 1 where one or both have a 1 |
| `U8.xorb (0xC, 0xA)` | `0x6` | 1 where the two differ |
| `U8.notb (U8.notb 5)` | `5` | Each bit becomes the other one, and twice changes nothing |
| `U8.shiftLeft (5, 3)` | `40` | Moves the bits three places to the left |
| `U8.shiftRight (40, 3)` | `5` | And to the right |
| `U8.shiftRightArithmetic (40, 3)` | `5` | To the right, with copies of the first bit |
| `U8.~ 5 + 5` | `0` | What is missing to go round to 0. `~` is the same |

| You write | It gives | What it is |
|---|---|---|
| `U8.wordSize` | `8` | How many bits a `u8` has |
| `U16.wordSize` | `16` | Of a `u16` |
| `U32.wordSize` | `32` | Of a `u32` |
| `U64.wordSize` | `64` | Of a `u64` |

These lead from each type to every other, and give `NONE` for a number that does not fit. None is there for the type
itself, so there is no `U8.toU8`, and `Int` has no `toI32`:

| With `Int`, `I8`, `I16`, `I64`, `U8`, `U16`, `U32` or `U64` | It gives | What it does |
|---|---|---|
| `Int.toI8 100` | `SOME 100` | An `i8`, from -128 to 127 |
| `Int.toI16 100` | `SOME 100` | An `i16` |
| `Int.toI64 100` | `SOME 100` | An `i64` |
| `Int.toU8 100` | `SOME 100` | A `u8` |
| `Int.toU16 100` | `SOME 100` | A `u16` |
| `Int.toU32 100` | `SOME 100` | A `u32` |
| `Int.toU64 100` | `SOME 100` | A `u64` |

| With `U32`, `I8`, `I16`, `I64`, `U8`, `U16` or `U64` | It gives | What it does |
|---|---|---|
| `U32.toI32 100` | `SOME 100` | An `int`. `U32.toInt` gives it without the `SOME` |

| You write | It gives | What it does |
|---|---|---|
| `Int.toI8 200` | `NONE` | An `i8` ends at 127 |
| `Int.toU16 ~1` | `NONE` | None of the types with a `u` goes below zero |

## Every function for numbers with a point

`Real` is for `real`, and `F32` has the same functions for `f32`. `F64` is `Real` under a second name.

| With `Real` or `F32` | It gives | What it does |
|---|---|---|
| `Real.fromInt 3` | `3.0` | Of an `int`, the nearest there is |
| `Real.fromLargeInt 3` | `3.0` | Of an `i64`, the nearest there is |
| `Real.floor 2.5` | `2` | The `int` below. This and the next three stop the program where no `int` is near |
| `Real.ceil 2.5` | `3` | The `int` above |
| `Real.trunc ~2.5` | `~2` | The `int` that is left without what is behind the point |
| `Real.round 3.5` | `4` | The nearest `int`, and of two the even one |
| `Real.toString 2.5` | `"2.5"` | The number as a text, with twelve digits at the most, and nine of an `f32` |
| `Real.fmt (StringCvt.FIX (SOME 2)) 2.5` | `"2.50"` | With so many places behind the point. Stops the program at a count below 0, or one so large that the text finds no room |
| `Real.fmt (StringCvt.SCI (SOME 2)) 2500.0` | `"2.50E3"` | With one digit in front of the point, and how far to move it. Stops as `FIX` does |
| `Real.max (1.5, 2.5)` | `2.5` | The larger one |
| `Real.min (1.5, 2.5)` | `1.5` | The smaller one |
| `Real.abs ~2.5` | `2.5` | Without the sign. `abs` is the same |
| `Real.~ 2.5` | `~2.5` | The other sign. `~` is the same |
| `Real.== (0.5, 0.5)` | `true` | Whether both are the same. See [close](#numbers-with-a-point) |
| `Real.!= (0.5, 0.5)` | `false` | Whether they differ |
| `Real.compareReal (1.5, 2.5)` | `IEEEReal.LESS` | Or `IEEEReal.EQUAL`, `IEEEReal.GREATER`, and `IEEEReal.UNORDERED` where one is `nan` |
| `Real.isNan (0.0 / 0.0)` | `true` | Whether it is `nan` |
| `Real.isFinite (1.0 / 0.0)` | `false` | Whether it is a number, neither `nan` nor `inf` nor `~inf` |
| `Real.signBit ~2.5` | `true` | Whether it has the sign `~`, which `~0.0` has too |
| `Real.toString Real.nan` | `"nan"` | No number at all |
| `Real.toString Real.posInf` | `"inf"` | Above every number |
| `Real.toString Real.negInf` | `"~inf"` | Below every number |
| `Real.fromBits (Real.toBits 2.5)` | `2.5` | The bits that hold the number, a `u64` of a `real` and a `u32` of an `f32`, and back |
| `Real.radix` | `2` | It is held in twos |

In `max` and `min` a `nan` loses against every number. With `<`, `>`, `<=`, `>=` and `Real.==` a `nan` gives
`false`, even beside itself.

Here the two differ:

| You write | It gives | What it does |
|---|---|---|
| `F32.fromReal 21.7` | `21.7` | An `f32` of a `real`, the nearest there is |
| `Real.toString (F32.toLarge 21.7)` | `"21.7000007629"` | A `real` of an `f32`. The 21.7 was held with fewer digits |
| `Real.toLarge 21.7` | `21.7` | Changes nothing |
| `Real.precision` | `53` | How many bits hold the digits, about 15 of them |
| `F32.precision` | `24` | About 7 digits |
| `Real.toString Real.maxFinite` | `"1.79769313486E308"` | The largest `real` |
| `F32.toString F32.maxFinite` | `"3.4028235E38"` | The largest `f32` |
| `Real.toString Real.minPos` | `"5E~324"` | The smallest `real` above zero |
| `F32.toString F32.minPos` | `"1E~45"` | The smallest `f32` above zero |
| `Real.toString Real.minNormalPos` | `"2.22507385851E~308"` | The smallest `real` that still has all its digits |
| `F32.toString F32.minNormalPos` | `"1.1754944E~38"` | And the smallest `f32` that has them |

There is no function yet that reads a number with a point out of a text.
[Text](text.md#a-number-out-of-a-text) has one that you can copy.

## Every function of `Math`

They take and give a `real`. None of them ever stops a program. `F32.Math` has the same six for `f32`, and `Real.Math` is
`Math` under a second name.

| You write | It gives | What it does |
|---|---|---|
| `Math.sin 1.0` | `0.841470984808` | The sine of an angle |
| `Math.cos 1.0` | `0.540302305868` | The cosine |
| `Math.atan2 (1.0, 1.0)` | `0.785398163397` | The angle of a point, from how far up it lies and how far to the right |
| `Math.pow (2.0, 10.0)` | `1024.0` | 2 multiplied with itself ten times |
| `Math.pow (9.0, 0.5)` | `3.0` | The square root |
| `Math.exp 1.0` | `2.71828182846` | e to the power of a number |
| `Math.ln 10.0` | `2.30258509299` | The other way round: which power of e gives 10 |
| `Real.toString (Math.ln 0.0)` | `"~inf"` | Below every number |
| `Real.toString (Math.ln ~1.0)` | `"nan"` | A number below zero has none |
| `Real.toString (Math.pow (~9.0, 0.5))` | `"nan"` | Nor has it a square root |

With an `f32` there are fewer digits:

| You write | It gives | What it does |
|---|---|---|
| `F32.Math.sin 1.0` | `0.84147096` | The sine |
| `F32.Math.cos 1.0` | `0.5403023` | The cosine |
| `F32.Math.atan2 (1.0, 1.0)` | `0.7853982` | The angle of a point |
| `F32.Math.pow (2.0, 10.0)` | `1024.0` | 2 multiplied with itself ten times |
| `F32.Math.exp 1.0` | `2.7182817` | e to the power of a number |
| `F32.Math.ln 10.0` | `2.3025851` | Which power of e gives 10 |

Angles are not in degrees. Half a turn is 180 degrees, and here it is π. No function gives π, but `atan2` can:

```sml
val pi = 4.0 * Math.atan2 (1.0, 1.0)

fun radians degrees = degrees * pi / 180.0

fun main () =
  ( Log.line (Real.toString pi)
  ; Log.line (Real.toString (Math.sin (radians 30.0)))
  ; Log.line (Real.toString (Math.atan2 (3.0, 4.0) * 180.0 / pi)) )
```

```text
3.14159265359
0.5
36.8698976458
```

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `U8.fromInt 5 + 256` | `` this literal is outside the range of u8, 0 to 255 `` | `U8.toInt 5 + 256` |
| `U8.toInt 5 + (5 : u8)` | `` `U8.toInt` makes an int of a u8 `` | `U8.toInt 5 + U8.toInt 5` |
| `0xFFFFFFFF` | `` this literal is outside the range of int, -2147483648 to 2147483647 `` | `(0xFFFFFFFF : u32)` |
| `Int.andb (a, 1)` | `` `Int` has no `andb` `` | `U32.andb (Int.toBits a, 1)` |
| `U8.fromLarge a` | `` an unsigned structure has no `fromLarge`, because SML's keeps the low bits: `truncate` does that `` | `U8.truncate a` |
| `3 * 1.5` | `` a whole number is written with a point there, as 3.0 for 3 `` | `3.0 * 1.5` |
| `Real.toString 5` | `` a real is written with a point, as 2.0; `Real.fromInt` makes a real of an int `` | `Real.toString 5.0` |
| `7.5 mod 2.0` | `` `mod` does not apply to real `` | `7.5 - 2.0 * Real.fromInt (Real.floor (7.5 / 2.0))` |
| `Real.compare (a, 1.0)` | `` `Real.compare` is not offered, since it fails on a NaN: `Real.compareReal` cannot `` | `Real.compareReal (a, 1.0)` |
| `Real.sign a` | `` `Real.sign` is not offered, since it fails on a NaN `` | `Real.compareReal (a, 0.0)` |
| `Math.sqrt a` | `` `Math` has no `sqrt` `` | `Math.pow (a, 0.5)` |
| `Math.pi` | `` `Math` has no `pi` `` | `4.0 * Math.atan2 (1.0, 1.0)` |

Put a point between two digits: neither `.5` nor `5.` is a number, and `0.5` and `5.0` are. There is no way to write a
number in twos, as `0b101`, nor one with signs between its digits, as `1_000`.
