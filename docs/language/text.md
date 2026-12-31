# Text

How a text is written, what one character of it holds, how a text is put together and taken apart, how a number comes
out of one, and every function for texts and characters. This page follows
[The language, piece by piece](the-language.md), which explains `val`, `fun`, `case` and lists.

| Piece | For |
|---|---|
| [How a text is written](#how-a-text-is-written) | `"warm"`, and signs such as `"` inside a text |
| [Texts and characters](#texts-and-characters) | `"w"` is one kind of value, `#"w"` another |
| [Letters that are not English](#letters-that-are-not-english) | `°`, `é`, `€`, and why each counts as more than one |
| [Putting texts together](#putting-texts-together) | `^`, `String.concat`, `String.concatWith` |
| [Taking a text apart](#taking-a-text-apart) | Words, pieces between commas, a command that somebody typed |
| [A number out of a text](#a-number-out-of-a-text) | `Int.fromString`, and numbers with a point |
| [A number into a text](#a-number-into-a-text) | Two places behind the point, `05`, a `-` in the place of `~` |
| [Every function of `String`](#every-function-of-string) | Texts |
| [Every function of `Char`](#every-function-of-char) | Characters |
| [Everything in `StringCvt`](#everything-in-stringcvt) | How `Real.fmt` writes a number |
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

To try a row of a table, say what it gives with `Log.line`, which shows [100
bytes](log.md#a-line-is-cut-at-100-bytes) of it. A text goes there as it is, a character `c` as `str c`, and a number `n`
as `Int.toString n`. For any other value ask with `case` whether it is the one you expect:

```sml
fun main () =
  ( Log.line (String.substring ("kitchen", 0, 4))
  ; Log.line (str (String.sub ("kitchen", 1)))
  ; Log.line (Int.toString (size "kitchen"))
  ; Log.line (case explode "hi" of [#"h", #"i"] => "as expected" | _ => "something else") )
```

```text
kitc
i
7
as expected
```

## How a text is written

A text stands between two `"`, on one line. Some signs cannot stand there as themselves, and `\` begins the way to write
them:

```sml
fun main () =
  ( Log.line "She said \"on\"."
  ; Log.line "A long text goes on \
             \in the next line."
  ; Log.line "Outside it is 21 \u00B0C." )
```

```text
She said "on".
A long text goes on in the next line.
Outside it is 21 °C.
```

A `\` at the end of a line and another one in front of the rest leave out all that is between them.

`ord` gives the number of a character, so this table shows which one each of them is:

| You write | It gives | What it is |
|---|---|---|
| `ord #"\""` | `34` | A quotation mark |
| `ord #"\\"` | `92` | One `\` |
| `ord #"\n"` | `10` | A new line |
| `ord #"\r"` | `13` | Back to the start of the line. Some parts want `\r\n` at the end of each line |
| `ord #"\t"` | `9` | A tab |
| `ord #"\a"` | `7` | A bell |
| `ord #"\b"` | `8` | One step back |
| `ord #"\v"` | `11` | A step down |
| `ord #"\f"` | `12` | A new page |
| `ord #"\065"` | `65` | The character with this number, always in three digits, up to 255 |
| `ord #"\^C"` | `3` | What a keyboard sends for Ctrl-C. So `\^A` is 1, and `\^Z` is 26 |
| `"\u00B0"` | `"°"` | The letter that Unicode calls U+00B0, always with four digits, in sixteens |
| `"\194\176"` | `"°"` | The same letter by its two bytes |

`smlm run` shows a new line inside a text as `\n`, one `\` as `\\`, and a tab as `\x09`, so that each `Log.line` stays one
line. The text itself has the one character.

## Texts and characters

A text is a `string`. One piece of it is a **character**, a `char`, written with a `#` in front. The two are different kinds
of values, and a text with one character is still a text:

| You write | It gives | What it does |
|---|---|---|
| `String.sub ("warm", 0)` | `#"w"` | The first character. Counting begins at 0 |
| `str #"w"` | `"w"` | A text of one character |
| `explode "abc"` | `[#"a", #"b", #"c"]` | A list of the characters |
| `implode [#"a", #"b", #"c"]` | `"abc"` | And back |
| `ord #"A"` | `65` | The number of a character |
| `chr 65` | `#"A"` | And back |
| `ord #"7" - ord #"0"` | `7` | What a digit stands for |

Nothing changes a text. A function gives a new one, and the old one stays as it is. To do something with every
character, give the function for one to `String.map`:

```sml
(* Capitals, and a line in the place of each blank. *)
fun label c = if c = #" " then #"_" else Char.toUpper c

fun main () = Log.line (String.map label "desk lamp 2")
```

```text
DESK_LAMP_2
```

| You write | The program stops, since |
|---|---|
| `String.sub ("warm", 4)` | `it went past the end of something (Bounds)` |
| `String.sub ("", 0)` | `it went past the end of something (Bounds)` |
| `chr 256` | `a number left the range of its type (Overflow)` |

## Letters that are not English

A character holds **one byte**, a number from 0 to 255. The letters from `a` to `z`, the digits and the signs of
an English keyboard take one each. Every other letter takes two, three or four, in the way called UTF-8:

| You write | It gives | What it is |
|---|---|---|
| `size "warm"` | `4` | One byte for each letter |
| `size "°"` | `2` | Two for `°`, `é`, `ü` or `ß` |
| `size "€"` | `3` | Three |
| `size "😀"` | `4` | Four |
| `explode "é"` | `[#"\195", #"\169"]` | The two bytes of an `é` |
| `String.map Char.toUpper "été"` | `"éTé"` | `toUpper` knows the letters from `a` to `z` only |

So you may write such letters in every text, join them, look for them and say them. Only these need care:

- **`size` counts bytes.** The program below counts letters. A few, such as a flag, are made of several and count as so many.
- **`#"é"` is refused**, since it does not fit into one character. Write `"é"`, a text.
- **`str` takes characters below 128 only.** One byte of an `é` is no text, and `str` stops the program there.
- **Do not cut a letter in two.** A text is always whole letters, and a function that would make another one stops the
  program.
- Which letters a screen can draw depends on its font. [Screens](screens.md) says what the fonts have.

The first byte of a letter is below 128 or above 191. The others are between, and that tells where a letter begins:

```sml
fun begins c = ord c < 128 orelse ord c > 191

fun letters text = length (List.filter (fn c => begins c) (explode text))

(* The front of a text, at most so many bytes, 0 or more, and never half a letter. *)
fun front (text, bytes) =
  if bytes >= size text then text
  else if begins (String.sub (text, bytes)) then String.substring (text, 0, bytes)
  else front (text, bytes - 1)

fun main () =
  ( Log.line (Int.toString (size "21.5 °C"))
  ; Log.line (Int.toString (letters "21.5 °C"))
  ; Log.line (front ("café au lait", 5))
  ; Log.line (front ("café au lait", 4)) )
```

```text
8
7
café
caf
```

| You write | The program stops, since |
|---|---|
| `String.substring ("café", 0, 4)` | `it went past the end of something (Bounds)` |
| `str (String.sub ("é", 0))` | `it went past the end of something (Bounds)` |
| `implode [#"\195"]` | `it went past the end of something (Bounds)` |
| `String.translate (fn c => str c) "é"` | `it went past the end of something (Bounds)` |

## Putting texts together

| You write | It gives | What it does |
|---|---|---|
| `"desk" ^ " " ^ "lamp"` | `"desk lamp"` | Joins texts |
| `String.concat ["a", "b", "c"]` | `"abc"` | Joins a list of them |
| `String.concatWith ", " ["a", "b", "c"]` | `"a, b, c"` | With something between each two |

Each `^` copies both of its texts. That is fine for a few. To build a long text in a loop, collect the pieces in a list and
join them once:

```sml
fun bar n = String.concat (List.tabulate (n, fn _ => "#"))

fun row values = String.concatWith ", " (List.map Int.toString values)

fun main () =
  ( Log.line (bar 12)
  ; Log.line (row [21, 24, 19]) )
```

```text
############
21, 24, 19
```

A text takes one byte of memory for each of its bytes, and the list that `explode` makes takes several times as
much. So do not `explode` a long text:

| You write | The program stops, since |
|---|---|
| `length (explode (String.concat (List.tabulate (900, fn _ => "0123456789"))))` | `it ran out of memory (HeapLimit)` |

## Taking a text apart

| You write | It gives | What it does |
|---|---|---|
| `String.substring ("kitchen", 2, 3)` | `"tch"` | From place 2, three bytes |
| `String.extract ("kitchen", 4, NONE)` | `"hen"` | From place 4 to the end |
| `String.tokens Char.isSpace "  light   on "` | `["light", "on"]` | The words |
| `String.fields (fn c => c = #",") "21,,40"` | `["21", "", "40"]` | What is between the commas, an empty piece too |
| `String.concatWith " " (String.tokens Char.isSpace " a  b ")` | `"a b"` | Without the blanks at both ends, and one between words |
| `String.concatWith " and " (String.fields (fn c => c = #"&") "thé&café")` | `"thé and café"` | Another text in the place of each `&` |
| `String.isPrefix "temp" "temp=21"` | `true` | Whether the second text begins with the first |
| `String.isSubstring "=" "temp=21"` | `true` | Whether the first text is somewhere in the second |

`tokens` and `fields` take a function that says of a character whether it is one that separates. `Char.isSpace` is such a
function: it says yes to a blank, a tab and the end of a line.

`case` compares texts, also inside a list. That is enough to understand what somebody typed:

```sml
fun answer line =
  case String.tokens Char.isSpace (String.map Char.toLower line) of
    ["light", "on"] => "The light goes on."
  | ["light", "off"] => "The light goes off."
  | ["say", word] => word
  | _ => "I know light on, light off, and say with one word."

fun main () =
  ( Log.line (answer "light on")
  ; Log.line (answer "  Light   OFF\n")
  ; Log.line (answer "say hello")
  ; Log.line (answer "dance") )
```

```text
The light goes on.
The light goes off.
hello
I know light on, light off, and say with one word.
```

The last line of such a `case`, with `_`, is needed, since a text can be anything.

`=` and `<>` ask whether two texts are the same. `<` and `>` put them in order by the numbers of their characters. There
all capitals come before all small letters, and a letter such as `é` comes behind both:

| You write | It gives | What it does |
|---|---|---|
| `"on" = "On"` | `false` | A capital is another character |
| `"apple" < "pear"` | `true` | `a` comes before `p` |
| `"Zebra" < "apple"` | `true` | Capitals come first |
| `"10" < "9"` | `true` | These are texts, not numbers |

To compare without regard to capitals, send both through `String.map Char.toLower` first.

## A number out of a text

`Int.fromString` gives the number at the beginning of a text, as an `option`, since there may be none. It skips blanks in
front, and does not mind what stands behind:

| You write | It gives | What it does |
|---|---|---|
| `Int.fromString "42 cm"` | `SOME 42` | The number at the beginning |
| `Int.fromString " -5"` | `SOME ~5` | `-`, `~` and `+` may stand in front |
| `Int.fromString "- 5"` | `NONE` | But right in front |
| `Int.fromString "2.9"` | `SOME 2` | It ends at the point |
| `Int.fromString "a5"` | `NONE` | No number at the beginning |
| `Int.fromString ""` | `NONE` | Nor here |
| `getOpt (Int.fromString "a5", 0)` | `0` | With a number to take in the place of `NONE` |
| `U32.fromString "ff"` | `SOME 255` | The types with a `u` read a number in sixteens |

| You write | The program stops, since |
|---|---|
| `Int.fromString "3000000000"` | `a number left the range of its type (Overflow)` |

So look at the length first when the text comes from a person or from a part. An `int` holds every number of nine digits.

This takes the number behind a name out of a line that a part sent:

```sml
fun number (name, line) =
  let
    fun named piece = String.isPrefix (name ^ "=") piece
  in
    case List.find (fn piece => named piece) (String.tokens (fn c => c = #";") line) of
      SOME piece =>
        let val value = String.extract (piece, size name + 1, NONE) in
          if size value < 10 then Int.fromString value else NONE
        end
    | NONE => NONE
  end

fun say (name, line) =
  case number (name, line) of
    SOME n => Log.line (name ^ " is " ^ Int.toString n)
  | NONE => Log.line ("no " ^ name)

fun main () =
  ( say ("temp", "temp=21;hum=40")
  ; say ("hum", "temp=21;hum=40")
  ; say ("wind", "temp=21;hum=40") )
```

```text
temp is 21
hum is 40
no wind
```

No function reads a number with a point yet. The `reading` below does. It reads the digits as one whole number, which is
why there may be nine of them at the most, and then moves the point. It gives `NONE` for a text with more digits, or with
anything else in it, a blank or the end of a line too. `String.tokens Char.isSpace` takes those away first.

```sml
fun digits text = size text < 10 andalso List.all Char.isDigit (explode text)

fun above text =
  case String.fields (fn c => c = #".") text of
    [whole] => if digits whole then Option.map Real.fromInt (Int.fromString whole) else NONE
  | [whole, behind] =>
      if digits (whole ^ behind) then
        Option.map (fn n => Real.fromInt n / Math.pow (10.0, Real.fromInt (size behind)))
          (Int.fromString (whole ^ behind))
      else NONE
  | _ => NONE

fun reading text =
  if String.isPrefix "-" text then Option.map Real.~ (above (String.extract (text, 1, NONE)))
  else above text

fun try text =
  case reading text of
    SOME x => Log.line (Real.toString x)
  | NONE => Log.line ("no number: " ^ text)

fun main () =
  ( try "21.5"
  ; try "-0.25"
  ; try "7"
  ; try "7up"
  ; try "1.2.3" )
```

```text
21.5
~0.25
7
no number: 7up
no number: 1.2.3
```

## A number into a text

| You write | It gives | What it does |
|---|---|---|
| `Int.toString 21` | `"21"` | An `int` |
| `Int.toString ~5` | `"~5"` | Its sign is `~`, as in a program |
| `Real.toString 21.5` | `"21.5"` | A `real`, as short as it can be: 100000.0 gives `1E5` |
| `Real.fmt (StringCvt.FIX (SOME 1)) 21.46` | `"21.5"` | With one place behind the point, [rounded](numbers.md#numbers-with-a-point) |
| `Real.fmt (StringCvt.FIX (SOME 2)) 21.0` | `"21.00"` | With two, zeros too |
| `Real.fmt (StringCvt.FIX (SOME 0)) 21.46` | `"21"` | With none, and no point |
| `U8.toString 60` | `"3C"` | The types with a `u` write in sixteens |

[Numbers](numbers.md#from-one-type-to-another) shows the way for the other types. The rest is a line or two of your own:

```sml
fun two n = if n < 10 then "0" ^ Int.toString n else Int.toString n

(* Minutes and seconds, for 0 seconds and more. *)
fun clock seconds = two (seconds div 60) ^ ":" ^ two (seconds mod 60)

(* For people, who write -5 and not ~5. *)
fun minus text = String.map (fn #"~" => #"-" | c => c) text

fun degrees x = minus (Real.fmt (StringCvt.FIX (SOME 1)) x) ^ " °C"

(* Blanks in front, until the text is so many bytes wide. *)
fun wide (text, n) = if size text < n then wide (" " ^ text, n) else text

fun main () =
  ( Log.line (clock 125)
  ; Log.line (degrees ~5.26)
  ; Log.line ("[" ^ wide (Int.toString 7, 4) ^ "]")
  ; Log.line ("[" ^ wide (Int.toString 1200, 4) ^ "]") )
```

```text
02:05
-5.3 °C
[   7]
[1200]
```

A number just below zero, such as `~0.04`, becomes `-0.0` in this way.

## Every function of `String`

A place and a size count bytes, and the first place is 0. `size`, `str`, `substring`, `concat`, `implode` and `explode` work
without the `String.` too.

| You write | It gives | What it does |
|---|---|---|
| `String.size "warm"` | `4` | How many bytes the text has |
| `String.sub ("warm", 3)` | `#"m"` | The character at a place. Stops the program where there is none |
| `String.substring ("warm", 1, 2)` | `"ar"` | From a place, so many bytes. Stops the program if they are not all there, or if a letter would be cut in two |
| `String.extract ("warm", 1, NONE)` | `"arm"` | From a place to the end. Stops as `substring` does |
| `String.extract ("warm", 1, SOME 2)` | `"ar"` | The same as `substring` |
| `String.append ("a", "b")` | `"ab"` | The same as `^` |
| `String.concat ["a", "b"]` | `"ab"` | Joins all texts of a list |
| `String.concatWith "-" ["a", "b"]` | `"a-b"` | With a text between each two |
| `String.str #"a"` | `"a"` | A text of one character. Stops the program at a character above 127 |
| `String.implode [#"a", #"b"]` | `"ab"` | A text of a list of characters. Stops the program if they make no whole letters |
| `String.explode "ab"` | `[#"a", #"b"]` | A list of the characters |
| `String.map Char.toUpper "ab"` | `"AB"` | Each character by a function. Stops as `implode` does |
| `String.translate (fn c => if c = #"&" then "and" else str c) "a & b"` | `"a and b"` | Each character by a function that gives a text, and all of these joined. With `str` in it, it stops the program at a letter such as `é` |
| `String.tokens Char.isSpace " a  b"` | `["a", "b"]` | The pieces between the characters that the function says yes to, without the empty ones. Stops the program if a letter would be cut in two |
| `String.fields Char.isSpace " a  b"` | `["", "a", "", "b"]` | And with the empty ones |
| `String.isPrefix "wa" "warm"` | `true` | Whether the second text begins with the first |
| `String.isSuffix "rm" "warm"` | `true` | Whether it ends with it |
| `String.isSubstring "ar" "warm"` | `true` | Whether it has it anywhere |
| `String.compare ("a", "b")` | `LESS` | Or `EQUAL`, or `GREATER`, for functions that sort |
| `String.collate Char.compare ("a", "b")` | `LESS` | The same, with a function of your own that compares two characters |
| `Bytes.length (String.toBytes "é")` | `2` | `toBytes` gives the bytes of the text, to send them to a part |
| `String.fromBytes (Bytes.buildHeap <<0x68:u8, 0x69:u8>>)` | `SOME "hi"` | The text that the bytes hold |
| `String.fromBytes (Bytes.buildHeap <<0xFF:u8>>)` | `NONE` | These bytes are no text |
| `String.maxSize` | `262136` | The most bytes that a text can have. The memory of a small board ends long before |

An empty text is at the beginning, at the end and inside of every text.

`substring`, `extract`, `str`, `tokens`, `fields`, `toBytes` and `fromBytes` copy nothing: what they give is a view of the
text that is there already. The others that give a text make a new one. A new text needs room in the memory, and so does
the list that `tokens`, `fields` and `explode` make. Where there is none the program stops.

| You write | The program stops, since |
|---|---|
| `String.substring ("warm", 2, 3)` | `it went past the end of something (Bounds)` |
| `String.substring ("warm", 2, ~1)` | `it went past the end of something (Bounds)` |
| `String.extract ("warm", 5, NONE)` | `it went past the end of something (Bounds)` |
| `String.str #"\176"` | `it went past the end of something (Bounds)` |
| `String.map (fn _ => #"\200") "ab"` | `it went past the end of something (Bounds)` |
| `String.fields (fn c => c = #"\195") "é"` | `it went past the end of something (Bounds)` |

## Every function of `Char`

`ord` and `chr` work without the `Char.` too. `<`, `>`, `=` and the others compare characters by their numbers.

| You write | It gives | What it does |
|---|---|---|
| `Char.ord #"a"` | `97` | The number of the character, from 0 to 255 |
| `Char.chr 97` | `#"a"` | The character with a number. Stops the program below 0 and above 255 |
| `Char.toU8 #"a"` | `97` | The number as a `u8` |
| `Char.fromU8 97` | `#"a"` | The character of a `u8`. Every one fits |
| `Char.succ #"a"` | `#"b"` | The next one. Stops the program at the last |
| `Char.pred #"b"` | `#"a"` | The one before. Stops the program at the first |
| `Char.toUpper #"a"` | `#"A"` | The capital of a letter from `a` to `z`. Any other character stays as it is |
| `Char.toLower #"A"` | `#"a"` | The small letter of one from `A` to `Z` |
| `Char.compare (#"a", #"b")` | `LESS` | Or `EQUAL`, or `GREATER` |
| `Char.contains "aeiou" #"e"` | `true` | Whether the text has the character |
| `Char.notContains "aeiou" #"e"` | `false` | Whether it has it not |
| `Char.minChar` | `#"\000"` | The first character |
| `Char.maxChar` | `#"\255"` | The last one |
| `Char.maxOrd` | `255` | Its number |

These ask what kind of character it is. To every byte of a letter such as `é` all of them say no:

| You write | It gives | What it does |
|---|---|---|
| `Char.isDigit #"7"` | `true` | `0` to `9` |
| `Char.isHexDigit #"F"` | `true` | `0` to `9`, `a` to `f`, `A` to `F` |
| `Char.isAlpha #"w"` | `true` | `a` to `z`, `A` to `Z` |
| `Char.isAlphaNum #"7"` | `true` | A letter or a digit |
| `Char.isUpper #"W"` | `true` | `A` to `Z` |
| `Char.isLower #"W"` | `false` | `a` to `z` |
| `Char.isSpace #"\t"` | `true` | A blank, `\t`, `\n`, `\v`, `\f` and `\r` |
| `Char.isPunct #"?"` | `true` | A sign that you see, neither letter nor digit |
| `Char.isGraph #" "` | `false` | All that you see: letters, digits and signs |
| `Char.isPrint #" "` | `true` | The same, and the blank |
| `Char.isCntrl #"\n"` | `true` | What you do not see: 0 to 31, and 127 |
| `Char.isAscii #"\127"` | `true` | 0 to 127, all that take one byte in a text |

| You write | The program stops, since |
|---|---|
| `Char.chr ~1` | `a number left the range of its type (Overflow)` |
| `Char.succ Char.maxChar` | `a number left the range of its type (Overflow)` |
| `Char.pred Char.minChar` | `a number left the range of its type (Overflow)` |

## Everything in `StringCvt`

`StringCvt` has no functions. It has the four ways in which `Real.fmt` and `F32.fmt` can write a number:

| With `Real` or `F32` | It gives | What it does |
|---|---|---|
| `Real.fmt (StringCvt.FIX (SOME 2)) 2.5` | `"2.50"` | So many places behind the point |
| `Real.fmt (StringCvt.FIX NONE) 2.5` | `"2.500000"` | Six |
| `Real.fmt (StringCvt.SCI (SOME 2)) 2500.0` | `"2.50E3"` | One digit in front of the point, so many behind, and how far to move the point |
| `Real.fmt (StringCvt.SCI NONE) 2500.0` | `"2.500000E3"` | Six |
| `Real.fmt (StringCvt.GEN (SOME 3)) 1234.0` | `"1230"` | So many digits in all at the most, without zeros at the end behind the point |
| `Real.fmt (StringCvt.GEN (SOME 3)) 25000000.0` | `"2.5E7"` | It takes the way with an `E` where that is shorter |
| `Real.fmt (StringCvt.GEN NONE) 2.5` | `"2.5"` | The same as `Real.toString` |
| `Real.fmt StringCvt.EXACT 2500.0` | `"0.25E4"` | All the digits that tell the number from every other, behind `0.` |

A `nan`, an `inf` and a `~inf` are written so by each of the four.

| You write | The program stops, since |
|---|---|
| `Real.fmt (StringCvt.FIX (SOME ~1)) 2.5` | `it went past the end of something (Bounds)` |
| `Real.fmt (StringCvt.SCI (SOME ~1)) 2.5` | `it went past the end of something (Bounds)` |
| `Real.fmt (StringCvt.GEN (SOME 0)) 2.5` | `it went past the end of something (Bounds)` |

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `"C:\data"` | `` an escape that SML does not define `` | `"C:\\data"` |
| `"\65"` | `` an escape that SML does not define `` | `"\065"` |
| `"21 \176C"` | `` the escapes of this literal spell no UTF-8 text `` | `"21 °C"` |
| `#"°"` | `` a character literal holds one 8-bit character, and this one takes more than one byte in UTF-8 `` | `"°"` |
| `#"on"` | `` a character literal must hold exactly one character `` | `"on"` |
| `#"a" ^ "b"` | `` the left side of `^` is a char, where a string belongs `` | `str #"a" ^ "b"` |
| `"warm" = #"w"` | `` the right side of `=` is a char, where a string belongs `` | `"warm" = "w"` |
| `Char.isDigit "5"` | `` expected char, found string `` | `Char.isDigit #"5"` |
| `"warm"[0]` | `` what stands here is no function but a value of type string `` | `String.sub ("warm", 0)` |
| `String.sub "warm" 0` | `` `String.sub` takes 2 values together, as in `String.sub (a, b)` `` | `String.sub ("warm", 0)` |
| `String.isPrefix ("a", b)` | `` `String.isPrefix` takes its values one after the other `` | `String.isPrefix "a" b` |
| `String.length a` | `` `String` has no `length`; there is `String.size` `` | `String.size a` |
| `String.toUpper a` | `` `String` has no `toUpper`; there is `Char.toUpper` `` | `String.map Char.toUpper a` |
| `String.contains a #"x"` | `` `String` has no `contains`; there is `Char.contains` `` | `Char.contains a #"x"` |
| `String.split a` | `` `String` has no `split` `` | `String.fields (fn c => c = #",") a` |
| `String.tokens #"," a` | `` expected char -> bool, found char `` | `String.tokens (fn c => c = #",") a` |
| `String.toInt a` | `` `String` has no `toInt` `` | `Int.fromString a` |
| `Int.fromString a + 1` | `` `+` does not apply to int option `` | `getOpt (Int.fromString a, 0) + 1` |
| `StringCvt.padLeft #"0" 2 a` | `` `StringCvt` has no `padLeft` `` | `if size a < 2 then "0" ^ a else a` |
| `Bool.toString a` | `` `Bool` has no `toString` `` | `if a then "yes" else "no"` |
| `Real.fmt (FIX (SOME 1)) 2.5` | `` there is no name `FIX` here; there is `StringCvt.FIX` `` | `Real.fmt (StringCvt.FIX (SOME 1)) 2.5` |
| `Real.fmt (StringCvt.FIX 1) 2.5` | `` expected int option, found int `` | `Real.fmt (StringCvt.FIX (SOME 1)) 2.5` |

Take care with a `\` that you did not mean: `"C:\temp"` is not refused, and has a tab in the place of `\t`.

There is nothing that puts a value into the middle of a text, as `{x}` or `%d` do in other languages. Join the pieces
with `^`.
