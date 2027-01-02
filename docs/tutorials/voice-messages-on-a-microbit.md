# Send your voice from one micro:bit to another

Hold a button, speak, and let go: some seconds later the micro:bit in the next room says it. The BBC micro:bit V2 has all
that this needs on the board: a microphone, a speaker, two buttons, 25 red LEDs and a radio. You wire nothing, and no
phone takes part.

![Button A is held, and an ear is on the LEDs while the board listens](pictures/voice-messages-on-a-microbit-4.svg)

You make it in five steps. Each step is a whole program, and grows out of the ones before it. On the website all of them
run in this page, on a drawn board, so you need no micro:bit to begin. Nothing runs and nothing is heard until you press
Run.

**The drawn board does not listen to you.** This page never uses your computer's microphone. In its place a made-up voice
speaks whenever the drawn board records, and is meant to say "hello? hello". The button "Clap your hands" below the board
claps. What the board's speaker plays comes out of your computer, so turn its sound on.

You can program already, in Python or the like. You need not know SML/M, the language of these programs, nor anything of
such boards. What is new is explained where it comes. [SML/M for programmers](../language/for-programmers.md) has the larger
differences, and [Snake on a micro:bit](snake-on-a-microbit.md) goes more slowly.

## 1. A clap

![A heart is on the LEDs, and the microphone listens](pictures/voice-messages-on-a-microbit-1.svg)

A clap puts a heart on the LEDs, and the next clap takes it away. Press Run, and then "Clap your hands".

A program has two files. The first one, the project file, says what the program uses of the board:

```toml voice.toml
libraries = ["microphone", "grid"]

[devices]
microphone = "MICROPHONE"
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

The names in capitals are the board's, and those before the `=` are what this program calls them. The ten lines with `ROW` and
`COL` are the 25 LEDs, which have one pin for each row and one for each column. Each `[[process]]` is a part of the program
that runs by itself beside the others. `main` is yours. `Grid.scan` comes with the library `grid`: it lights the LEDs row by row,
too fast to see, and is called `screen` here. You only send it pictures.

The other file is the program:

```sml voice.sml
val heart = Grid.picture ["01010", "11111", "11111", "01110", "00100"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

val loud = 80  (* decibels *)

fun show picture = ignore (Grid.show (Services.screen, picture))

fun run (microphone, lit) =
  ( show (if lit then heart else dark)
  ; Process.sleep (Time.fromMilliseconds 300)
  ; Microphone.waitFor (microphone, loud)
  ; run (microphone, not lit) )

fun main {microphone : Microphone.microphone} = run (microphone, false)
```

- It begins at `main`, which is handed the microphone. `fun` is Python's `def`, and what stands behind the `=` is done.
- A picture is five texts, one for each row: `1` is a lit LED and `0` a dark one. `show` sends it to `screen`, the
  process of the project file: `Services.screen` is its address. `ignore` drops what `Grid.show` answers, since here there is
  nothing to do about it.
- **`Microphone.waitFor` waits for something loud.** Somebody who speaks beside the board is at about 60 decibels, and a clap is
  above 80.
- `(a; b; c)` does one thing after the other. The last thing that `run` does is to call itself, with `lit` turned around.
  That is the loop. No variable changes: each turn has a `lit` of its own.
- The pause is for the echo. A clap comes back from the walls, and would count twice.

**Try it:** set `loud` to 90 and press Run. The drawn clap is not that loud, and nothing happens any more.

## 2. It says what you said

![A mouth is on the LEDs, and the speaker plays](pictures/voice-messages-on-a-microbit-2.svg)

Hold button A for two or three seconds, and let go. An ear is on the LEDs while the board listens, and a mouth while it says
what it heard. Press the button with the pointer or a finger, or click it once and hold the key A.

The project file has two more devices, the speaker and the button. `pull = "up"` is how the button is joined to the chip:

```toml voice.toml
libraries = ["microphone", "sound", "button", "grid"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
a = { at = "A", pull = "up" }
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml voice.sml
val longest = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun listen (microphone, a) =
  let
    val () = show ear
    val said = Microphone.recordWhile (microphone, longest, fn () => Button.down a)
  in
    show dark;
    said
  end

fun say (speaker, message) = (show mouth; Sound.play (speaker, message); show dark)

fun run (given as {microphone, speaker, a}) =
  ( if Button.down a then say (speaker, listen (microphone, a))
    else Process.sleep (Time.fromMilliseconds 10)
  ; run given )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   a : Pin.input}) = run given
```

- **`Microphone.recordWhile` records** for as long as the function that you hand it says so, and `longest` at the most.
  `fn () => Button.down a` is such a function without a name, as `lambda: ...` in Python. It answers whether A is still down.
- `let ... in ... end` names things between `let` and `in`, and uses them behind it. The last one, `said`, is what `listen`
  gives back: a sound.
- `Sound.play` plays a sound, and returns when it is over.
- `{microphone, speaker, a}` takes the three devices out of what `main` was handed, and `given as` keeps the whole of it
  under a name too.

A second of speech takes about 5 KB of the board's memory, which is why `longest` is 4 seconds and not a minute.

**Try it:** let the board say it twice, with a second `Sound.play (speaker, message);` in `say`.

## 3. A text arrives

![The heart of the other board is on the LEDs](pictures/voice-messages-on-a-microbit-3.svg)

Now the radio, at first with a text, which is short. Press A: your board sends the word `heart`, and every micro:bit nearby
with this program shows a heart for a second.

**The other board in this page is a parrot.** It is the small one at the upper right corner. It hears what your board sends, and
half a second later sends the same back. So the heart that you see is an answer.

```toml voice.toml
libraries = ["radio", "button", "grid"]

[devices]
radio = "RADIO"
a = { at = "A", pull = "up" }
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml voice.sml
val heart = Grid.picture ["01010", "11111", "11111", "01110", "00100"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun run (radio, a, button) =
  let val button = Button.step (button, Button.down a) in
    if Button.pressed button then Radio.send (radio, "heart") else ();
    case Radio.heard radio of
      SOME (Radio.Text "heart") =>
        (show heart; Process.sleep (Time.fromSeconds 1); show dark)
    | _ => Process.sleep (Time.fromMilliseconds 10);
    run (radio, a, button)
  end

fun main {radio : Radio.radio, a : Pin.input} = run (radio, a, Button.released)
```

- `Radio.send` sends a text to everybody who listens. Nobody has to be joined to anybody first, and nobody says that the
  text has arrived.
- **`Radio.heard` never waits.** It gives the oldest message that came, wrapped in `SOME`, or `NONE` where Python has `None`.
  `Radio.Text` says that the message is a text and no number. So the program can look at the button in the same loop.
- `case` has a line for each thing that there can be, as Python's `match`. The `_` stands for all the rest: nothing came, or
  some other text.
- `Button.step` looks at the button, and `Button.pressed` is true once for each press, however long it lasts.

**Try it:** send `"hart"`. The parrot sends that back too, and no heart comes, since the program waits for another word.

## 4. A voice arrives

![Button A is held, and an ear is on the LEDs while the board listens](pictures/voice-messages-on-a-microbit-4.svg)

This is the second step and the third in one: what was recorded goes to the other board, and what comes from there is said.
Hold A for two or three seconds, let go, and wait. The parrot hears the voice and says it again.

```toml voice.toml
libraries = ["voice", "microphone", "sound", "button", "grid"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
voice = "RADIO"
a = { at = "A", pull = "up" }
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml voice.sml
val longest = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun listen (microphone, a) =
  let
    val () = show ear
    val said = Microphone.recordWhile (microphone, longest, fn () => Button.down a)
  in
    show dark;
    said
  end

fun say (speaker, message) = (show mouth; Sound.play (speaker, message); show dark)

fun run (given as {microphone, speaker, voice, a}) =
  ( if Button.down a then Voice.send (voice, listen (microphone, a))
    else
      case Voice.heard (voice, longest) of
        SOME message => say (speaker, message)
      | NONE => Process.sleep (Time.fromMilliseconds 10)
  ; run given )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   voice : Voice.radio, a : Pin.input}) = run given
```

- **`Voice.send` cuts the sound into small pieces** and sends each of them twice, since now and then one is lost. It returns
  when the last one is on its way.
- **`Voice.heard` puts them together again.** It answers `NONE` at once while nobody speaks to you. Once somebody does, it
  waits for the rest, and gives you a sound: `SOME message`. If too much of it was lost, it gives `NONE` after all. What is
  longer than `longest` is cut off.

**Why does it take so long?** The other board speaks only once it has the whole message, and sending all of it twice takes
about two thirds of the time that you spoke. So behind three seconds of speech you wait up to two, or one when no piece was
lost the first time. In this page you wait for the parrot as well: it listens to the end, rests for half a second,
and sends it all back.

**Try it:** let the board say what it sends, too. Behind `then` write
`let val said = listen (microphone, a) in say (speaker, said); Voice.send (voice, said) end`.

## 5. The whole messenger, for two boards

![Waves are on the LEDs while the board sends](pictures/voice-messages-on-a-microbit-5.svg)

Two things are still missing. You cannot see when the board is sending, and a message that you did not catch is gone. So waves
are on the LEDs while it sends, and button B says the last message again. Until one has come, B is a short tone.

```toml voice.toml
libraries = ["voice", "microphone", "sound", "button", "grid"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
voice = "RADIO"
a = { at = "A", pull = "up" }
b = { at = "B", pull = "up" }
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml voice.sml
(* Hold A, speak, and let go: the other micro:bits nearby that run this program say it.  B
   says the last one that came again.  The LEDs show an ear while the board listens to you,
   waves while it sends, and a mouth while it speaks. *)

val longest = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val waves = Grid.picture ["11100", "00010", "11001", "00101", "10101"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun send (microphone, voice, a) =
  let
    val () = show ear
    val said = Microphone.recordWhile (microphone, longest, fn () => Button.down a)
  in
    show waves;
    Voice.send (voice, said);
    show dark
  end

fun say (speaker, message) = (show mouth; Sound.play (speaker, message); show dark)

fun run (given as {microphone, speaker, voice, a, b}, last) =
  if Button.down a then (send (microphone, voice, a); run (given, last))
  else if Button.down b then (say (speaker, last); run (given, last))
  else
    case Voice.heard (voice, longest) of
      SOME message => (say (speaker, message); run (given, message))
    | NONE => (Process.sleep (Time.fromMilliseconds 10); run (given, last))

(* Until a message has come, B is a short tone. *)
fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   voice : Voice.radio, a : Pin.input, b : Pin.input}) =
  run (given, Sound.tone (880, 200))
```

- **The last message is an argument of `run`.** Each turn hands `last` on to the next one, and only a new message takes its
  place.
- `Sound.tone (880, 200)` is a tone of 880 hertz, a fifth of a second long. It is a sound like any other, so it can be the
  first `last`.

**Speak once you see the ear.** The program does one thing at a time. While the ear, the waves or the mouth is there it hears no
other board, and while a message comes in it looks at no button.

### On real boards

You need two BBC micro:bits V2. The older V1 has neither a microphone nor a speaker. Put the two files of this step on
both of them: [the page of the micro:bit](../microbit.md) says how. They are in the download too, as
[`examples/voice_messages`](../../examples/voice_messages/voice_messages.sml). Each board then hears the other one. There is no
parrot, so you hear nothing of what you send yourself.

**Anybody nearby hears it.** There is no key and no password. Whoever has such a board within range can hear what you say, can
keep it, and can send you a voice of their own, which your program then plays. In a room with several pairs give each
pair a number of its own, in both project files:

```toml
voice = { at = "RADIO", group = 7 }
```

That keeps neighbors from disturbing each other. It keeps nobody from listening, so say nothing that a stranger must not hear.

**Tried:** every program of this page ran on the drawn board, where a check plays each step. On a real
micro:bit a person heard their own voice come back from another board, quiet and noisy. Nobody has listened to the
made-up voice. [What was tried](../tried.md) says what has been
seen on a real micro:bit.

## Where to go next

- [Your voice on the other board](../language/voice.md): how long a message may be, and what happens when a piece is lost.
- [Messages from board to board](../language/radio.md): numbers with a name, for a class of boards that measure something.
- [Record what you say](../language/recording.md): how to say more in the same memory.
- [Snake on a micro:bit](snake-on-a-microbit.md): a game on the same 25 LEDs.
