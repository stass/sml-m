# How loud it is

A BBC micro:bit V2 has a microphone of its own, and so has a [LilyGO T-Deck](../t-deck.md#the-microphones). This program says how loud it is around the board, twice a second:

```toml
libraries = ["microphone"]

[devices]
microphone = "MICROPHONE"
```

```sml
fun say microphone =
  ( Log.line (Int.toString (Microphone.loudness microphone) ^ " decibels")
  ; Process.sleep (Time.fromMilliseconds 500)
  ; say microphone )

fun main {microphone : Microphone.microphone} = say microphone
```

`Microphone.loudness microphone` is the loudest moment since you last asked, in decibels. So a clap between two calls is not
missed: the next call answers it. There is nothing to wire. On the micro:bit a red light beside the microphone is on while the board listens. The T-Deck has
no such light: if others are in the room, have your program say on the screen that it listens.

| About | It is |
|---|---|
| 60 | A person who speaks beside the board |
| above 80 | A clap |

The figure is good to a few decibels, and no measuring instrument. In a quiet room it stops falling somewhere, where the
board hears itself.

**Tried:** the programs of this page were run beside a made-up microphone. No board has run them yet.

## Wait for something loud

`Microphone.waitFor (microphone, 80)` returns once it was louder than 80 decibels. It first waits for a moment that is not
louder, so one long noise counts once. If your room is never that quiet, it waits for good: ask for more decibels than
`Microphone.loudness` says in a quiet moment.

An echo can come back behind a moment of quiet, and it is then a second noise. If your program should answer one clap once,
let it sleep for some 300 thousandths of a second before it waits again.

`waitFor` and `loudness` listen to the same microphone: a `loudness` behind a `waitFor` says what came after the noise, and
not how loud the noise was.

## A lamp that a clap turns on

Join an LED to ring 0 of the micro:bit, through a resistor of 220 ohms or more, and its short leg to `GND`. A clap turns it
on, and the next one off. This is [`examples/clap`](../../examples/clap/clap.sml):

```toml
# A lamp on a BBC micro:bit V2 that a clap turns on, and the next clap off: an LED with its
# resistor between ring 0 and GND, and the board's own microphone.

libraries = ["microphone"]

[devices]
microphone = "MICROPHONE"
lamp = "P0"
```

```sml
(* A lamp that a clap turns on, and the next clap off. *)

val loud = 80  (* decibels: somebody who speaks beside the board stays below *)
val echo = Time.fromMilliseconds 300

fun run (microphone, lamp, lit) =
  ( Pin.set (lamp, lit)
  ; Process.sleep echo
  ; Microphone.waitFor (microphone, loud)
  ; run (microphone, lamp, not lit) )

fun main {microphone : Microphone.microphone, lamp : Pin.output} =
  run (microphone, lamp, false)
```

- **It does not hear you?** Clap closer, or write a smaller number than 80.
- **It turns on when nobody clapped?** Something is louder than 80 decibels: a door, or a knock on the table that the board
  lies on. Write a greater number.

## When it listens

- The microphone is off until your program first asks. Then it stays on until your program rests it or ends.
- On the micro:bit its light stays on as long. The light and the microphone have one supply, so no program listens in the dark.
- **On a T-Deck nothing shows it.** One call of `Microphone.loudness` is enough to have it on from then on. So leave the word on
  the screen until `Microphone.rest`.
- `Microphone.rest microphone` turns it off. The next call of another function turns it on again.
- When the process ends the microphone is off too, and nothing that it heard is left for the next one.
- What was heard comes to your program only where it asks for it: [Record what you say](recording.md).

**What it stands on:** a `Samples.input`, which a program can also use [without the library](every-device.md#a-microphone).
