# Sounds from a board's own speaker

The LilyGO T-Deck and the micro:bit V2 have a small loudspeaker of their own. This plays one note on it, for half a second:

```toml
libraries = ["sound"]

[devices]
speaker = "SPEAKER"
```

```sml
fun main {speaker : Sound.speaker} = Sound.play (speaker, Sound.tone (440, 500))
```

`Sound.tone (440, 500)` is a sound: a pitch of 440 hertz, for 500 thousandths of a second. `Sound.play` plays it and
returns when it is over.

**It needs a board with a speaker of its own,** the [T-Deck](../t-deck.md) or the
[micro:bit V2](../microbit.md#sweeps-and-alarms-from-the-same-speaker). There is nothing to wire, and the line is the same on both.
For a buzzer that you put on a pin, on any board, there is another library, `tone`: [Playing a tune](tones.md).

**Tried:** the piano below and the sounds of the game `wall` were heard on a T-Deck. The other programs of this page were run beside a made-up speaker. On a micro:bit V2 a chime of nine notes and a spoken sentence were heard, by programs that are not on this page.

## Three ways to make a sound

| You write | You hear |
|---|---|
| `Sound.tone (880, 40)` | A short beep: a pitch in hertz, and a length in thousandths of a second |
| `Sound.sweep (600, 150, 200)` | A fall from 600 hertz to 150, in 200 thousandths of a second |
| `Sound.row [Sound.tone (523, 100), Sound.tone (659, 100)]` | One sound after another, with no gap |

- A pitch goes from 20 to 4,000 hertz. One below or above is held to these.
- `Sound.tone (0, 50)` is a rest. Two tones of one pitch in a row sound nearly as one, so put a short rest between them.
- A `row` is a sound too, so it can stand in another `row`.
- A sound is a value. Give it a name at the top of your program, and play it as often as you like.

## Two ways to play it, and one to stop it

| You write | It returns |
|---|---|
| `Sound.play (speaker, sound)` | When the sound is over |
| `Sound.start (speaker, sound)` | At once, and the sound goes on by itself |
| `Sound.stop speaker` | At once, and the speaker falls silent |

- **The speaker plays one sound at a time, and the newest wins.** `play` and `start` cut off what still sounds.
- `Sound.start` is for a game or another loop that must not stand still, as in
  [`examples/wall`](games.md#a-game-in-color-on-the-t-deck). It hands the sound to the speaker, which has
  room for a quarter of a second. With a longer sound it waits until the last part of it has found room.
- A sound that was started is still played to its end when your program ends. To have it cut off there, write
  `speaker = { at = "SPEAKER", end = "cut" }`.

## The keys as a piano

This is [`examples/piano`](../../examples/piano/piano.sml). Each key of the T-Deck starts a note, and the space bar an
alarm that goes up and down. A key that has no note makes it silent.

```toml
libraries = ["keyboard", "sound"]

[devices]
keys = { at = "INTERNAL", address = 0x55 }
speaker = "SPEAKER"
```

```sml
(* The T-Deck's keys are a piano.  A to K are its white keys from one C to the next, and W,
   E, T, Y and U the black ones between them.  The space bar is an alarm. *)

(* A pitch in hertz, for a fifth of a second. *)
fun note pitch = SOME (Sound.tone (pitch, 200))

val alarm = Sound.row [Sound.sweep (500, 1500, 120), Sound.sweep (1500, 500, 120)]

(* The sound of a key, or NONE for a key that has no note. *)
fun soundOf key =
  case key of
    #"a" => note 262 | #"w" => note 277 | #"s" => note 294 | #"e" => note 311
  | #"d" => note 330 | #"f" => note 349 | #"t" => note 370 | #"g" => note 392
  | #"y" => note 415 | #"h" => note 440 | #"u" => note 466 | #"j" => note 494
  | #"k" => note 523
  | #" " => SOME alarm
  | _ => NONE

(* Each key stops the sound before it. *)
fun run (keys, speaker) =
  ( case soundOf (Keyboard.key keys) of
      SOME sound => Sound.start (speaker, sound)
    | NONE => Sound.stop speaker
  ; run (keys, speaker) )

fun main {keys : Keyboard.tdeck, speaker : Sound.speaker} = run (keys, speaker)
```

`Keyboard.key` waits for the next key: [Reading a keyboard](keyboard.md).

## A sound that goes on beside your program

A siren that does not end needs somebody who starts it again. Give it a process of its own, and the rest of the
program goes on beside it:

```toml
libraries = ["sound"]

[devices]
speaker = "SPEAKER"

[[process]]
entry = "main"

[[process]]
entry = "siren"
```

```sml
val alarm = Sound.row [Sound.sweep (500, 1500, 400), Sound.sweep (1500, 500, 400)]

fun siren {speaker : Sound.speaker} =
  ( Sound.play (speaker, alarm)
  ; siren {speaker = speaker} )

fun count n =
  ( Log.line (Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (n + 1) )

fun main () = count 1
```

It says `1`, `2`, `3` and so on, one in a second, while the siren sounds. A program that writes one `[[process]]` table
writes them all. [Waiting for messages](waiting.md) tells how two processes talk, as when one is to tell the other which
sound to play.

## What it cannot do

- **No recordings.** A voice or a tune from a file is not in this release.
- **No two sounds at once,** and no word for how loud a sound is. The library keeps every sound well below the loudest
  that the T-Deck's amplifier can make.
- **Other processes that compute for long** can leave a gap in a sound that is longer than a quarter of a second, when the
  one that plays gets its turn too late.
