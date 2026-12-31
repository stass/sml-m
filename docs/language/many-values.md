# Many values, or none

How to keep many values, which of the three ways to take, and what to do where there may be no value at all. This page
follows [The language, piece by piece](the-language.md), which explains `fun`, `fn`, `case` and `ref`.

| Piece | For |
|---|---|
| [Which one to take](#which-one-to-take) | A list, a vector or an array |
| [What they cost](#what-they-cost) | Memory, and steps |
| [Working through a list](#working-through-a-list) | Changing, choosing, adding up, sorting |
| [Looking up by number](#looking-up-by-number) | Vectors |
| [Changing in place](#changing-in-place) | Arrays |
| [Perhaps no value](#perhaps-no-value) | `SOME` and `NONE` |
| [A value or a reason](#a-value-or-a-reason) | `Ok` and `Err` |
| [Every function for lists](#every-function-for-lists) | `List` |
| [Every function for two lists](#every-function-for-two-lists) | `ListPair` |
| [Every function for vectors and arrays](#every-function-for-vectors-and-arrays) | `Vector`, `Array` |
| [Every function for a value that may be missing](#every-function-for-a-value-that-may-be-missing) | `Option`, `Result` |
| [Every function of `Bool` and `General`](#every-function-of-bool-and-general) | `not`, `o`, `ignore`, `!` |
| [What the compiler refuses](#what-the-compiler-refuses) | What to write in its place |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project that needs no parts:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`, put the example into `try.sml`, in the place of all that is there, and type `smlm
run`. Each line that a program says comes behind `main:`, the name of the process, which this page leaves out.

To try a row of a table, make a text of what it gives, or ask with `case` whether it is what you expect:

```sml
fun main () =
  ( Log.line (String.concatWith ", " (List.map Int.toString (List.rev [1, 2, 3])))
  ; Log.line (case List.find (fn n => n > 5) [4, 6, 8] of SOME 6 => "as expected" | _ => "something else") )
```

```text
3, 2, 1
as expected
```

## Which one to take

All three hold any number of values of one type, in a row.

- Take a **list** when you go through the values from the first to the last, or when you do not know how many there
  will be. A new value goes in front. Most programs need nothing else.
- Take a **vector** when you ask for a value by its number, as in a table of notes or of pictures. It never changes.
- Take an **array** when the values themselves change while the program runs, as counts or the dots of a picture do.

The first value has the number 0 in all three. So the last of five has the number 4.

```sml
val names = vector ["red", "green", "blue"]

fun main () =
  let
    val pressed = [2, 0, 2, 2]
    val counts = Array.array (3, 0)
  in
    List.app (fn n => Array.update (counts, n, Array.sub (counts, n) + 1)) pressed;
    Array.appi (fn (n, count) => Log.line (Vector.sub (names, n) ^ ": " ^ Int.toString count)) counts
  end
```

```text
red: 1
green: 0
blue: 3
```

Here `pressed` is a list, since the program goes through it once. `names` is a vector, since each name is looked up by
its number, and `counts` is an array, since its values change.

## What they cost

**Memory.** Each value in a list has a place of its own, which also says where the next one is. In a vector or an
array the values lie side by side. So the same values take more memory in a list:

- An `int` takes 12 bytes in a list and 4 in a vector or an array.
- A `real` takes 16 bytes in a list and 8 in a vector or an array.
- A `bool` takes as much as an `int`.
- A `u8` or a `char` takes 12 bytes in a list and only 1 in a vector or an array.
- A text takes 20 bytes in a list and 12 in a vector or an array. The letters of a text that the program makes come on
  top.
- A whole vector or array takes 4 or 8 bytes more, however long it is. An empty list takes nothing.

A program of one process has about 86 KB for its values if its project file says nothing else, and a small board may
give less. Twenty thousand numbers fit into that as an array, and not as a list:

| You write | It gives |
|---|---|
| `Array.length (Array.array (20000, 0))` | `20000` |

| You write | The program stops, since |
|---|---|
| `length (List.tabulate (20000, fn n => n))` | `it ran out of memory (HeapLimit)` |

For ten or a hundred values none of this matters.

A list or a vector that a `val` outside every function names is worked out when the program is built, and takes none
of that memory. That is the place for a long table that never changes.

**Steps.** The number 500 of a vector or an array is one step away. In a list the program walks past 500 others to get
there, and `length` walks to the end each time.

**Copies.** Neither a list nor a vector is ever changed. A function that seems to change one makes a new one, and the
old one goes when nobody uses it any more:

- `5 :: rest` takes memory for the 5 alone. The new list and the old one share `rest`.
- `list @ [5]` makes the whole list again to put the 5 at its end. So put new values in front, and use `rev` once when
  all are there.
- `List.map`, `List.filter`, `List.sort` and most others make a whole new list. `tl` and `List.drop` make none.
- `Vector.update` makes a whole new vector to change one value. If you do that often, take an array.

## Working through a list

```sml
val readings = [21, 24, 19, 26, 24]

fun say text numbers =
  Log.line (text ^ ": " ^ String.concatWith ", " (List.map Int.toString numbers))

fun main () =
  ( say "in Fahrenheit" (List.map (fn c => c * 9 div 5 + 32) readings)
  ; say "warm" (List.filter (fn c => c > 22) readings)
  ; say "from the coldest" (List.sort Int.compare readings)
  ; say "from the warmest" (List.sort (fn (a, b) => Int.compare (b, a)) readings)
  ; Log.line ("added up: " ^ Int.toString (List.foldl (fn (c, sum) => c + sum) 0 readings))
  ; Log.line ("the warmest: " ^ Int.toString (List.foldl Int.max (hd readings) readings)) )
```

```text
in Fahrenheit: 69, 75, 66, 78, 75
warm: 24, 26, 24
from the coldest: 19, 21, 24, 24, 26
from the warmest: 26, 24, 24, 21, 19
added up: 114
the warmest: 26
```

- `List.foldl f start values` carries one value along, which is `start` at first. For each value of the list, `f` gets
  that value and the one carried so far, and gives the next one to carry. This is the way to add up, to count
  and to find the largest.
- `List.sort` wants a function that compares two values and says `LESS`, `EQUAL` or `GREATER`. `Int.compare`,
  `String.compare` and the `compare` of every type of whole numbers are there. Turn the two values round to sort the
  other way. For a `real` write `fn (a, b) => if a > b then GREATER else LESS`.

## Looking up by number

```sml
(* The notes of a scale, and how fast the air swings for each. *)
val scale = vector [("C", 262), ("D", 294), ("E", 330), ("F", 349), ("G", 392)]

fun name n = if n >= 0 andalso n < Vector.length scale then #1 (Vector.sub (scale, n)) else "no note"

fun main () =
  ( Log.line (name 2)
  ; Log.line (name 5)
  ; case Vector.findi (fn (_, (_, speed)) => speed > 300) scale of
      SOME (n, (note, _)) => Log.line ("number " ^ Int.toString n ^ " is " ^ note)
    | NONE => Log.line "none is that fast" )
```

```text
E
no note
number 2 is E
```

`vector [...]` makes a vector of a list, and is the same as `Vector.fromList [...]`. A number that is too large or
below zero stops the program, so `name` asks for the length first.

A function with an `i` at the end of its name, such as `findi`, `appi` or `mapi`, hands on the number of each value
too.

To go from a vector or an array back to a list, write `Vector.foldr (op ::) [] v` or `Array.foldr (op ::) [] a`.

## Changing in place

`Array.array (3, 0)` makes three places with a `0` in each, and `Array.fromList` makes places for the values of a
list. `Array.update` puts another value into a place. Nothing new is made, and every function that has the array sees
the change:

```sml
fun fade lights = Array.modify (fn level => level div 2) lights

fun show lights = Array.appi (fn (n, level) => Log.line (Int.toString n ^ " at " ^ Int.toString level)) lights

fun main () =
  let
    val lights = Array.fromList [80, 40]
    val old = Array.vector lights
  in
    fade lights;
    show lights;
    Log.line ("the first was at " ^ Int.toString (Vector.sub (old, 0)))
  end
```

```text
0 at 40
1 at 20
the first was at 80
```

`Array.vector` makes a vector of the values as they are now. What happens to the array later does not touch it.

Rows and columns are an array of arrays. Make each row for itself, with `Array.tabulate`. `Array.array (2, row)` puts
one and the same row into both places:

```sml
fun spots field =
  Array.foldl (fn (row, sum) => Array.foldl (fn (spot, sum) => spot + sum) sum row) 0 field

fun main () =
  let
    val right = Array.tabulate (2, fn _ => Array.array (3, 0))
    val wrong = Array.array (2, Array.array (3, 0))
  in
    Array.update (Array.sub (right, 0), 1, 1);
    Array.update (Array.sub (wrong, 0), 1, 1);
    Log.line (Int.toString (spots right));
    Log.line (Int.toString (spots wrong))
  end
```

```text
1
2
```

An array is made inside a function, since nothing that changes can be worked out before the program runs.

## Perhaps no value

An `option` is `SOME` with a value, or `NONE`. `case` takes it apart, and the functions of `Option` do the common
things with it:

```sml
fun level text =
  Option.filter (fn n => n <= 100) (getOpt (Int.fromString text, 0))

fun say text =
  case level text of
    SOME n => Log.line (text ^ ": " ^ Int.toString n)
  | NONE => Log.line (text ^ ": too much")

fun main () =
  ( List.app say ["40", "400", "warm"]
  ; Log.line (String.concatWith ", " (List.map Int.toString (List.mapPartial Int.fromString ["7", "x", "9"]))) )
```

```text
40: 40
400: too much
warm: 0
7, 9
```

`Option.map` works on the value if there is one. `Option.mapPartial` does the same with a function that may itself
find nothing. `valOf` takes the value out and stops the program at a `NONE`, so take it only where you know that there
is one.

## A value or a reason

A `result` is `Ok` with a value, or `Err` with the reason why there is none. You choose what the reason is: a text, a
number or [a kind of your own](the-language.md#kinds-of-your-own). `List.foldlResult` goes through a list and ends at
the first `Err`:

```sml
fun add (text, sum) =
  case Int.fromString text of
    SOME n => Ok (sum + n)
  | NONE => Err (text ^ " is no number")

fun say (Ok sum) = Log.line (Int.toString sum)
  | say (Err why) = Log.line why

fun main () =
  ( say (List.foldlResult add 0 ["3", "4", "5"])
  ; say (List.foldlResult add 0 ["3", "four", "five"])
  ; Log.line (Int.toString (Result.withDefault 0 (add ("six", 1)))) )
```

```text
12
four is no number
0
```

`val*` chains several steps of which each may fail. [The language, piece by
piece](the-language.md#a-value-that-may-be-missing) shows it.

## Every function for lists

In the tables a function such as `fn n => n * 2` stands for any function of your own. Each function goes from the
first value to the last unless its row says otherwise.

`null`, `hd`, `tl`, `length`, `rev`, `app`, `map`, `foldl` and `foldr` work without the `List.` too, and `@` is
`List.append`.

| You write | It gives | What it does |
|---|---|---|
| `List.length [5, 6, 7]` | `3` | How many values there are |
| `List.null []` | `true` | Whether there is none |
| `List.hd [5, 6, 7]` | `5` | The first one. Stops the program at an empty list |
| `List.tl [5, 6, 7]` | `[6, 7]` | All but the first. Stops at an empty list |
| `List.last [5, 6, 7]` | `7` | The last one. Stops at an empty list |
| `List.getItem [5, 6, 7]` | `SOME (5, [6, 7])` | The first one and the others, or `NONE` for an empty list |
| `List.nth ([5, 6, 7], 1)` | `6` | The one with that number. Stops if there is none |
| `List.tryNth ([5, 6, 7], 1)` | `SOME 6` | The same as an `option` |
| `List.tryNth ([5, 6, 7], 3)` | `NONE` | So it never stops |
| `List.take ([5, 6, 7], 2)` | `[5, 6]` | The first two. Stops if there are fewer, or below 0 |
| `List.drop ([5, 6, 7], 2)` | `[7]` | All but the first two. Stops as `take` does |
| `List.append ([1, 2], [3])` | `[1, 2, 3]` | One list behind the other, as `@` does |
| `List.concat [[1], [], [2, 3]]` | `[1, 2, 3]` | Any number of lists, one behind the other |
| `List.rev [1, 2, 3]` | `[3, 2, 1]` | The other way round |
| `List.revAppend ([2, 1], [3])` | `[1, 2, 3]` | The first list turned round, in front of the second |
| `List.tabulate (4, fn n => n * 2)` | `[0, 2, 4, 6]` | Makes a list of four, from the numbers 0 to 3. Stops at a count below 0 |
| `List.app ignore [5, 6]` | `()` | Does something with each value, such as `Log.line` |
| `List.map (fn n => n * 2) [5, 6]` | `[10, 12]` | Makes something of each value |
| `List.mapPartial Int.fromString ["7", "x"]` | `[7]` | The same with a function that gives an `option`. A `NONE` is left out |
| `List.filter (fn n => n > 5) [5, 6, 7]` | `[6, 7]` | Those for which the function says `true` |
| `List.partition (fn n => n > 5) [5, 6, 7]` | `([6, 7], [5])` | Those, and the others |
| `List.find (fn n => n > 5) [5, 6, 7]` | `SOME 6` | The first of those, or `NONE` |
| `List.exists (fn n => n > 5) [5, 6, 7]` | `true` | Whether there is one of those |
| `List.all (fn n => n > 5) [5, 6, 7]` | `false` | Whether all are. Of an empty list `true` |
| `List.foldl (fn (n, sum) => n + sum) 0 [5, 6, 7]` | `18` | Carries a value along. See [Working through a list](#working-through-a-list) |
| `List.foldl (fn (n, made) => n :: made) [] [1, 2, 3]` | `[3, 2, 1]` | The first value goes in first |
| `List.foldr (fn (n, made) => n :: made) [] [1, 2, 3]` | `[1, 2, 3]` | The same from the last value to the first |
| `List.foldlResult (fn (n, sum) => if n > 0 then Ok (n + sum) else Err n) 0 [5, 6]` | `Ok 11` | `foldl` with a function that gives a `result` |
| `List.foldlResult (fn (n, sum) => if n > 0 then Ok (n + sum) else Err n) 0 [5, ~6, ~7]` | `Err ~6` | It ends at the first `Err` |
| `List.sort Int.compare [3, 1, 2]` | `[1, 2, 3]` | From the smallest to the largest |
| `List.sort (fn ((a, _), (b, _)) => Int.compare (a, b)) [(2, 1), (1, 2), (2, 3)]` | `[(1, 2), (2, 1), (2, 3)]` | Two that are `EQUAL` stay in their order |
| `List.collate Int.compare ([1, 2], [1, 3])` | `LESS` | Compares two lists: the first difference decides |
| `List.collate Int.compare ([1, 2], [1])` | `GREATER` | With no difference the longer one is the greater |
| `List.collate Int.compare ([1, 2], [1, 2])` | `EQUAL` | Both are the same |

| You write | The program stops, since |
|---|---|
| `List.hd []` | `it went past the end of something (Bounds)` |
| `List.tl []` | `it went past the end of something (Bounds)` |
| `List.last []` | `it went past the end of something (Bounds)` |
| `List.nth ([5, 6, 7], 3)` | `it went past the end of something (Bounds)` |
| `List.nth ([5, 6, 7], ~1)` | `it went past the end of something (Bounds)` |
| `List.take ([5, 6, 7], 4)` | `it went past the end of something (Bounds)` |
| `List.take ([5, 6, 7], ~1)` | `it went past the end of something (Bounds)` |
| `List.drop ([5, 6, 7], 4)` | `it went past the end of something (Bounds)` |
| `List.drop ([5, 6, 7], ~1)` | `it went past the end of something (Bounds)` |
| `List.tabulate (~1, fn n => n)` | `it went past the end of something (Bounds)` |

## Every function for two lists

`ListPair` goes through two lists side by side. Where one of them is longer, the values left over do not count. The
functions with `Eq` at the end want two lists of the same length and stop the program at others, except `allEq`.
`appEq`, `mapEq` and `foldlEq` find out only where the shorter list ends, and have worked on all the pairs before.

| You write | It gives | What it does |
|---|---|---|
| `ListPair.zip ([1, 2, 3], [10, 20])` | `[(1, 10), (2, 20)]` | Makes one list of pairs |
| `ListPair.zipEq ([1, 2], [10, 20])` | `[(1, 10), (2, 20)]` | Stops at different lengths |
| `ListPair.unzip [(1, 10), (2, 20)]` | `([1, 2], [10, 20])` | And two lists of it again |
| `ListPair.map (fn (a, b) => a * b) ([1, 2, 3], [10, 20])` | `[10, 40]` | Makes something of each pair |
| `ListPair.mapEq (fn (a, b) => a * b) ([1, 2], [10, 20])` | `[10, 40]` | Stops at different lengths |
| `ListPair.app ignore ([1, 2, 3], [10, 20])` | `()` | Does something with each pair |
| `ListPair.appEq ignore ([1, 2], [10, 20])` | `()` | Stops at different lengths |
| `ListPair.foldl (fn (a, b, sum) => a * b + sum) 0 ([1, 2, 3], [10, 20])` | `50` | Carries a value along |
| `ListPair.foldlEq (fn (a, b, sum) => a * b + sum) 0 ([1, 2], [10, 20])` | `50` | Stops at different lengths |
| `ListPair.foldr (fn (a, b, made) => a + b :: made) [] ([1, 2, 3], [10, 20])` | `[11, 22]` | From the last pair to the first |
| `ListPair.foldrEq (fn (a, b, made) => a + b :: made) [] ([1, 2], [10, 20])` | `[11, 22]` | The same for lists of one length. Stops at others before it does anything |
| `ListPair.exists (fn (a, b) => a > b) ([1, 2, 3], [10, 20])` | `false` | Whether the function says `true` for one pair |
| `ListPair.all (fn (a, b) => a < b) ([1, 2, 3], [10, 20])` | `true` | Whether it does for all |
| `ListPair.allEq (fn (a, b) => a < b) ([1, 2, 3], [10, 20])` | `false` | And both lists are of the same length. Never stops |

| You write | The program stops, since |
|---|---|
| `ListPair.zipEq ([1, 2, 3], [10, 20])` | `it went past the end of something (Bounds)` |
| `ListPair.mapEq (fn (a, b) => a * b) ([1, 2, 3], [10, 20])` | `it went past the end of something (Bounds)` |
| `ListPair.appEq ignore ([1, 2, 3], [10, 20])` | `it went past the end of something (Bounds)` |
| `ListPair.foldlEq (fn (a, b, sum) => a * b + sum) 0 ([1, 2, 3], [10, 20])` | `it went past the end of something (Bounds)` |
| `ListPair.foldrEq (fn (a, b, made) => a + b :: made) [] ([1, 2, 3], [10, 20])` | `it went past the end of something (Bounds)` |

## Every function for vectors and arrays

Both have these, and each row holds for `Array` as it does for `Vector`:

| With `Vector` or `Array` | It gives | What it does |
|---|---|---|
| `Vector.length (Vector.fromList [5, 6, 7])` | `3` | How many values there are. One step, however many |
| `Vector.sub (Vector.fromList [5, 6, 7], 1)` | `6` | The one with that number. Stops the program if there is none |
| `Vector.app ignore (Vector.fromList [5, 6])` | `()` | Does something with each value |
| `Vector.appi ignore (Vector.fromList [5, 6])` | `()` | The same, with the number of each in front of it |
| `Vector.find (fn n => n > 5) (Vector.fromList [5, 6, 7])` | `SOME 6` | The first for which the function says `true`, or `NONE` |
| `Vector.findi (fn (i, n) => n > 5) (Vector.fromList [5, 6, 7])` | `SOME (1, 6)` | And its number |
| `Vector.exists (fn n => n > 5) (Vector.fromList [5, 6, 7])` | `true` | Whether there is one of those |
| `Vector.all (fn n => n > 5) (Vector.fromList [5, 6, 7])` | `false` | Whether all are. Of an empty one `true` |
| `Vector.foldl (fn (n, made) => n :: made) [] (Vector.fromList [1, 2, 3])` | `[3, 2, 1]` | Carries a value along, as that of `List` |
| `Vector.foldr (fn (n, made) => n :: made) [] (Vector.fromList [1, 2, 3])` | `[1, 2, 3]` | The same from the last value to the first |
| `Vector.foldli (fn (i, n, sum) => i * n + sum) 0 (Vector.fromList [5, 6, 7])` | `20` | `foldl` with the number of each value |
| `Vector.foldri (fn (i, n, made) => i + n :: made) [] (Vector.fromList [5, 6, 7])` | `[5, 7, 9]` | `foldr` with the number of each value |
| `Vector.collate Int.compare (Vector.fromList [1, 2], Vector.fromList [1, 3])` | `LESS` | Compares two, as that of `List` |

These are in `Vector` alone. `vector` is `Vector.fromList`:

| You write | It gives | What it does |
|---|---|---|
| `Vector.fromList [5, 6]` | `vector [5, 6]` | Makes a vector of a list |
| `Vector.tabulate (4, fn n => n * 2)` | `vector [0, 2, 4, 6]` | Makes one of four, from the numbers 0 to 3. Stops at a count below 0 |
| `Vector.map (fn n => n * 2) (vector [5, 6])` | `vector [10, 12]` | Makes something of each value |
| `Vector.mapi (fn (i, n) => i + n) (vector [5, 6])` | `vector [5, 7]` | The same with the number of each |
| `Vector.concat [vector [1], vector [2, 3]]` | `vector [1, 2, 3]` | Any number of vectors, one behind the other |
| `Vector.update (vector [5, 6, 7], 1, 0)` | `vector [5, 0, 7]` | A new vector with another value in one place. Stops if there is no such place |

These are in `Array` alone. Those that give `()` change the array itself, and the rows show it afterwards:

| You write | It gives | What it does |
|---|---|---|
| `Array.array (3, 0)` | `Array.fromList [0, 0, 0]` | Makes three places, with a 0 in each. Stops at a count below 0 |
| `Array.fromList [5, 6]` | `Array.fromList [5, 6]` | Makes an array of a list |
| `Array.tabulate (4, fn n => n * 2)` | `Array.fromList [0, 2, 4, 6]` | Makes one of four, from the numbers 0 to 3. Stops at a count below 0 |
| `Array.vector (Array.fromList [5, 6])` | `vector [5, 6]` | A vector of the values as they are now |
| `let val a = Array.fromList [5, 6] in Array.update (a, 1, 0); a end` | `Array.fromList [5, 0]` | Puts another value into a place. Stops if there is no such place |
| `let val a = Array.fromList [5, 6] in Array.modify (fn n => n * 2) a; a end` | `Array.fromList [10, 12]` | Makes something of each value and puts it in its place |
| `let val a = Array.fromList [5, 6] in Array.modifyi (fn (i, n) => i + n) a; a end` | `Array.fromList [5, 7]` | The same with the number of each |
| `let val a = Array.array (4, 0) in Array.copy {src = Array.fromList [5, 6], dst = a, di = 1}; a end` | `Array.fromList [0, 5, 6, 0]` | Copies all of `src` into `dst`, from the number `di` on. Stops if it does not fit, and changes nothing |
| `let val a = Array.array (4, 0) in Array.copyVec {src = vector [5, 6], dst = a, di = 1}; a end` | `Array.fromList [0, 5, 6, 0]` | The same from a vector |

| You write | The program stops, since |
|---|---|
| `Vector.sub (vector [5, 6, 7], 3)` | `it went past the end of something (Bounds)` |
| `Vector.sub (vector [5, 6, 7], ~1)` | `it went past the end of something (Bounds)` |
| `Vector.update (vector [5, 6, 7], 3, 0)` | `it went past the end of something (Bounds)` |
| `Vector.tabulate (~1, fn n => n)` | `it went past the end of something (Bounds)` |
| `Array.sub (Array.fromList [5, 6, 7], 3)` | `it went past the end of something (Bounds)` |
| `Array.update (Array.fromList [5, 6, 7], 3, 0)` | `it went past the end of something (Bounds)` |
| `Array.array (~1, 0)` | `it went past the end of something (Bounds)` |
| `Array.tabulate (~1, fn n => n)` | `it went past the end of something (Bounds)` |
| `Array.copy {src = Array.fromList [5, 6], dst = Array.array (2, 0), di = 1}` | `it went past the end of something (Bounds)` |
| `Array.copyVec {src = vector [5, 6], dst = Array.array (2, 0), di = 1}` | `it went past the end of something (Bounds)` |
| `Array.array (65536, 0)` | `it made a value that is too large (ObjectTooLarge)` |

The last row holds for vectors too: one of them has room for at most 65535 numbers of the type `int`, however much
memory there is.

Four more functions put a vector or an array into a **region**, a piece of memory that is given back all at once.
[Regions and locality](locality.md) explains it. Few programs need it.

| You write | It gives | What it does |
|---|---|---|
| `region r limit 64 in Vector.length (Vector.fromListIn (r, [5, 6])) end` | `2` | `fromList` in the region `r` |
| `region r limit 64 in Vector.sub (Vector.tabulateIn (r, 4, fn n => n * 2), 3) end` | `6` | `tabulate` in it |
| `region r limit 64 in Array.length (Array.newIn (r, 4, 0)) end` | `4` | `array` in it |
| `region r limit 64 in Option.isSome (Array.tryNewIn (r, 400, 0)) end` | `false` | The same as an `option`: `NONE` where there is no room |

| You write | The program stops, since |
|---|---|
| `region r limit 64 in Vector.length (Vector.fromListIn (r, List.tabulate (400, fn n => n))) end` | `a region was full (RegionLimit)` |
| `region r limit 64 in Vector.length (Vector.tabulateIn (r, 400, fn n => n)) end` | `a region was full (RegionLimit)` |
| `region r limit 64 in Array.length (Array.newIn (r, 400, 0)) end` | `a region was full (RegionLimit)` |
| `region r limit 64 in Option.isSome (Array.tryNewIn (r, ~1, 0)) end` | `it went past the end of something (Bounds)` |

## Every function for a value that may be missing

`getOpt`, `valOf` and `isSome` work without the `Option.` too.

| You write | It gives | What it does |
|---|---|---|
| `Option.getOpt (SOME 5, 0)` | `5` | The value |
| `Option.getOpt (NONE, 0)` | `0` | Or the one beside it, if there is none |
| `Option.withDefault 0 (SOME 5)` | `5` | The same the other way round, for a chain of functions |
| `Option.valOf (SOME 5)` | `5` | The value. Stops the program at a `NONE` |
| `Option.isSome (SOME 5)` | `true` | Whether there is one |
| `Option.map (fn n => n * 2) (SOME 5)` | `SOME 10` | Makes something of the value. A `NONE` stays |
| `Option.mapPartial Int.fromString (SOME "5")` | `SOME 5` | The same with a function that gives an `option` |
| `Option.bind Int.fromString (SOME "x")` | `NONE` | `mapPartial` under another name |
| `Option.filter (fn n => n > 5) 6` | `SOME 6` | A `SOME` of a value for which the function says `true` |
| `Option.filter (fn n => n > 5) 4` | `NONE` | And `NONE` of another one |
| `Option.join (SOME (SOME 5))` | `SOME 5` | Takes one `SOME` away. All else gives `NONE` |
| `Option.app ignore (SOME 5)` | `()` | Does something with the value, and nothing at a `NONE` |
| `Option.compose (fn n => n * 2, Int.fromString) "5"` | `SOME 10` | The second function, then `map` with the first |
| `Option.composePartial (fn n => if n > 5 then SOME n else NONE, Int.fromString) "4"` | `NONE` | The second function, then `mapPartial` with the first |

| You write | It gives | What it does |
|---|---|---|
| `Result.isOk (Ok 5)` | `true` | Whether there is a value |
| `Result.withDefault 0 (Err 7)` | `0` | The value, or this one at an `Err` |
| `Result.map (fn n => n * 2) (Ok 5)` | `Ok 10` | Makes something of the value. An `Err` stays |
| `Result.mapErr (fn n => n * 2) (Err 7)` | `Err 14` | Makes something of the reason. An `Ok` stays |
| `Result.bind (fn n => if n > 5 then Ok n else Err 7) (Ok 5)` | `Err 7` | Goes on with a function that gives a `result`. An `Err` stays |
| `Result.app ignore (Ok 5)` | `()` | Does something with the value, and nothing at an `Err` |
| `Result.toOption (Ok 5)` | `SOME 5` | An `option` of it. The reason of an `Err` is lost |
| `Result.fromOption 7 (SOME 5)` | `Ok 5` | A `result` of an `option` |
| `Result.fromOption 7 NONE` | `Err 7` | With the reason that you give |

Of all these only `valOf` can stop a program by itself:

| You write | The program stops, since |
|---|---|
| `Option.valOf NONE` | `it went past the end of something (Bounds)` |

## Every function of `Bool` and `General`

Most have a sign or a short name, and that is what you write:

| You write | It gives | What it does |
|---|---|---|
| `not true` | `false` | The other one |
| `Bool.not true` | `false` | `not` with its whole name |
| `((fn n => n + 1) o (fn n => n * 2)) 5` | `11` | `f o g` is one function of two: first `g`, then `f` |
| `General.compose (fn n => n + 1, fn n => n * 2) 5` | `11` | `o` with its whole name |
| `5 before ignore 6` | `5` | Does what stands on the right too, which must give `()`, and gives what stands on the left |
| `General.first (5, ignore 6)` | `5` | `before` with its whole name |
| `ignore 5` | `()` | Forgets a value, where a step must give nothing |
| `General.ignore 5` | `()` | `ignore` with its whole name |
| `let val r = ref 5 in r := !r + 1; !r end` | `6` | `!` reads a `ref`, and `:=` puts a value in |
| `let val r = ref 5 in General.assign (r, 7); General.! r end` | `7` | Both with their whole names |

`LESS`, `EQUAL` and `GREATER` are in no group. They are the three cases of the type `order`, which every `compare`
gives.

`General.unreachable ()` stops the program. Write it where the compiler asks for a branch and you know that it is never
taken. The rest of a division by 2 is 0 or 1, and the compiler does not know that:

```sml
fun side n =
  case n mod 2 of
    0 => "left"
  | 1 => "right"
  | _ => General.unreachable ()

fun main () = Log.line (side 7)
```

```text
right
```

If the branch is taken after all, you hear of it:

| You write | The program stops, since |
|---|---|
| `General.unreachable ()` | `it came to a place that it calls unreachable (Unreachable)` |

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `val first = [5, 6][0]` | `` what stands here is no function but a value of type int list `` | `val first = List.nth ([5, 6], 0)` |
| `List.nth [5, 6] 0` | `` `List.nth` takes 2 values together, as in `List.nth (a, b)` `` | `List.nth ([5, 6], 0)` |
| `List.map (fn n => n * 2, [5, 6])` | `` `List.map` takes its values one after the other, as in `List.map a b` `` | `List.map (fn n => n * 2) [5, 6]` |
| `[1, 2.5]` | `` a whole number is written with a point there, as 3.0 for 3 `` | `[1.0, 2.5]` |
| `[1] :: [2, 3]` | `` the right side of `::` is an int list, where an int list list belongs `` | `[1] @ [2, 3]` |
| `[1, 2] @ 3` | `` the right side of `@` is an int, where an int list belongs `` | `[1, 2] @ [3]` |
| `length (vector [5, 6])` | `` expected 'a list, found int vector `` | `Vector.length (vector [5, 6])` |
| `List.app (fn n => n + 1) [5, 6]` | `` expected int -> unit, found int -> int `` | `List.map (fn n => n + 1) [5, 6]` |
| `exists (fn n => n = 5) [5, 6]` | `` there is no name `exists` here `` | `List.exists (fn n => n = 5) [5, 6]` |
| `List.member (5, [5, 6])` | `` `List` has no `member` `` | `List.exists (fn n => n = 5) [5, 6]` |
| `List.sum [5, 6]` | `` `List` has no `sum` `` | `List.foldl (op +) 0 [5, 6]` |
| `#[5, 6]` | `` `#[` is not SML/M 0.1 syntax: write `vector [e1, ..., en]` `` | `vector [5, 6]` |
| `vector [5] = vector [6]` | `` `=` does not apply to vectors; compare them with `Vector.collate` `` | `Vector.collate Int.compare (vector [5], vector [6]) = EQUAL` |
| `Vector.toList (vector [5, 6])` | `` `Vector` has no `toList` `` | `Vector.foldr (op ::) [] (vector [5, 6])` |
| `Array.map (fn n => n * 2) (Array.fromList [5, 6])` | `` `Array` has no `map` `` | `Array.modify (fn n => n * 2) (Array.fromList [5, 6])` |
| `val counts = Array.array (3, 0)` | `` creating an array, which build-time evaluation may not run `` | `fun main () = let val counts = Array.array (3, 0) in Array.update (counts, 0, 1) end` |
| `List.sort Real.compareReal [2.5, 1.5]` | `` expected real * real -> order, found real * real -> real_order `` | `List.sort (fn (a, b) => if a > b then GREATER else LESS) [2.5, 1.5]` |
| `SOME 5 + 1` | `` `+` does not apply to int option `` | `getOpt (SOME 5, 0) + 1` |
| `SOME a = NONE` | `` `=` does not apply to a datatype with a constructor that takes an argument `` | `not (isSome (SOME a))` |
| `Option.isNone (SOME a)` | `` `Option` has no `isNone` `` | `not (isSome (SOME a))` |
| `Bool.toString a` | `` `Bool` has no `toString` `` | `if a then "true" else "false"` |

A list has no function that changes one of its values, and an array none that makes it longer. Make a new list with
`List.map`, and an array that is large enough from the start.
