# Playing a tune

A small speaker sounds when a pin goes high and low many times a second. The library
`tone` makes any pin with a PWM wave do that, at a pitch that you say in hertz. Nobody has
run it on a board yet. A T-Deck has a speaker of its own, which is for another library:
[Sounds from a board's own speaker](sounds.md).

**A micro:bit V2 needs no buzzer**: it has a small speaker, and `speaker = "SPEAKER"` is the line for it. All that is said
here of notes holds there, and [its page](../microbit.md#a-tune-from-the-boards-own-speaker) begins with a beep.

Take a **passive piezo** buzzer and put it between `D9` and `GND`. Read
[what to wire](#what-to-wire) first: another small black buzzer has a coil inside, and must
not go straight on a pin. Then name the library and the pin in the project file:

```toml
libraries = ["tone"]

[devices]
speaker = { at = "D9", end = "low" }
```

A tune is a list of notes. Each is a pitch and a length in thousandths of a second:

```sml
val tune = [(330, 400), (262, 400), (294, 400), (196, 800), (0, 200),
            (262, 400), (294, 400), (330, 400), (262, 800)]

fun main {speaker : Pwm.output} = Tone.melody (speaker, tune)
```

This is [`examples/tune`](../../examples/tune/tune.sml), the chime of a clock at half past.

* `Tone.melody (speaker, tune)` plays the notes in turn and returns when the last is over
  and the speaker is silent. Until then the process does nothing else, and nothing cuts the
  tune short.
* A pitch of 0 is a rest. Two notes of one pitch sound as one long note, so put a short
  rest between them: `[(262, 380), (0, 20), (262, 400)]`.
* The pin changes its wave at the end of one swing of the old one, 4 thousandths of a second
  at 262 hertz and 50 at 20 hertz. A note or a rest that is shorter than that may not be heard.
* `Tone.set (speaker, 440)` starts a pitch and returns at once. It sounds until the next
  `Tone.set` or the end of the process, so a program that is to be heard goes on or sleeps.
  `Tone.set (speaker, 0)` is silence.
* A pitch goes from 20 to 20,000 hertz. One below or above is held to these.

## A few notes from a loop

A game or a program that looks at a button goes round a loop many times a second. It can play a
few notes as it goes, and neither waits for them nor needs a process for them. The notes are then
a list of pitches, one for each turn of the loop:

```toml
libraries = ["button", "tone"]

[devices]
button = { at = "D5", pull = "up" }       # a button between D5 and GND
speaker = { at = "D9", end = "low" }      # a passive piezo buzzer between D9 and GND
```

```sml
(* Each press of a button plays three notes that rise. *)

(* A pitch in hertz for each turn of the loop.  A pitch that stands twice sounds
   twice as long. *)
val chirp = [523, 523, 659, 659, 784, 784, 784]

(* One turn.  The sound is what is still to play. *)
fun run (button, speaker, state, sound) =
  let
    val state = Button.step (state, Button.down button)
    val sound = if Button.pressed state then chirp else sound
    val rest = Tone.next (speaker, sound)
  in
    Process.sleep (Time.fromMilliseconds 30);
    run (button, speaker, state, rest)
  end

fun main {button : Pin.input, speaker : Pwm.output} =
  run (button, speaker, Button.released, [])
```

* `Tone.next (speaker, sound)` sounds the first pitch of the list, returns at once and gives back
  the rest. Hand the rest to the next turn, or the first pitch sounds on.
* Of an empty list it makes the speaker silent and gives back the empty list. So the notes end by
  themselves, and the loop calls it at each turn, also while there is nothing to play.
* The loop says how long a pitch lasts. Here a turn is 30 thousandths of a second, and in a game
  that shows its picture with `Screen.frame` it is about 33.
* Another list in the place of the rest starts at once: here a second press begins the notes
  anew.
* A pitch of 0 or less is a rest, as with `Tone.set`. One below 34 hertz has a swing that is longer
  than a turn here, so it must stand more than once to be heard.
* This loop looks at the button once in 30 thousandths of a second, and a press counts at the
  second look that finds it down. So a tap shorter than about 60 may be missed.

## A tune while the program does something else

Give the tune a process of its own. [`examples/melody`](../../examples/melody/melody.sml)
plays its tune over and over in one process, and in another each press of a button
switches a lamp, also in the middle of a note. Its project file has a table for each:

```toml
[[process]]
entry = "main"

[[process]]
entry = "music"
```

A program that writes one such table writes them all: without the first, `main` would not
start.

## What to wire

* A passive piezo buzzer goes straight between the pin and ground. An active one, which
  beeps by itself at 3.3 V, plays no tune.
* "Passive" alone does not say enough: many a passive buzzer is **magnetic**, with a coil.
  The shop's page says piezo or magnetic, and a meter that measures resistance reads some
  ohms or tens of ohms at a coil and nothing at a piezo.
* A coil, in a magnetic buzzer or a loudspeaker, draws more than a pin gives and can damage
  it. Put a small amplifier between the two.
* On a board with an RP2040 each pin of the edge can make the wave. On the nRF54L15-PDK the
  pins of `LED1` and `LED3` can, and on a micro:bit V2 the rings 0, 1 and 2. A board that has no such pin says so when it loads the
  program.
* On an RP2040, two pins that share a counter cannot have two pitches, and the board
  refuses the second one when it loads the program: `D9` and `D8` of the KB2040, for
  example.
