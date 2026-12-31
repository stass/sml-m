# Bytes

How to read what a sensor or a radio sends, how to put together what it wants to be sent, and every function for it.
This page follows [The language, piece by piece](the-language.md), which explains `val`, `fun` and `case`, and
[Numbers](numbers.md), which explains `u8` and `0x3C`.

| Piece | For |
|---|---|
| [What bytes are](#what-bytes-are) | A row of numbers from 0 to 255, and how to see one |
| [Taking bytes apart](#taking-bytes-apart) | The numbers in a sensor's answer |
| [Putting bytes together](#putting-bytes-together) | A message for a part |
| [Every kind of field](#every-kind-of-field) | `u8`, `i16le`, `bytes(n)`, `pad(4)` |
| [A length inside the message](#a-length-inside-the-message) | Messages that are not all equally long |
| [Bytes that arrive in pieces](#bytes-that-arrive-in-pieces) | `parse`: is it all there yet? |
| [Asking a part](#asking-a-part) | The way to a sensor on two wires and back |
| [Every function of `Bytes`](#every-function-of-bytes) | Whole bytes |
| [Every function of `Bits`](#every-function-of-bits) | Single bits, any number of them |
| [Every function of `Buffer`](#every-function-of-buffer) | Writing into what a part is sent |
| [Every reason of `Parse`](#every-reason-of-parse) | Why a message can never fit |
| [What stops a program](#what-stops-a-program) | A piece that is not there, a number too large |
| [What the compiler refuses](#what-the-compiler-refuses) | What to write in its place |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project
that needs no parts:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`, put the example into `try.sml`, in the place of all that is there, and type `smlm run`.
Each line that a program says comes behind `main:`, the name of the process, which this page leaves out. Only the
examples of [Asking a part](#asking-a-part) and of [`Buffer`](#every-function-of-buffer) need a part. Each has a project
file in front, which goes into `try.toml`. Empty that file again for the next example.

## What bytes are

A byte is a number from 0 to 255, a `u8`. Parts send several of them one behind the other, and such a row is a value of
the type `bytes`. No function shows its numbers as a text, so take this `hex` along when you want to see what came:

```sml
(* One byte in two signs, as data sheets write it. *)
fun two (b : u8) = if b < 16 then "0" ^ U8.toString b else U8.toString b

(* All of them.  The `foldr` makes a list of the bytes. *)
fun hex b = String.concatWith " " (List.map two (Bytes.foldr (op ::) [] b))

fun main () =
  ( Log.line (hex (Bytes.fromList [1, 16, 255]))
  ; Log.line (hex (String.toBytes "hi")) )
```

```text
01 10 FF
68 69
```

- The first byte has the number 0.
- Bytes never change. A function that seems to change some makes new ones.
- A text is made of bytes too, and the two lead to each other:

| You write | It gives | What it does |
|---|---|---|
| `String.toBytes "hi"` | `<<0x68:u8, 0x69:u8>>` | The bytes of a text |
| `valOf (String.fromBytes (Bytes.fromList [0x68, 0x69]))` | `"hi"` | An `option`: the text, if the bytes are one |
| `String.fromBytes (Bytes.fromList [0xFF])` | `NONE` | These are none |

The tables of this page write bytes as `<<0x68:u8, 0x69:u8>>`. That is a pattern, so to try a row, ask with `case`
whether it fits.

## Taking bytes apart

A data sheet says what each bit of an answer means. A pattern between `<<` and `>>` says the same to the program. This
sensor sends the temperature in sixteenths of a degree: twelve bits with a sign, and four behind them that mean
nothing.

```sml
fun temperature (reply : bytes) =
  case reply of
    <<count:i12, _:u4>> => SOME (Real.fromInt (I16.toInt count) / 16.0)
  | _ => NONE

fun say reply =
  case temperature reply of
    SOME degrees => Log.line (Real.toString degrees)
  | NONE => Log.line "no such answer"

fun main () =
  ( say (Bytes.fromList [0x19, 0x00])
  ; say (Bytes.fromList [0xE7, 0x80])
  ; say (Bytes.fromList [0x19]) )
```

```text
25
~24.5
no such answer
```

- Between `<<` and `>>` stand the **fields**, with a `,` between. A field is a name, a `:`, and its kind: `i12` is a
  number with a sign in twelve bits, `u4` one without a sign in four.
- The fields follow each other from the first bit of the first byte on. The first bit is the one that counts most.
- The pattern fits only if the bytes end where its fields end. Neither one byte nor three fit here. With `_:bytes` or
  `rest:bytes` as the last field any number may follow.
- The compiler wants an answer for bytes of every length, so a last `_` is nearly always needed. It is also what you
  want: a loose wire sends what it likes.
- Write `: bytes` behind the function's value. The compiler asks for it where nothing else says it.

In the place of the name a field can have something else:

| Piece | For |
|---|---|
| `count:u8` | A name, which holds the number behind the `=>` |
| `_:u8` | A field that you do not need |
| `0x7E:u8` | A number that has to be there, or the pattern does not fit |
| `^mine:u8` | The same with a number that has a name already, and the type of the field: `val mine : u8 = 7` |

```sml
val mine : u8 = 7

fun read (message : bytes) =
  case message of
    <<0x7E:u8, ^mine:u8, value:u16>> => "for me: " ^ Int.toString (U16.toInt value)
  | <<0x7E:u8, other:u8, _:bytes>> => "for number " ^ Int.toString (U8.toInt other)
  | _ => "no message"

fun main () =
  ( Log.line (read (Bytes.fromList [0x7E, 7, 0x01, 0x10]))
  ; Log.line (read (Bytes.fromList [0x7E, 9, 0x01, 0x10]))
  ; Log.line (read (Bytes.fromList [0x7F, 7, 0x01, 0x10])) )
```

```text
for me: 272
for number 9
no message
```

A name without the `^` is always a new one. The compiler refuses one that you have already as a number, and says to
write the `^`.

## Putting bytes together

The same signs behind `Bytes.buildHeap` make bytes of numbers:

```sml
fun two (b : u8) = if b < 16 then "0" ^ U8.toString b else U8.toString b
fun hex b = String.concatWith " " (List.map two (Bytes.foldr (op ::) [] b))

fun setting (register : u8, level, on) =
  Bytes.buildHeap <<register:u8, (I16.fromInt level):i16, (if on then 1 else 0):u1, _:pad(7)>>

fun main () =
  ( Log.line (hex (setting (0x20, 272, true)))
  ; Log.line (hex (setting (0x21, ~2, false))) )
```

```text
20 01 10 80
21 FF FE 00
```

- What is more than a name or a number stands in parentheses.
- The value must have the type of the field, so `level`, an `int`, goes through `I16.fromInt`.
- `_:pad(7)` fills seven bits with 0. All fields together have to make whole bytes.
- **A number that is too large for its field stops the program.** Nothing is cut off in silence. To cut it off, say
  so: `U8.truncate n` keeps the lowest eight bits, and `U8.andb (n, 7)` the lowest three, for a `u3`.

## Every kind of field

A field is written in the same way in both directions. The rows put bytes together, and the same field in a pattern
takes them apart again.

| You write | It gives | What it does |
|---|---|---|
| `Bytes.buildHeap <<200:u8>>` | `<<0xC8:u8>>` | A number without a sign in 8 bits. From `u1` to `u64` every count is there |
| `Bytes.buildHeap <<~2:i8>>` | `<<0xFE:u8>>` | A number with a sign, from `i1` to `i64` |
| `Bytes.buildHeap <<272:u16>>` | `<<0x01:u8, 0x10:u8>>` | Two bytes, the upper one first. `u16be` is the same |
| `Bytes.buildHeap <<272:u16le>>` | `<<0x10:u8, 0x01:u8>>` | The lower one first, "little endian". For whole bytes: `u16le`, `i24le`, `u32le` |
| `Bytes.buildHeap <<1:u1, 0:u3, 5:u4>>` | `<<0x85:u8>>` | Three fields in one byte |
| `Bytes.buildHeap <<1:u1, _:pad(7)>>` | `<<0x80:u8>>` | `pad` fills so many bits with 0. A pattern skips them, whatever they are |
| `Bytes.buildHeap <<7:u8, (String.toBytes "hi"):bytes>>` | `<<7:u8, 0x68:u8, 0x69:u8>>` | All of some other bytes. In a pattern `bytes` takes the rest, so it is the last field |
| `Bytes.buildHeap <<(String.toBytes "hi"):bytes(2), 7:u8>>` | `<<0x68:u8, 0x69:u8, 7:u8>>` | So many bytes. In a pattern another field may follow |
| `Bytes.buildHeap <<(Bits.slice (Bytes.toBits (Bytes.fromList [0xA0]), 0, 3)):bits, 1:u5>>` | `<<0xA1:u8>>` | Any number of bits, all there are or `bits(3)`, as with `bytes` |

- A field gives the smallest type that holds it: `u1` to `u8` a `u8`, `u9` to `u16` a `u16`, up to `u32` a `u32` and
  above it a `u64`. With an `i` they are `i8`, `i16`, `int` and `i64`.
- A `bytes` field begins at a whole byte, and so does one with `le`.
- `bytes` gives `bytes`, and `bits` gives [`bits`](#every-function-of-bits). A `bytes` field can be taken only from
  `bytes`, not from `bits`.
- A text cannot stand in a pattern. Write its bytes as numbers: `0x47:u8, 0x50:u8` for "GP".
- A number with a point travels as its bits. Take it as a `u32`, or `u32le`, and make an `f32` of it with
  `F32.fromBits`. The other way, `(F32.toBits x):u32`. One of 64 bits is a `u64`, with `Real.fromBits` and
  `Real.toBits`.

```sml
fun main () =
  case Bytes.fromList [0xA5, 0x01, 0x02, 0x03, 0x41, 0x24, 0x00, 0x00] of
    <<mode:u3, _:u5, pressure:u24, volts:u32>> =>
      ( Log.line (Int.toString (U8.toInt mode))
      ; Log.line (Int.toString (U32.toInt pressure))
      ; Log.line (F32.toString (F32.fromBits volts)) )
  | _ => Log.line "something else"
```

```text
5
66051
10.25
```

## A length inside the message

Often a message says itself how long it is. The size of a field can be the name of a field in front of it. Between the
parentheses you may reckon with `+`, `-`, `*`, `div` and `mod`.

This message begins with 0x7E. Then come the length of its text, the text, and a check: the sum of the text's bytes, of
which the lowest eight bits are kept. Radios and serial lines lose bytes, and the check finds that out.

```sml
fun check text = Bytes.foldl (fn (b, sum) => b + sum) 0 text

fun wrap text =
  Bytes.buildHeap <<0x7E:u8, (U8.fromInt (Bytes.length text)):u8, text:bytes, (check text):u8>>

fun unwrap (message : bytes) =
  case message of
    <<0x7E:u8, count:u8, text:bytes(count), sum:u8>> =>
      if sum = check text then String.fromBytes text else NONE
  | _ => NONE

fun say (SOME text) = Log.line text
  | say NONE = Log.line "damaged"

fun main () =
  ( say (unwrap (wrap (String.toBytes "warm")))
  ; say (unwrap (Bytes.fromList [0x7E, 2, 0x68, 0x69, 0xD1]))
  ; say (unwrap (Bytes.fromList [0x7E, 2, 0x68, 0x68, 0xD1])) )
```

```text
warm
hi
damaged
```

- `text` is not copied out of the message. It is a view of it, so the whole message stays in memory as long as
  `text` does. To keep a small part of a large one, copy it with `Bytes.copyHeap`.
- `bytes(count max 32)` says how long it may be at the most. A longer one does not fit.
- In a pattern a size is a number, a field in front, or a `val` outside every function. A value of the function itself
  is refused. Then look at `Bytes.length` first, and cut with `Bytes.slice`, which stops the program where the bytes are
  not there.

## Bytes that arrive in pieces

A serial line brings a message in pieces. `case` can say only whether a message fits, not whether more of it is still on
its way. `parse` looks at the front of the bytes and has three answers:

```sml
fun check text = Bytes.foldl (fn (b, sum) => b + sum) 0 text

fun behind (input, first) = Bytes.slice (input, first, Bytes.length input - first)

(* Says every message in the input, and gives what is left for the next time. *)
fun messages (input : bytes) =
  parse input with <<0x7E:u8, count:u8, text:bytes(count max 32), sum:u8>> of
    Done used =>
      if sum = check text then
        ( Log.line (getOpt (String.fromBytes text, "no text"))
        ; messages (behind (input, used div 8)) )
      else
        ( Log.line "damaged"
        ; messages (behind (input, 1)) )
  | Need more =>
      ( Log.line ("waiting for " ^ Int.toString ((more + 7) div 8) ^ " or more")
      ; input )
  | Bad (_, _) => messages (behind (input, 1))

fun main () =
  let
    val first = Bytes.fromList [0x7E, 2, 0x68, 0xD1, 0x7E, 2, 0x68, 0x69, 0xD1, 0x7E, 4, 0x77]
    val second = Bytes.fromList [0x61, 0x72, 0x6D, 0xB7]
    val left = messages first
  in
    ignore (messages (Bytes.concatHeap [left, second]))
  end
```

```text
damaged
hi
waiting for 4 or more
warm
waiting for 2 or more
```

The first message has lost its 0x69 on the way. The one behind it is found all the same.

- `Done used`: the message is there. `used` is its length **in bits**, so `used div 8` is the byte behind it. The names
  of the fields hold in this answer only. More bytes may follow, unlike in a `case`.
- `Need more`: so far all is well, but at least so many bits are missing. It can turn out to be more. When nothing is
  there yet, only the 0x7E and the length are sure to come, and so it waits for 2.
- `Bad (reason, place)`: this can never become a message, whatever follows. Drop one byte and look again.
  [The reasons](#every-reason-of-parse) are few.
- Drop only one byte where the check is wrong, too. If a byte was lost, the next message has begun already.
- All three have to be there, in any order.
- Give each length a `max`. Without it, one damaged length makes the program wait for bytes that nobody sends.

[A serial line](serial.md) keeps what is left by itself. `Stream.take` hands your function the bytes, wants to know how
many of them it has used, and offers the others again with those that follow:
`Stream.take (line, fn input => Bytes.length input - Bytes.length (messages input))`.

## Asking a part

A part on [two wires](i2c.md) is sent some bytes and answers with others. This asks an MPU6050, a motion sensor, for its
register 0x75, in which it holds its own name. The project file names the part:

```toml
[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
fun main {sensor : I2c.device} =
  let
    val asked = I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>))
  in
    Process.sleep (Time.fromMilliseconds 10);
    case (asked, I2c.answer (sensor, fn reply => case reply of <<name:u8>> => SOME name | _ => NONE)) of
      (Ok (), Ok (SOME name)) => Log.line ("it is " ^ U8.toString name)
    | _ => Log.line "no answer"
  end
```

```text
it is 68
```

- Many boards sold as an MPU6050 bear a relative of it, which says 70, 71, 73, 74 or 98. That is no fault. For
  `no answer`, see [When it does not work](i2c.md#when-it-does-not-work).
- `I2c.exchange` hands your function a **writer**, here `w`, for the bytes that go out. `Buffer.buildInto (w, <<...>>)`
  writes into it, with the fields that you know from `Bytes.buildHeap`. The `1` is how many bytes shall come back.
- `I2c.answer` hands your function the bytes that came. They are there only until it ends. Take the numbers out, as
  here. To keep the bytes themselves, copy them: `I2c.answer (sensor, fn reply => Bytes.copyHeap reply)`.
- A writer cannot be kept either, nor be used behind the end of the function.

A part on [SPI](spi.md) works in the same way. A Bluetooth radio takes bytes made with `Bytes.buildHeap`, as in
[`examples/beacon`](../../examples/beacon/beacon.sml), which a laptop has heard from an nRF52840 Dongle.

## Every function of `Bytes`

These make bytes:

| You write | It gives | What it does |
|---|---|---|
| `Bytes.fromList [5, 6]` | `<<5:u8, 6:u8>>` | Of a list of `u8` |
| `Bytes.buildHeap <<5:u8, 6:u8>>` | `<<5:u8, 6:u8>>` | Of fields. See [Putting bytes together](#putting-bytes-together) |
| `Bytes.tabulate (3, fn i => U8.fromInt (i * i))` | `<<0:u8, 1:u8, 4:u8>>` | So many, each worked out from its number |
| `Bytes.empty` | `<<>>` | No bytes |
| `Bytes.concatHeap [Bytes.fromList [5], Bytes.fromList [6, 7]]` | `<<5:u8, 6:u8, 7:u8>>` | Several, one behind the other |
| `Bytes.copyHeap (Bytes.fromList [5, 6])` | `<<5:u8, 6:u8>>` | A copy, which keeps nothing else in memory |

To make a long row in a loop, gather the pieces in a list and join them once with `Bytes.concatHeap`. A loop that adds a
byte to the same row each time copies the whole row each time.

These look at some of them:

| You write | It gives | What it does |
|---|---|---|
| `Bytes.length (Bytes.fromList [5, 6, 7])` | `3` | How many |
| `Bytes.sub (Bytes.fromList [5, 6, 7], 0)` | `5` | The byte with this number. The first one is 0. Stops the program where there is none |
| `Bytes.slice (Bytes.fromList [5, 6, 7], 1, 2)` | `<<6:u8, 7:u8>>` | From number 1 on, 2 bytes. Copies nothing. Stops the program where they are not all there |
| `Bytes.toBits (Bytes.fromList [0xA0])` | `<<5:u3, 0:u5>>` | The same as `bits`. Copies nothing |

These compare:

| You write | It gives | What it does |
|---|---|---|
| `Bytes.equal (Bytes.fromList [5, 6], Bytes.fromList [5, 6])` | `true` | Whether both are the same. `=` does not work for bytes |
| `Bytes.compare (Bytes.fromList [5, 6], Bytes.fromList [5, 7])` | `LESS` | Which comes first, by the first byte that differs |
| `Bytes.compare (Bytes.fromList [5], Bytes.fromList [5, 0])` | `LESS` | The shorter one, if none differs |
| `Bytes.collate (fn (a, b) => U8.compare (b, a)) (Bytes.fromList [5], Bytes.fromList [6])` | `GREATER` | The same with an order of your own for two bytes |

These go through all of them, as those of `List` do:

| You write | It gives | What it does |
|---|---|---|
| `Bytes.foldl (fn (b, sum) => sum + U8.toInt b) 0 (Bytes.fromList [200, 100])` | `300` | Carries a value from the first byte to the last |
| `Bytes.foldr (fn (b, list) => U8.toInt b :: list) [] (Bytes.fromList [5, 6])` | `[5, 6]` | From the last to the first, which makes a list in the right order |
| `Bytes.foldli (fn (i, b, sum) => sum + i * U8.toInt b) 0 (Bytes.fromList [5, 6])` | `6` | `foldl` with the byte's number |
| `Bytes.foldri (fn (i, b, list) => i + U8.toInt b :: list) [] (Bytes.fromList [5, 6])` | `[5, 7]` | `foldr` with the byte's number |
| `Bytes.map (fn b => b * 2) (Bytes.fromList [5, 6])` | `<<10:u8, 12:u8>>` | New bytes, each made of an old one |
| `Bytes.mapi (fn (i, b) => b + U8.fromInt i) (Bytes.fromList [5, 5])` | `<<5:u8, 6:u8>>` | `map` with the byte's number |
| `Bytes.find (fn b => b > 5) (Bytes.fromList [5, 6, 7])` | `SOME 6` | The first byte for which the answer is yes |
| `Bytes.find (fn b => b > 9) (Bytes.fromList [5, 6, 7])` | `NONE` | There is none |
| `Bytes.findi (fn (_, b) => b = 0x7E) (Bytes.fromList [5, 0x7E])` | `SOME (1, 0x7E)` | `find` with the byte's number: where does the message begin? |
| `Bytes.exists (fn b => b = 0) (Bytes.fromList [5, 6])` | `false` | Whether the answer is yes for one of them |
| `Bytes.all (fn b => b < 128) (Bytes.fromList [5, 6])` | `true` | Whether it is yes for all |
| `let val n = ref 0 in Bytes.app (fn b => n := !n + U8.toInt b) (Bytes.fromList [5, 6]); !n end` | `11` | A step for each byte |
| `let val n = ref 0 in Bytes.appi (fn (i, _) => n := !n + i) (Bytes.fromList [5, 6]); !n end` | `1` | `app` with the byte's number |

These put what they make into a region, a place in memory that is given back all at once. You need them only when the
memory gets short. [Regions](standard-ml.md#regions) explains them.

| You write | It gives | What it does |
|---|---|---|
| `region r limit 64 in Bytes.length (Bytes.buildIn (r, <<5:u8, 6:u8>>)) end` | `2` | `buildHeap` in the region `r` |
| `region r limit 64 in Bytes.length (Bytes.copyIn (r, Bytes.fromList [5, 6])) end` | `2` | `copyHeap` in it |
| `region r limit 64 in Bytes.length (Bytes.concatIn (r, [Bytes.fromList [5], Bytes.fromList [6]])) end` | `2` | `concatHeap` in it |

## Every function of `Bits`

`bits` are a row of single bits of any length, not only whole bytes. `true` is a 1 and `false` a 0. They come from
a `bits` field or from `Bytes.toBits`, and are the thing to take where each bit has a meaning of its own.

```sml
fun lamps (reply : bytes) =
  case reply of
    <<_:u4, on:bits(3), _:u1>> => Bits.app (fn lit => Log.line (if lit then "on" else "off")) on
  | _ => Log.line "no such answer"

fun main () = lamps (Bytes.fromList [0x0A])
```

```text
on
off
on
```

| You write | It gives | What it does |
|---|---|---|
| `Bits.length (Bytes.toBits (Bytes.fromList [5, 6]))` | `16` | How many bits |
| `Bits.sub (Bytes.toBits (Bytes.fromList [0x80]), 0)` | `true` | Whether the bit with this number is a 1. Number 0 is the first one, which counts most. Stops the program where there is none |
| `Bits.slice (Bytes.toBits (Bytes.fromList [0xA0]), 0, 3)` | `<<5:u3>>` | From number 0 on, 3 bits. Copies nothing. Stops the program where they are not all there |
| `Bits.empty` | `<<>>` | No bits |
| `Bits.equal (Bytes.toBits (Bytes.fromList [5]), Bits.empty)` | `false` | Whether both are the same. `=` does not work for bits |
| `Bits.compare (Bytes.toBits (Bytes.fromList [5]), Bytes.toBits (Bytes.fromList [6]))` | `LESS` | Which comes first: 0 before 1, and of two that begin alike the shorter one |
| `Bits.foldl (fn (bit, n) => if bit then n + 1 else n) 0 (Bytes.toBits (Bytes.fromList [0xF1]))` | `5` | Carries a value from the first bit to the last. Here it counts the ones |
| `Bits.foldr (fn (bit, list) => (if bit then 1 else 0) :: list) [] (Bits.slice (Bytes.toBits (Bytes.fromList [0xA0]), 0, 3))` | `[1, 0, 1]` | From the last to the first |
| `Bits.exists (fn bit => bit) (Bytes.toBits (Bytes.fromList [0]))` | `false` | Whether the answer is yes for one of them |
| `Bits.all (fn bit => bit) (Bytes.toBits (Bytes.fromList [0xFF]))` | `true` | Whether it is yes for all |
| `let val n = ref 0 in Bits.app (fn bit => if bit then n := !n + 1 else ()) (Bytes.toBits (Bytes.fromList [0xF1])); !n end` | `5` | A step for each bit |
| `region r limit 64 in Bits.length (Bits.buildIn (r, <<5:u3>>)) end` | `3` | Of fields that need not make whole bytes, [in a region](standard-ml.md#regions). There is no `Bits.buildHeap` |

To make `bytes` of `bits`, put them in a `bits` field, as in [the table of fields](#every-kind-of-field).

## Every function of `Buffer`

`Buffer` has one function, `Buffer.buildInto (w, <<...>>)`. It writes behind what the writer `w` holds already, so
several in a row make one message. `Buffer.writer` is the type of a writer. Only a part hands you one, and it has room
for what that part can be sent at once: 32 bytes for one on two wires, and 8 on a [T-Deck](../t-deck.md).

The writer of a [serial line](every-device.md#serial-lines) has room for what is free at that moment, so there an `Err`
can mean: send again later.

The answer is `Ok ()`, or an `Err` when the bytes find no room, and then none of them is written. `Buffer.buildError` is
the type of the two reasons, `Buffer.Full` and `Buffer.TooLarge`. With room for 32 bytes:

```toml
[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
fun say (Ok ()) = Log.line "written"
  | say (Err Buffer.Full) = Log.line "no room left"
  | say (Err Buffer.TooLarge) = Log.line "more than it ever holds"

fun question w =
  ( say (Buffer.buildInto (w, <<0x75:u8>>))
  ; say (Buffer.buildInto (w, <<_:pad(8 * 32)>>))
  ; say (Buffer.buildInto (w, <<_:pad(8 * 33)>>))
  ; Ok () )

fun main {sensor : I2c.device} =
  case I2c.exchange (sensor, 1, question) of
    Ok () => Log.line "sent"
  | Err _ => Log.line "not sent"
```

```text
written
no room left
more than it ever holds
sent
```

What your function gives decides what becomes of the message. `Ok ()` sends it. At an `Err` nothing is sent, and
`I2c.exchange` gives `Err (I2c.Exchange.Callback why)`, with your `Err`'s value as the `why`. A function that ends with
`Buffer.buildInto` hands on its answer. Of several, put a `val* () =` before each but the last.

## Every reason of `Parse`

The first value of `Bad` is one of three, and the second the place, in bits from the beginning: that of the field
which is to blame.

```sml
fun why (Parse.Literal, place) = "another number at " ^ Int.toString place
  | why (Parse.Length, place) = "a wrong length at " ^ Int.toString place
  | why (Parse.Alignment, place) = "no whole byte, because of " ^ Int.toString place

fun message (input : bytes) =
  parse input with <<0x7E:u8, count:u8, _:bytes(count max 32)>> of
    Done used => "done at " ^ Int.toString used
  | Need more => "need " ^ Int.toString more
  | Bad (reason, place) => why (reason, place)

fun shifted (input : bytes) =
  parse input with <<gap:u4, _:bits(gap), letter:u8, _:bytes(1)>> of
    Done used => "done at " ^ Int.toString used
  | Need more => "need " ^ Int.toString more
  | Bad (reason, place) => why (reason, place)

fun main () =
  ( Log.line (message (Bytes.fromList [0x7F, 1, 5]))
  ; Log.line (message (Bytes.fromList [0x7E, 200, 5]))
  ; Log.line (message (Bytes.fromList [0x7E, 1, 5]))
  ; Log.line (shifted (Bytes.fromList [0x40, 0x68, 0x69]))
  ; Log.line (shifted (Bytes.fromList [0x30, 0x68, 0x69])) )
```

```text
another number at 0
a wrong length at 8
done at 24
done at 24
no whole byte, because of 0
```

| Piece | For |
|---|---|
| `Parse.Literal` | A number that has to be there, as `0x7E:u8` or `^mine:u8`, is another one |
| `Parse.Length` | A size is above its `max`, below 0, or cannot be reckoned out |
| `Parse.Alignment` | A `bytes` field, or one with `le`, would begin inside a byte. Only a size in bits can bring that about |

`Parse.failure` is the type of the three.

## What stops a program

| You write | The program stops, since |
|---|---|
| `Bytes.sub (Bytes.fromList [5, 6], 2)` | `it went past the end of something (Bounds)` |
| `Bytes.slice (Bytes.fromList [5, 6], 1, 2)` | `it went past the end of something (Bounds)` |
| `Bytes.tabulate (~1, fn _ => 0)` | `it went past the end of something (Bounds)` |
| `Bits.sub (Bits.empty, 0)` | `it went past the end of something (Bounds)` |
| `Bits.slice (Bits.empty, 0, 1)` | `it went past the end of something (Bounds)` |
| `Bytes.buildHeap <<(U8.fromInt 9):u3, _:pad(5)>>` | `a number left the range of its type (Overflow)` |
| `Bytes.buildHeap <<(Bytes.fromList [5, 6]):bytes(3)>>` | `it went past the end of something (Bounds)` |
| `let val n = 3 in Bytes.buildHeap <<_:pad(n)>> end` | `it went past the end of something (Bounds)` |
| `Bytes.tabulate (100000, fn _ => 0)` | `it ran out of memory (HeapLimit)` |
| `Bytes.tabulate (300000, fn _ => 0)` | `it made a value that is too large (ObjectTooLarge)` |
| `region r limit 8 in Bytes.length (Bytes.buildIn (r, <<_:pad(800)>>)) end` | `a region was full (RegionLimit)` |

A pattern never stops a program. Bytes that are too few or make no sense do not fit, and the next pattern has its turn.

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `fun f b = case b of <<n:u8>> => n \| _ => 0` | `` nothing fixes whether the subject of this bit pattern is `bytes` or `bits`; an annotation is needed `` | `fun f (b : bytes) = case b of <<n:u8>> => n \| _ => 0` |
| `fun f (x : bytes) = case x of <<n:u8, _:bytes>> => n` | `` this match is not exhaustive: no rule matches <<>> `` | `fun f (x : bytes) = case x of <<n:u8, _:bytes>> => n \| _ => 0` |
| `fun f (x : bytes, n : u8) = case x of <<n:u8>> => 1 \| _ => 0` | `` a plain name binds a new value: write ^n to test the field against it `` | `fun f (x : bytes, n : u8) = case x of <<^n:u8>> => 1 \| _ => 0` |
| `fun f (x : bytes, n) = case x of <<_:bytes(n), m:u8>> => m \| _ => 0` | `` a size in a pattern reads an earlier field or a constant, and `n` is neither `` | `fun f (x, n) = if n >= 0 andalso n < Bytes.length x then Bytes.sub (x, n) else 0` |
| `fun f (x : bytes) = case x of <<_:bytes, n:u8>> => n \| _ => 0` | `` a field with no size takes the rest of the subject, so it is the last segment of a pattern `` | `fun f x = if Bytes.length x = 0 then 0 else Bytes.sub (x, Bytes.length x - 1)` |
| `fun f (x : bytes) = case x of <<n:u4, _:bytes>> => n \| _ => 0` | `` the field must start on a byte boundary, and the fields before it end off one `` | `fun f (x : bytes) = case x of <<n:u4, _:bits>> => n \| _ => 0` |
| `fun f (x : bytes) = case x of <<n:f32>> => n \| _ => 0.0` | `` a float on the wire is an integer field of its width and byte order, such as `u32le` `` | `fun f (x : bytes) = case x of <<n:u32>> => F32.fromBits n \| _ => 0.0` |
| `fun f (n : int) = Bytes.buildHeap <<n:u8>>` | `` `n` has another type than the field takes: convert it, as in `(U16.fromInt n)` `` | `fun f (n : int) = Bytes.buildHeap <<(U8.fromInt n):u8>>` |
| `Bytes.buildHeap <<300:u8>>` | `` the literal lies outside the values of its field's width and signedness `` | `Bytes.buildHeap <<300:u16>>` |
| `Bytes.buildHeap <<1:u3>>` | `` the value built is not whole bytes: add `pad` to the next byte boundary `` | `Bytes.buildHeap <<1:u3, _:pad(5)>>` |
| `Bytes.buildHeap <<"hi":bytes>>` | `` a byte-string literal is no term: in a builder write it in parentheses `` | `Bytes.buildHeap <<(String.toBytes "hi"):bytes>>` |
| `val b = <<1:u8>>` | `` a builder stands only as the argument of a build function `` | `val b = Bytes.buildHeap <<1:u8>>` |
| `Bytes.fromList [1] = Bytes.empty` | `` `=` does not apply to `bytes` and `bits`, whose length varies; compare them with `Bytes.equal` or `Bits.equal` `` | `Bytes.equal (Bytes.fromList [1], Bytes.empty)` |
| `Bytes.length "hi"` | `` `String.toBytes` makes a bytes of a string `` | `Bytes.length (String.toBytes "hi")` |
| `length (Bytes.fromList [1])` | `` expected 'a list, found bytes `` | `Bytes.length (Bytes.fromList [1])` |
| `Bytes.concat [Bytes.empty]` | `` `Bytes` has no `concat` `` | `Bytes.concatHeap [Bytes.empty]` |
| `Bytes.update (Bytes.empty, 0, 1)` | `` `Bytes` has no `update` `` | `Bytes.mapi (fn (i, b) => if i = 0 then 1 else b) Bytes.empty` |

And bytes that a part has only lent do not leave the function that sees them. `I2c.answer (sensor, fn reply => reply)`
is refused with the words `copy the result to the heap before returning it`, and `Bytes.copyHeap reply` is that copy.
