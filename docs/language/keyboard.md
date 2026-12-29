# Reading a keyboard

The LilyGO T-Deck has a small keyboard. This says on the computer each key that you type:

```sml
fun echo keys =
  ( Log.line (String.str (Keyboard.key keys))
  ; echo keys )

fun main {keys : Keyboard.tdeck} = echo keys
```

with this project file:

```toml
libraries = ["keyboard"]

[devices]
keys = { at = "INTERNAL", address = 0x55 }
```

Start it with `smlm run`, and type `hello` on the T-Deck. The computer shows:

```text
main: h
main: e
main: l
main: l
main: o
```

`Keyboard.key keys` waits until you type, and is the character that you typed. `String.str` makes a
text of it, and `echo` begins again.

**The call waits for you, and for the keyboard.** The next line of the program does not run before a
key comes. If the keyboard does not answer, `smlm run` shows one line,
`main: the keyboard does not answer: switch the board off and on`, and the program goes on when it
answers again. For a program that has something else to do meanwhile, see
[the last program](#a-program-with-other-work).

**This board can run this:** the [T-Deck and the T-Deck Plus](../t-deck.md), with their own keyboard.
There is nothing to wire. The library has read the keys of a T-Deck Plus, a line with two characters
taken back among them; `Keyboard.key` itself has not run on a board.

## A whole line

This collects the keys and says the line when you press Enter. The key that deletes takes the last
character away:

```sml
(* Says each line that is typed on the T-Deck's keyboard, once Enter is pressed. *)

(* Eighty characters are kept, and the keys behind them do nothing. *)
fun longer (line, key) =
  if String.size line < 80 andalso Char.isPrint key then line ^ String.str key else line

fun shorter line = String.substring (line, 0, Int.max (String.size line - 1, 0))

fun run (keys, line) =
  case Keyboard.key keys of
    #"\r" => (Log.line line; run (keys, ""))
  | #"\b" => run (keys, shorter line)
  | key => run (keys, longer (line, key))

fun main {keys : Keyboard.tdeck} =
  ( Log.line "type something, then press Enter"
  ; run (keys, "") )
```

The project file is the same. This is [`examples/keyboard`](../../examples/keyboard/keyboard.sml). Type
`hello there`, press the key that deletes twice, type `ok` and press Enter. The computer shows:

```text
main: type something, then press Enter
main: hello theok
```

## What each part does

**The project file.** `libraries = ["keyboard"]` brings the library in. `INTERNAL` is the pair of wires
inside the T-Deck, and `0x55` is the keyboard's address on them. `Keyboard.tdeck` is the keyboard's
type.

**A key** is a character: `#"a"` is the letter a.

| You press | `key` is |
|---|---|
| A letter | The small letter, `#"a"` |
| A letter with a shift key | The capital, `#"A"` |
| A key with the symbol key | The sign printed on it, such as `#"1"` |
| The space bar | `#" "` |
| Enter | `#"\r"` |
| The key that deletes | `#"\b"` |

Enter and the key that deletes are characters that cannot be seen. The first program says them too,
and `smlm run` shows them as `\x0d` and `\x08`. `Char.isPrint key` tells the characters that can be
seen from the others.

**Remembering the line.** `run` calls itself with the line as it is after each key. `longer` adds a
character, up to 80, and `shorter` takes one away.

## Keys can be lost

The keyboard remembers one key. It forgets it when the program reads it, and a new key takes the place
of one that was not read.

- A key that is typed while the program does something else is the next one that `Keyboard.key` gives.
  Of two, the first is lost. So a program that sleeps for a second loses all keys of that second but the
  last.
- A key that was typed before the program started can be the first one that it gets.
- Two keys that are pressed almost together can arrive as one. No program can change that. How many keys
  get lost when somebody types fast has not been counted.
- A few pairs of keys have no character, and the program gets nothing when you press them: a space with
  a shift key held is one, the microphone's key with a shift key another. One pair gives a sign that
  cannot be seen.

## A program with other work

`Keyboard.key` does nothing but wait. A program that has something else to do looks at the keyboard now
and then instead. This one says every second how many seconds have passed since you typed:

```sml
fun count (keyboard, seconds, next) =
  if Time.reached next then
    ( Log.line (Int.toString seconds)
    ; count (keyboard, seconds + 1, Time.deadline (Time.fromSeconds 1)) )
  else
    case Keyboard.read keyboard of
      Ok (SOME _) => count (keyboard, 1, Time.deadline (Time.fromSeconds 1))
    | Ok NONE => (Process.sleep (Time.fromMilliseconds 20); count (keyboard, seconds, next))
    | Err error => Log.line (Keyboard.explain error)

fun main {keys : Keyboard.tdeck} =
  case Keyboard.start keys of
    Ok keyboard => count (keyboard, 1, Time.deadline (Time.fromSeconds 1))
  | Err error => Log.line (Keyboard.explain error)
```

The project file is the same. Leave the keyboard alone for three seconds, then type a letter:

```text
main: 1
main: 2
main: 3
main: 1
main: 2
```

- `Keyboard.start keys` gets the keyboard ready, once, and gives `keyboard`, which `Keyboard.read` takes.
- `Keyboard.read keyboard` answers at once: `Ok (SOME key)` when a key was typed since the last look, and
  `Ok NONE` when none was, or a pair of keys that has no character. Look often, every 20 thousandths of a
  second as here, since the keyboard remembers one key.
- `Err error` says that the keyboard failed, and `Keyboard.explain error` is a sentence for a person.
  This program says it and ends. One that should go on calls `Keyboard.start` again.

| `error` | What `Keyboard.explain` says |
|---|---|
| `Keyboard.NoAnswer` | the keyboard does not answer: switch the board off and on |
| `Keyboard.Bus` | the wires to the keyboard fail: switch the board off and on |
| `Keyboard.Unexpected` | the keyboard gives no whole answer: switch the board off and on |

The keyboard needs half a second or more after the board is switched on; how long exactly has not been
measured. `start` waits for it: it asks again and again for two seconds before it answers `Err`.
`Keyboard.key` begins with the same start, and after an `Err` says the sentence once and starts again a
second later, as often as it needs. The key of a look that failed is lost.
