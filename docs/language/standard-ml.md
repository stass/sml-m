# Coming from Standard ML

SML/M is a dialect of Standard ML for small boards. This page is for whoever knows Standard ML. It tells what is
different: what is left out, what is new, and which names that you know do something else here. It says "Standard ML"
for the language of 1997 with its Basis, and SML/NJ 2026.3 is the compiler that it was compared with.

| Piece | For |
|---|---|
| [What stays](#what-stays) | A program that both would read |
| [What is new](#what-is-new) | Where the other pages tell of it |
| [What is left out](#what-is-left-out) | `exception`, `functor`, `infix`, and what to write |
| [Failing without exceptions](#failing-without-exceptions) | What stops a process, and `val*` |
| [Comparing with `=`](#comparing-with-) | Fewer types have it, and no function has it for every type |
| [Types that stay open](#types-that-stay-open) | The value restriction, `#name` and `...` |
| [Cases that are missing](#cases-that-are-missing) | An error, and not a warning |
| [Capitals in a pattern](#capitals-in-a-pattern) | Always a constructor |
| [Values outside every function](#values-outside-every-function) | They are worked out when the program is built |
| [Numbers and texts](#numbers-and-texts) | Names that you know, and what they do here |
| [The Basis](#the-basis) | What it lacks, and what to write |
| [Signatures](#signatures) | `:>`, `eqtype`, `include` |
| [Both meanings of `local`](#both-meanings-of-local) | The declaration, and the mark on a type |
| [Marks on a function](#marks-on-a-function) | `@noheap`, `@noalloc`, `@nosuspend` |
| [Regions](#regions) | Memory that is given back all at once |
| [Words that are taken](#words-that-are-taken) | `at`, `region`, `parse` and others |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`, put the example into `try.sml`, in the place of all that is there, and type
`smlm run`. Each line that a program says comes behind `main:`, the name of the process, which this page leaves out.

## What stays

```sml
signature STACK = sig
  type 'a stack
  val empty : 'a stack
  val push : 'a * 'a stack -> 'a stack
  val pop : 'a stack -> ('a * 'a stack) option
end

structure Stack :> STACK = struct
  type 'a stack = 'a list
  val empty = []
  val push = op ::
  fun pop [] = NONE
    | pop (first :: rest) = SOME (first, rest)
end

datatype 'a tree = Leaf | Node of 'a tree * 'a * 'a tree

fun insert less (x, tree) =
  let
    fun into Leaf = Node (Leaf, x, Leaf)
      | into (whole as Node (left, y, right)) =
          if less (x, y) then Node (into left, y, right)
          else if less (y, x) then Node (left, y, into right)
          else whole
  in
    into tree
  end

fun walk Leaf = []
  | walk (Node (left, x, right)) = walk left @ x :: walk right

fun main () =
  let
    val tree = foldl (insert op <) Leaf [3, 1, 2, 3]
    val stack = Stack.push (7, Stack.push (5, Stack.empty))
  in
    Log.line (String.concatWith " " (map Int.toString (walk tree)));
    case Stack.pop stack of
      SOME (top, _) => Log.line (Int.toString top)
    | NONE => ()
  end
```

```text
1 2 3
7
```

Datatypes, patterns with `as`, records, functions with several arguments, `let`, `local`, `withtype`, `while`, `ref`,
structures and signatures are as you know them. So are the signs with their order, `op`, the comments, and that the
left side is worked out before the right. A program begins with its function `main`.

## What is new

- Whole numbers of a fixed size, from `i8` to `u64`, and `f32` beside `real`: [Numbers](numbers.md).
- `result`, with the cases `Ok` and `Err`, and `val*`: [below](#failing-without-exceptions).
- A pattern with a question: `| n if n < 0 => ...` fits only where `n < 0` is true. A function has it too, as
  `fun size n if (n = 0) = "none"`. There a `=` in the question needs its parentheses.
- Bytes with their fields, `<<count:u16, rest:bytes>>`, to make them and as a pattern, and `parse`: [Bytes](bytes.md).
- Processes that send each other messages: [Processes and time](processes.md).
- [Marks on a function](#marks-on-a-function) and [regions](#regions), at the end of this page.

## What is left out

| You wrote | The compiler says | Write |
|---|---|---|
| `exception Missing` | `` SML/M has no exceptions, so no `exception` declaration: declare a datatype that lists the errors `` | `datatype error = Missing` |
| `if a then b else raise Fail "no"` | `` SML/M has no exceptions, so no `raise` `` | `if a then Ok b else Err "no"` |
| `hd a handle Empty => 0` | `` SML/M has no exceptions, so no `handle` `` | `case a of [] => 0 \| first :: _ => first` |
| `abstype id = Id of int with val first = Id 1 end` | `` SML/M has no `abstype` `` | `structure Id :> sig type id val first : id end = struct type id = int val first = 1 end` |
| `functor Box (Item : sig type t end) = struct type box = Item.t list end` | `` SML/M 0.1 has no functors or sharing constraints: write a structure for each use `` | `structure IntBox = struct type box = int list end` |
| `signature PAIR = sig type a type b sharing type a = b end` | `` SML/M 0.1 has no functors or sharing constraints `` | `signature PAIR = sig type a type b = a end` |
| `structure Id :> sig type t end where type t = int = struct type t = int end` | `` SML/M 0.1 has no `where type` `` | `structure Id :> sig type t = int end = struct type t = int end` |
| `infix 6 plus` | `` SML/M 0.1 has no fixity declarations: apply the function in prefix form `` | `fun plus (a, b) = a + b` |
| `fun op + (a, b) = a - b` | `` `+` is a fixed operator and cannot be rebound `` | `fun plus (a, b) = a - b` |
| `fun a + b = a - b` | `` `+` is a fixed operator, so no infix-form clause defines it `` | `fun plus (a, b) = a - b` |
| `datatype pair = op Pair of int * int` | `` SML/M has no `op` in a constructor binding `` | `datatype pair = Pair of int * int` |
| `val rec even = fn 0 => true \| n => odd (n - 1) and rec odd = fn 0 => false \| n => even (n - 1)` | `` SML/M has no `rec` after `and` in a `val` `` | `fun even 0 = true \| even n = odd (n - 1) and odd 0 = false \| odd n = even (n - 1)` |
| `foldl Int.+ 0 [1, 2]` | `` SML/M 0.1 has no qualified operator names: write `op +` `` | `foldl op + 0 [1, 2]` |
| `foldr List.@ [] [[1], [2]]` | `` write `List.append`, the function `@` names `` | `foldr op @ [] [[1], [2]]` |
| `map (op List.length) [[1]]` | `` a qualified identifier is not expected here `` | `map List.length [[1]]` |
| `fun member (x : ''a, xs) = List.exists (fn y => y = x) xs` | `` SML/M has no equality type variables `` | `fun member (same, x : 'a, xs) = List.exists (fn y => same (y, x)) xs` |
| `Log.line "hello"; fun main () = ()` | `` SML/M has no bare top-level expression `` | `fun main () = Log.line "hello"` |
| `#[1, 2]` | `` `#[` is not SML/M 0.1 syntax `` | `vector [1, 2]` |

- `val _ = 6 * 7` is allowed where the bare `6 * 7` is not. What it is good for is said
  [below](#values-outside-every-function).
- `div`, `mod`, `o` and `before` cannot be names of fields, as in `{mod = 1}`.
- `=`, `+`, `<` and the others mean what they mean, wherever they stand. A structure of yours with the name `List`
  does not change `@` either.

## Failing without exceptions

Where a function of the Basis raises an exception in Standard ML, the function of that name **stops the process**
here, and nothing in the process can catch that:

| You write | The program stops, since | Standard ML raises |
|---|---|---|
| `2147483647 + 1` | `a number left the range of its type (Overflow)` | `Overflow`, where an `int` ends |
| `10 div (5 - 5)` | `it divided by zero (DivideByZero)` | `Div` |
| `chr 300` | `a number left the range of its type (Overflow)` | `Chr` |
| `List.nth ([5, 6], 2)` | `it went past the end of something (Bounds)` | `Subscript` |
| `Array.array (~1, 0)` | `it went past the end of something (Bounds)` | `Size` |
| `hd []` | `it went past the end of something (Bounds)` | `Empty` |
| `valOf NONE` | `it went past the end of something (Bounds)` | `Option` |
| `ListPair.zipEq ([1], [2, 3])` | `it went past the end of something (Bounds)` | `UnequalLengths` |
| `Int.fromString "3000000000"` | `a number left the range of its type (Overflow)` | `Overflow`, where an `int` ends |
| `General.unreachable ()` | `it came to a place that it calls unreachable (Unreachable)` | `Fail`, where you write `raise Fail "no"` |

So ask first, or take the function that gives an `option`. `List.tryNth` is one, and [Numbers](numbers.md) and [Many
values, or none](many-values.md) have the others.

A function of your own gives a `result`. `val*` takes the value out of an `Ok`. At an `Err` the `let` ends there, and
the `Err` is its value, so an error passes through as an exception would:

```sml
datatype error = NotANumber of string | TooLarge of int

fun number text =
  case Int.fromString text of
    SOME n => Ok n
  | NONE => Err (NotANumber text)

fun percent text =
  let
    val* n = number text
    val* _ = if n > 100 then Err (TooLarge n) else Ok ()
  in
    Ok (n * 255 div 100)
  end

fun say (Ok level) = Log.line ("level " ^ Int.toString level)
  | say (Err (NotANumber text)) = Log.line (text ^ " is no number")
  | say (Err (TooLarge n)) = Log.line (Int.toString n ^ " is too large")

fun main () = (say (percent "50"); say (percent "high"); say (percent "120"))
```

```text
level 127
high is no number
120 is too large
```

| You wrote | The compiler says | Write |
|---|---|---|
| `let val* n = Int.fromString a in Ok n end` | `` `val*` takes a `result`, and this is int option: write `Result.fromOption err e` `` | `let val* n = Result.fromOption "no number" (Int.fromString a) in Ok n end` |
| `let val* n = Ok 5 in n + 1 end` | `` wrap the value in `Ok` `` | `let val* n = Ok 5 in Ok (n + 1) end` |
| `val* n = Ok 5` | `` `val*` stands only among the declarations of a `let` `` | `val n = case Ok 5 of Ok n => n \| Err () => 0` |

`General.unreachable ()` has every type, as `raise` has. It is for a case that cannot come.

**A function that waits for itself needs stack**, and a board has little. This one stops at a thousand numbers and
works with two hundred:

| You write | The program stops, since |
|---|---|
| `let fun sum [] = 0 \| sum (n :: rest) = n + sum rest in sum (List.tabulate (1000, fn n => n)) end` | `it ran out of stack (StackLimit)` |

| You write | It gives |
|---|---|
| `let fun sum [] = 0 \| sum (n :: rest) = n + sum rest in sum (List.tabulate (200, fn n => n)) end` | `19900` |
| `foldl op + 0 (List.tabulate (1000, fn n => n))` | `499500` |

A call that is the last thing a function does needs none, and none of the functions of `List` does. `stack_bytes` in
[the project file](project-file.md#processes) gives a process more.

## Comparing with `=`

`=` and `<>` compare whole numbers, `bool`, `char`, `string`, `unit`, a datatype of which no case carries a value, a
`Process.pid`, and a type that its signature calls [`eqtype`](#signatures). They compare nothing else:

| You wrote | The compiler says | Write |
|---|---|---|
| `(1, 2) = (1, 3)` | `` `=` does not apply to tuples; compare their components `` | `1 = 1 andalso 2 = 3` |
| `{x = 1} = {x = 2}` | `` `=` does not apply to records; compare their fields `` | `#x {x = 1} = #x {x = 2}` |
| `[1] = [2]` | `` `=` does not apply to lists; compare them with `List.collate` `` | `List.collate Int.compare ([1], [2]) = EQUAL` |
| `a = []` | `` `=` does not apply to lists `` | `null a` |
| `a = SOME 1` | `` `=` does not apply to a datatype with a constructor that takes an argument `` | `case a of SOME 1 => true \| _ => false` |
| `vector [1] = vector [2]` | `` `=` does not apply to vectors; compare them with `Vector.collate` `` | `Vector.collate Int.compare (vector [1], vector [2]) = EQUAL` |
| `ref 1 = ref 1` | `` `=` does not apply to ref cells; compare what they hold `` | `!(ref 1) = !(ref 1)` |
| `Array.fromList [1] = Array.fromList [1]` | `` `=` does not apply to arrays, which have no identity comparison `` | `Array.collate Int.compare (Array.fromList [1], Array.fromList [1]) = EQUAL` |
| `a = 1.5` | `` `=` does not apply to floats; compare them with `Real.==` `` | `Real.== (a, 1.5)` |
| `case a of 1.5 => true \| _ => false` | `` a float literal cannot be a pattern `` | `Real.== (a, 1.5)` |

- For a `ref` and an array, Standard ML asks whether both are the same one. Nothing here asks that. What the table
  gives in their place compares what they hold.
- Numbers with a point have no `=` in Standard ML either.

And `=` is for one type at a time. A function that compares what it gets works for the type that the function shows,
or that you write. It cannot work for two:

| You wrote | The compiler says | Write |
|---|---|---|
| `fun same (a, b) = a = b` | `` the operand type of this `=` or `<>` is not fixed by its declaration; an annotation is needed `` | `fun same (a : int, b) = a = b` |
| `fun same (a : 'a, b) = a = b` | `` `=` does not apply to a type variable, which stands for any type; pass a comparison as an argument `` | `fun same (equal, a : 'a, b : 'a) = equal (a, b) : bool` |
| `let fun same (a, b) = a = b in same (1, 2) orelse same ("a", "b") end` | `` is one type in its whole top-level declaration: write one helper for each type `` | `let fun same (a : int, b) = a = b fun alike (a : string, b) = a = b in same (1, 2) orelse alike ("a", "b") end` |

A function for every type takes the comparison, and `op =` is one:

```sml
fun member (same, x, xs) = List.exists (fn y => same (x, y)) xs

fun samePoint ((a, b), (c, d) : int * int) = a = c andalso b = d

fun say yes = Log.line (if yes then "in" else "out")

fun main () =
  ( say (member (op =, 3, [1, 2, 3]))
  ; say (member (op =, "red", ["green", "blue"]))
  ; say (member (samePoint, (1, 2), [(0, 0), (1, 2)])) )
```

```text
in
out
in
```

## Types that stay open

The types are found as in Standard ML, and an `'a` that you write is a promise here too. Where the compiler cannot
tell a type by the end of a declaration, it does not look at the declarations behind it:

| You wrote | The compiler says | Write |
|---|---|---|
| `val none = rev []` | `` the type 'a list of this top-level binding is not fixed by its declaration `` | `val none : int list = rev []` |
| `val same = (fn x => x) (fn y => y) val five = same 5` | `` the type 'a -> 'a of this top-level binding is not fixed by its declaration `` | `fun same x = (fn x => x) (fn y => y) x val five = same 5` |
| `fun name r = #name r` | `` the record type of the field selector `#name` is not fixed by its declaration `` | `fun name (r : {name : string, age : int}) = #name r` |
| `fun name {name, ...} = name` | `` the record type of this record pattern with `...` is not fixed by its declaration `` | `fun name ({name, ...} : {name : string, age : int}) = name` |
| `datatype 'a nest = End \| Nest of ('a * 'a) nest` | `` this datatype is not regular `` | `datatype 'a nest = End \| Nest of 'a * 'a * 'a nest` |

- The two about fields are refused in Standard ML too.
- `val id = fn x => x` and `val empty = []` hold for every type, as you expect.
- `+` and `<` take `int` where nothing says otherwise, as in Standard ML, so `fun double n = n + n` is for `int`.
- A `datatype` inside a `let` may leave it. The value keeps its type, and only the names of its cases are gone:

```sml
fun lamp on =
  let
    datatype state = On | Off
  in
    if on then On else Off
  end

fun main () = Log.line (if lamp true = lamp false then "same" else "different")
```

```text
different
```

## Cases that are missing

A match that leaves something out is an error, and so is a pattern that can never fit. SML/NJ only warns of the first.

| You wrote | The compiler says | Write |
|---|---|---|
| `fun first (x :: _) = x` | `` the clauses of this function are not exhaustive: no clause matches [] `` | `fun first [] = NONE \| first (x :: _) = SOME x` |
| `case a of 0 => "none" \| 1 => "one"` | `` this match is not exhaustive: no rule matches 2 `` | `case a of 0 => "none" \| 1 => "one" \| _ => "many"` |
| `case a of 0 => "none" \| _ => "many" \| 1 => "one"` | `` this rule is redundant `` | `case a of 0 => "none" \| 1 => "one" \| _ => "many"` |
| `let val (x :: _) = a in x + 1 end` | `` this val pattern does not match every value: it does not match [] `` | `case a of x :: _ => x + 1 \| [] => 0` |

So `Match` and `Bind` never come. A case with a question, `| n if n < 0`, counts as one that may not fit.

## Capitals in a pattern

A name in a pattern that begins with a capital letter is a constructor. Standard ML takes one that it does not know for a
variable, which fits every value: a slip in the last line of a function is then never told, nor is a constructor missed
there that you add later.

| You wrote | The compiler says | Write |
|---|---|---|
| `datatype light = Red \| Green fun next Red = Green \| next Gren = Red` | `` there is no constructor `Gren` here: did you mean `Green`? `` | `datatype light = Red \| Green fun next Red = Green \| next Green = Red` |
| `val Size = 3` | `` there is no constructor `Size` here: a name for a value begins with a small letter `` | `val size = 3` |
| `fun twice F x = F (F x)` | `` there is no constructor `F` here: a name for a value begins with a small letter `` | `fun twice f x = f (f x)` |

The name that a `fun` declares is in no pattern: `fun F x = x` stays. So does a constructor with a small letter, such as
`nil`.

## Values outside every function

A `val` outside every function is worked out on your computer, when the program is built, and lies in the program as a
constant. What cannot be known there is refused:

| You wrote | The compiler says | Write |
|---|---|---|
| `val count = ref 0` | `` creating a ref, which build-time evaluation may not run `` | `fun main () = let val count = ref 0 in count := !count + 1 end` |
| `val row = Array.array (3, 0)` | `` creating an array, which build-time evaluation may not run `` | `val row = Vector.tabulate (3, fn _ => 0)` |
| `val _ = Log.line "hello"` | `` saying a line, which build-time evaluation may not run `` | `fun main () = Log.line "hello"` |
| `val large = 100000 * 100000` | `` fault Overflow at try.sml:1:13 `` | `val large : i64 = 100000 * 100000` |
| `val up = map (fn n => n + 1) fun main () = ignore (up [1])` | `` this top-level value holds a function that 0.1 cannot write as a constant: a partial application `` | `fun up ns = map (fn n => n + 1) ns fun main () = ignore (up [1])` |

- So there is no `ref` that all functions see. Make it in `main` and hand it on, or hand on the value itself.
- `val add = op +` and `val double = fn n => n * 2` are fine. A function made of another one with only some of its
  arguments, or by `o`, is not, nor is one that holds a value from inside a `let` or another function. The compiler
  says so where the function is used, and nothing where it never is.
- All of them together may take ten million steps. A `val` that needs more is refused, so work that out in `main`.
- `val _ = if size "abc" = 3 then () else General.unreachable ()` is a check. If it does not hold, the program is not
  built.

## Numbers and texts

These names are there with the type that you know, and give something that you may not expect:

| You write | It gives | What it does |
|---|---|---|
| `Int.precision` | `SOME 32` | An `int` has 32 bits, and beyond it [the process stops](#failing-without-exceptions). `i64` is the largest |
| `U32.wordSize` | `32` | `word` is `u32`, and `byte` is `u8` |
| `U8.truncate 300` | `44` | What `Word8.fromLarge` does. `U8.fromInt 300` stops the process, where `Word8.fromInt` drops bits |
| `Int.toBits ~1` | `0xFFFFFFFF` | What `Word32.fromInt ~1` does. `U32.fromInt ~1` stops |
| `Real.fmt (StringCvt.FIX (SOME 2)) 0.375` | `"0.37"` | A last 5 with nothing behind it is dropped, as SML/NJ does. C rounds this one up |
| `Real.fmt (StringCvt.FIX (SOME 0)) 3.5` | `"3"` | So this is not what `Real.round` gives, which is 4 |
| `Real.toString 0.0012` | `"0.0012"` | SML/NJ writes `1.2E~3` |
| `size "é"` | `2` | It counts bytes, and a text is always UTF-8 |
| `ord (String.sub ("é", 0))` | `195` | A `char` is one byte |

| You write | The program stops, since |
|---|---|
| `U8.fromInt 300` | `a number left the range of its type (Overflow)` |
| `U32.fromInt ~1` | `a number left the range of its type (Overflow)` |
| `str (chr 233)` | `it went past the end of something (Bounds)` |
| `substring ("é", 0, 1)` | `it went past the end of something (Bounds)` |

The last two would give half a letter, which is no text. For any bytes there is the type [`bytes`](bytes.md).

| You wrote | The compiler says | Write |
|---|---|---|
| `"\233"` | `` the escapes of this literal spell no UTF-8 text `` | `"é"` |
| `#"é"` | `` a character literal holds one 8-bit character, and this one takes more than one byte in UTF-8 `` | `"é"` |
| `3000000000` | `` this literal is outside the range of int, -2147483648 to 2147483647 `` | `(3000000000 : i64)` |

A number needs no `0w` to be of a type with a `u`: `200` is a `u8` where one is asked for.

## The Basis

`Int`, `Real`, `Math`, `Char`, `String`, `List`, `ListPair`, `Option`, `Vector`, `Array` and `General` have the names
of Standard ML, though not all of them. [Numbers](numbers.md), [Text](text.md) and [Many values, or
none](many-values.md) name every function that there is. `Bool`, `Time` and `StringCvt` have few of theirs. Other
structures have another name, or are not there:

| You wrote | The compiler says | Write |
|---|---|---|
| `Word8.fromInt 5` | `` there is no structure `Word8` here `` | `U8.fromInt 5` |
| `Word.<< (0w1, 0w3)` | `` there is no structure `Word` here `` | `U32.shiftLeft (0w1, 0w3)` |
| `U32.<< (0w1, 0w3)` | `` `U32` has no `<<` `` | `U32.shiftLeft (0w1, 0w3)` |
| `Int32.toString 5` | `` there is no structure `Int32` here `` | `Int.toString 5` |
| `LargeInt.toString 5` | `` there is no structure `LargeInt` here `` | `I64.toString 5` |
| `Word8Vector.fromList [5]` | `` there is no structure `Word8Vector` here `` | `Bytes.fromList [5]` |
| `IntVector.fromList [5]` | `` there is no structure `IntVector` here `` | `Vector.fromList [5]` |
| `Substring.full "warm"` | `` there is no structure `Substring` here `` | `String.extract ("warm", 0, NONE)` |
| `TextIO.print "hello"` | `` there is no structure `TextIO` here `` | `Log.line "hello"` |
| `print "hello"` | `` `print` is not offered, since a program on a board has no terminal `` | `Log.line "hello"` |
| `Bool.toString true` | `` `Bool` has no `toString` `` | `if true then "true" else "false"` |
| `Int.fmt StringCvt.HEX 255` | `` `Int` has no `fmt` `` | `U32.toString (U32.fromInt 255)` |
| `StringCvt.padLeft #" " 5 "21"` | `` `StringCvt` has no `padLeft` `` | `String.concat (List.tabulate (Int.max (0, 5 - size "21"), fn _ => " ")) ^ "21"` |
| `Real.compare (1.0, 2.0)` | `` `Real.compare` is not offered, since it fails on a NaN `` | `Real.compareReal (1.0, 2.0)` |
| `Math.sqrt 2.0` | `` `Math` has no `sqrt` `` | `Math.pow (2.0, 0.5)` |
| `Time.now ()` | `` `Time.now` is not offered, since SML's reads the calendar `` | `Time.deadline (Time.fromSeconds 0)` |

- `Time.duration`, a length of time, and `Time.instant`, a point in time, are two types here, where Standard ML has
  `Time.time` for both.
- A piece of a text or of `bytes` is no copy, so `Substring` is not missed.
- `List.sort Int.compare` sorts. It takes a function that gives an `order`, not one that gives a `bool`.

## Signatures

A signature may have `val`, `type t`, `type t = int`, `eqtype`, `datatype`, `datatype t = datatype u`, `structure` and
`include`. Behind `:` the types stay visible, and behind `:>` a `type t` is a new type, as in Standard ML.

`=` works for such a new type only if the signature says `eqtype`, as in Standard ML. What is different is that only a
type [that has `=` here](#comparing-with-) can stand behind it, so no tuple and no record:

```sml
signature SENSOR = sig
  eqtype id
  type reading
  val first : id
  val next : id -> id
  val read : id -> reading
  val degrees : reading -> int
end

structure Sensor :> SENSOR = struct
  type id = int
  type reading = {id : id, tenths : int}
  val first = 1
  fun next id = id + 1
  fun read id = {id = id, tenths = 200 + id}
  fun degrees ({tenths, ...} : reading) = tenths div 10
end

fun main () =
  let
    val second = Sensor.next Sensor.first
  in
    Log.line (if second = Sensor.first then "the same" else "another");
    Log.line (Int.toString (Sensor.degrees (Sensor.read second)))
  end
```

```text
another
20
```

| You wrote | The compiler says | Write |
|---|---|---|
| `structure Spot :> sig eqtype t end = struct type t = int * int end` | `` the structure declares the type `t` as int * int, which `=` does not admit `` | `structure Spot :> sig type t val same : t * t -> bool end = struct type t = int * int fun same ((a, b), (c, d) : t) = a = c andalso b = d end` |
| `structure Maybe :> sig datatype 'a option = NONE \| SOME of 'a end = struct datatype option = datatype option end` | `` specify it with `datatype option = datatype option` `` | `structure Maybe :> sig datatype option = datatype option end = struct datatype option = datatype option end` |

## Both meanings of `local`

`local ... in ... end` hides what stands behind `local`, as you know it. A structure can be hidden too:

```sml
local
  structure Scale = struct
    fun times (n, factor) = n * factor div 10
  end
  val offset = 32
in
  fun fahrenheit celsius = Scale.times (celsius, 18) + offset
end

fun main () = Log.line (Int.toString (fahrenheit 20))
```

```text
68
```

The other `local` stands in front of a type: `fun total (row : local (int array)) = ...`. It is a promise that the
function does not keep `row`. It matters mostly with [regions](#regions).

## Marks on a function

A mark in front of `fun` has the compiler check that the function never does something:

- `@noheap`: it makes nothing in the memory that is cleaned up now and then, the **heap**. It may use a
  [region](#regions).
- `@noalloc`: nor in a region.
- `@nosuspend`: it never waits for a message or for time to pass.

They hold for all that the function calls. Several may stand there:

```sml
@noalloc @nosuspend
fun smooth (old : u16, new : u16) = old - old div 4 + new div 4

@noheap
fun name level if level > 150 = "high"
  | name _ = "low"

fun main () =
  let
    val level = smooth (100, 400)
  in
    Log.line (Int.toString (U16.toInt level));
    Log.line (name (U16.toInt level))
  end
```

```text
175
high
```

A list, a `ref`, an array, a text that is put together, and a `fn` that uses a name of the function around it are made
in the heap. A tuple, a record, a number and a text that you write are not. A case of a datatype that carries values
may be: one that holds its own type always is, as `Node` of a tree, and `SOME` of a number is not. `Ok 5` is where the
`Err` beside it has a text. The compiler tells you which it is.

| You wrote | The compiler says | Write |
|---|---|---|
| `@noheap fun main () = Log.line ("a" ^ "b")` | `` main is annotated @noheap, but main -> append -> a bytes or bits value allocates on the heap `` | `@noheap fun main () = (Log.line "a"; Log.line "b")` |
| `@noheap fun half n = if n mod 2 = 0 then Ok (n div 2) else Err "odd" fun main () = ignore (half 4)` | `` half -> the constructor Ok allocates on the heap `` | `@noheap fun half n = if n mod 2 = 0 then SOME (n div 2) else NONE fun main () = ignore (half 4)` |
| `fun add a = fn b => a + b @noheap fun main () = ignore (add 1 2)` | `` main -> add -> a closure of fn allocates on the heap `` | `fun add a b = a + b @noheap fun main () = ignore (add 1 2)` |
| `@noalloc fun main () = region r limit 64 in ignore (Array.newIn (r, 4, 0)) end` | `` main -> an array allocates in a region `` | `@noheap fun main () = region r limit 64 in ignore (Array.newIn (r, 4, 0)) end` |
| `@nosuspend fun main () = Process.sleep (Time.fromSeconds 1)` | `` main -> sleep -> a sleep waits `` | `fun main () = Process.sleep (Time.fromSeconds 1)` |
| `@noheap val up = fn n => n + 1` | `` `@noheap` is an effect annotation, which stands only before `fun` `` | `@noheap fun up n = n + 1` |

- The arrows show the way from your function to the place. The first name is yours.
- Only a function that the program uses is checked.
- `xs @ys` still joins two lists. Only these three names behind a `@` make a mark.

## Regions

Most programs need none, and what this page has said so far is enough for them. A **region** is a piece of memory for
what you need only for a moment. At its `end` all of it is given back at once, and nothing has to be cleaned up. So a
function with `@noheap` can have an array:

```sml
@noheap
fun middle (a, b, c) =
  region r limit 64 in
    let
      val row = Array.newIn (r, 3, 0)
      fun swap (i, j) =
        let val x = Array.sub (row, i)
        in Array.update (row, i, Array.sub (row, j)); Array.update (row, j, x) end
      fun order (i, j) = if Array.sub (row, i) > Array.sub (row, j) then swap (i, j) else ()
    in
      Array.update (row, 0, a);
      Array.update (row, 1, b);
      Array.update (row, 2, c);
      order (0, 1);
      order (1, 2);
      order (0, 1);
      Array.sub (row, 1)
    end
  end

fun main () = Log.line (Int.toString (middle (23, 91, 22)))
```

```text
23
```

- `r` is a name that you choose. `limit 64` is how many bytes may go in, a few for each thing beside its contents. It
  may be any number that the program knows there.
- A function whose name ends in `In` puts what it makes into the region: `Array.newIn`, `Vector.tabulateIn`,
  `Vector.fromListIn`, `Bytes.copyIn`, `Bytes.buildIn` and `Process.receiveIn` are some.
- `at r` puts a `ref`, a `fn` or a case of a datatype there, if it would be made in the heap otherwise: `ref 0 at r`,
  `(1 :: rest) at r`. A list that is written `[1, 2]` cannot be placed so.
- What is made without either goes into the heap, inside a region too.
- What goes in beyond the limit stops the process. So does more than the process has for all its regions, which is
  1024 bytes. `scratch_bytes` in [the project file](project-file.md#processes) changes that.

| You write | It gives | What it does |
|---|---|---|
| `region r limit 64 in Array.length (Array.newIn (r, 4, 0)) end` | `4` | The value behind `in` is that of the whole |
| `region r limit 64 in !(ref 5 at r) end` | `5` | A `ref` in the region |
| `region r limit 64 in length ((1 :: []) at r) end` | `1` | A list of one value in it |
| `region r limit 16 in Option.isSome (Array.tryNewIn (r, 10, 0)) end` | `false` | Asks whether there is room |

| You write | The program stops, since |
|---|---|
| `region r limit 16 in Array.length (Array.newIn (r, 10, 0)) end` | `a region was full (RegionLimit)` |
| `region r limit 4096 in Array.length (Array.newIn (r, 500, 0)) end` | `a region was full (RegionLimit)` |

One rule goes with it: **nothing may point into a region that is gone.** The compiler checks it, so a program that is
built never breaks it.

| You wrote | The compiler says | Write |
|---|---|---|
| `fun main () = ignore (region r limit 64 in Array.newIn (r, 4, 0) end)` | `` borrows from the block's own region; copy that value to the heap `` | `fun main () = ignore (region r limit 64 in Array.sub (Array.newIn (r, 4, 0), 0) end)` |
| `fun main () = let val kept = ref (Array.array (1, 0)) in region r limit 64 in kept := Array.newIn (r, 4, 0) end end` | `` build that value on the heap instead of in the region `` | `fun main () = let val kept = ref (Array.array (1, 0)) in kept := Array.array (4, 0) end` |
| `fun main () = region r limit 64 in let val row = Array.newIn (r, 4, 0) val at0 = fn n => Array.sub (row, n) in ignore (at0 1) end end` | `` this closure, built on the heap, captures the value `` | `fun main () = region r limit 64 in let val row = Array.newIn (r, 4, 0) val at0 = (fn n => Array.sub (row, n)) at r in ignore (at0 1) end end` |
| `fun main () = region r limit 64 in ignore ([1, 2] at r) end` | `` `at` places the object that a constructor, `ref` or `fn` builds where it is written `` | `fun main () = region r limit 64 in ignore ((1 :: ((2 :: []) at r)) at r) end` |
| `fun main () = region a limit 64 in region b limit 32 in ignore (Array.newIn (a, 4, 0)) end end` | `` `a` is not the innermost region open here, `b` is `` | `fun main () = region a limit 64 in region b limit 32 in ignore (Array.newIn (b, 4, 0)) end end` |
| `fun loop n = region r limit 64 in let val row = Array.newIn (r, 4, n) in if Array.sub (row, 0) = 0 then () else loop (n - 1) end end fun main () = loop 3` | `` each turn opens one more region and leaves none; end the block, then call `` | `fun loop n = if region r limit 64 in Array.sub (Array.newIn (r, 4, n), 0) = 0 end then () else loop (n - 1) fun main () = loop 3` |
| `fun keep (last : bytes ref, x : local bytes) = last := x fun main () = keep (ref (Bytes.fromList []), Bytes.fromList [5])` | `` this write stores the `local` parameter `` | `fun keep (last : bytes ref, x) = last := x fun main () = keep (ref (Bytes.fromList []), Bytes.fromList [5])` |
| `fun use f = region r limit 64 in f (Array.newIn (r, 4, 0)) : int end fun main () = ignore (use Array.length)` | `` to a parameter that the function it calls keeps or that its type leaves unmarked `` | `fun use (f : local (int array) -> int) = region r limit 64 in f (Array.newIn (r, 4, 0)) end fun main () = ignore (use Array.length)` |

A function can put something into the region of whoever calls it. It takes the region beside its other values:

```sml
fun squares (r : region, n) =
  let
    val row = Array.newIn (r, n, 0)
    fun fill i = if i < n then (Array.update (row, i, i * i); fill (i + 1)) else ()
  in
    fill 0;
    row
  end

fun total (row : local (int array)) = Array.foldl op + 0 row

fun main () = Log.line (Int.toString (region r limit 128 in total (squares (r, 5)) end))
```

```text
30
```

- `total` promises with its `local` that it keeps no part of `row`. You may leave the mark out, since the compiler
  sees what a `fun` does. It needs the mark in the type of a function that is handed over, as in the last row above,
  and in a signature. There a function without it takes nothing that lies in a region.

## Words that are taken

These cannot be names of yours. In Standard ML they can, but for `with`:

| You wrote | The compiler says | Write |
|---|---|---|
| `val at = 5` | `` `at` is a reserved word `` | `val place = 5` |
| `fun region n = n + 1` | `` `region` is a reserved word `` | `fun area n = n + 1` |
| `fun parse text = Int.fromString text` | `` `parse` is a reserved word `` | `fun read text = Int.fromString text` |
| `val with = 5` | `` `with` is a reserved word `` | `val added = 5` |
| `val noheap = true` | `` `noheap` is reserved for the effect annotation `@noheap` `` | `val withoutHeap = true` |
| `structure Services = struct val first = 1 end` | `` the name Services is taken `` | `structure Helpers = struct val first = 1 end` |

`noalloc` and `nosuspend` are taken as `noheap` is. The words of what is left out, such as `exception`, `raise`,
`functor` and `infix`, stay words of the language. `<<` and `>>` begin and end [bytes](bytes.md), so neither can be a
name.

## Know more

- The language from its beginning, with short examples: [The language, piece by piece](the-language.md).
- Every function: [Numbers](numbers.md), [Text](text.md), [Many values, or none](many-values.md), [Bytes](bytes.md),
  [Processes and time](processes.md).
- A first program on a board: [the guide](../guide/README.md).
