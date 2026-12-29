# Reading a keyboard

The LilyGO T-Deck has a small keyboard. The library `keyboard` tells a program which key was typed.

**This board can run this:** the [T-Deck and the T-Deck Plus](../t-deck.md), with their own keyboard.
There is nothing to wire. The two programs below have not run on a board yet. A program that asked the
keyboard in the same way has, on a T-Deck Plus: at an easy pace each key came once.

## A first program

This says each key that you type:

```sml
fun run keyboard =
  case Keyboard.read keyboard of
    Ok (SOME key) => (Log.line (String.str key); run keyboard)
  | Ok NONE => (Process.sleep (Time.fromMilliseconds 20); run keyboard)
  | Err error => Log.line (Keyboard.explain error)

fun main ({keys : I2c.device}, _) =
  case Keyboard.start keys of
    Ok keyboard => run keyboard
  | Err error => Log.line (Keyboard.explain error)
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

`Keyboard.start` gets the keyboard ready. `Keyboard.read` answers at once: `SOME key` when a key was
typed, and `NONE` when none was. After `NONE` the program sleeps for 20 thousandths of a second and
asks again. If the keyboard does not answer, `smlm run` shows a sentence that says what to do.

## A whole line

This collects the keys and says the line when you press Enter. The key that deletes takes the last
character away:

```sml
(* Says each line that is typed on the T-Deck's keyboard, once Enter is pressed. *)

(* Eighty characters are kept, and the keys behind them do nothing. *)
fun longer (line, key) =
  if String.size line < 80 andalso Char.isPrint key then line ^ String.str key else line

fun shorter line = String.substring (line, 0, Int.max (String.size line - 1, 0))

fun run (keyboard, line) =
  case Keyboard.read keyboard of
    Ok NONE => (Process.sleep (Time.fromMilliseconds 20); run (keyboard, line))
  | Ok (SOME #"\r") => (Log.line line; run (keyboard, ""))
  | Ok (SOME #"\b") => run (keyboard, shorter line)
  | Ok (SOME key) => run (keyboard, longer (line, key))
  | Err error => Log.line (Keyboard.explain error)

fun main ({keys : I2c.device}, _) =
  case Keyboard.start keys of
    Ok keyboard => (Log.line "type something, then press Enter"; run (keyboard, ""))
  | Err error => Log.line (Keyboard.explain error)
```

The project file is the same. This is [`examples/keyboard`](../../examples/keyboard/keyboard.sml). Type
`hello there` and press Enter. The computer shows:

```text
main: type something, then press Enter
main: hello there
```

## What each part does

**The project file.** `libraries = ["keyboard"]` brings the library in. `INTERNAL` is the pair of wires
inside the T-Deck, and `0x55` is the keyboard's address on them.

**A key** is a character: `#"a"` is the letter a, and `String.str key` makes a text of it.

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

- Ask often, every 20 thousandths of a second as here. A program that sleeps for a second loses all
  keys of that second but the last.
- Two keys that are pressed almost together can arrive as one. No program can change that. How many keys
  get lost when somebody types fast has not been counted.
- A space that is typed while a shift key is held does not arrive, and a few other pairs of keys give
  nothing or a sign that cannot be seen.
- A key that was typed before the program started can be the first one that it reads.

## When something fails

`start` and `read` answer `Ok` or `Err error`, and `Keyboard.explain error` is a sentence for a person:

| `error` | What `Keyboard.explain` says |
|---|---|
| `Keyboard.NoAnswer` | the keyboard does not answer: switch the board off and on |
| `Keyboard.Bus` | the wires to the keyboard fail: switch the board off and on |
| `Keyboard.Unexpected` | the keyboard gives no whole answer: switch the board off and on |

The keyboard needs half a second or more after the board is switched on; how long exactly has not been
measured. `start` waits for it: it asks again and again for two seconds before it answers `Err`.

These programs end when the keyboard fails. A program that should go on calls `Keyboard.start` again.
