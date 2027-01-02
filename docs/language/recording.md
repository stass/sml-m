# Record what you say

A BBC micro:bit V2 has a microphone and a speaker of its own, so it can say what you said. Nothing is wired. A
[LilyGO T-Deck](../t-deck.md#the-microphones) has both too, and its screen and keys take the place of the LEDs and buttons
here. This program
listens for four seconds, and an ear is on the LEDs meanwhile. Then button A says it again, as often as you press it, and
button B listens anew. It is [`examples/say_again`](../../examples/say_again/say_again.sml):

```toml
# A BBC micro:bit V2 that says what you said, with nothing wired: its own microphone, its
# own speaker and its two buttons.

libraries = ["microphone", "sound", "button", "grid"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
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

```sml
(* Listens for four seconds, while an ear is on the LEDs.  Then A says it again, and B
   listens anew. *)

val length = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun listen microphone =
  let
    val () = show ear
    val said = Microphone.record (microphone, length)
  in
    show dark;
    said
  end

fun run (given as {microphone, speaker, a, b}, said) =
  if Button.down b then run (given, listen microphone)
  else
    ( if Button.down a then (show mouth; Sound.play (speaker, said); show dark)
      else Process.sleep (Time.fromMilliseconds 10)
    ; run (given, said) )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   a : Pin.input, b : Pin.input}) =
  run (given, listen (#microphone given))
```

The red light beside the microphone is on for as long as the board listens. Speak from half a meter, or hold the board
before your mouth: a loud voice is made softer by itself, and a soft one louder, within about a second.

**Tried:** this program was run beside a made-up microphone and a made-up speaker, and the board's own code has recorded and
played a sentence on a computer. No board has run it yet. A [T-Deck's program](../t-deck.md#the-microphones) has recorded a
person's voice and played it.

## A recording is a sound

`Microphone.record (microphone, 4000)` listens for 4,000 thousandths of a second and answers a `Sound.sound`. So all that
you can do with a [sound](sounds.md) you can do with what was said:

- keep it: `val hello = Microphone.record (microphone, 1000)`;
- play it with `Sound.play`, or with `Sound.start` while your program goes on;
- put something before or behind it: `Sound.row [Sound.tone (880, 100), said]`.

To send it elsewhere, take it apart: `Sound.blocks said` is the list of its blocks, each up to 124 bytes with up to 30
thousandths of a second of speech, and `Sound.ofBlocks` makes a sound of such a list again. Each block can be heard by
itself, so one that got lost on its way costs no more than its own piece. `Sound.samplesOf block` says how long one lasts, in
samples of which a second has 8,000.

It is meant to be as clear as a telephone, which has as many samples in a second.

## While a button is held

`Microphone.recordWhile` takes one thing more, a function that says whether to go on. This listens for as long as A is down,
and for five seconds at the most:

```sml
fun run (given as {microphone, speaker, a}) =
  ( if Button.down a then
      Sound.play (speaker, Microphone.recordWhile (microphone, 5000, fn () => Button.down a))
    else Process.sleep (Time.fromMilliseconds 10)
  ; run given )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker, a : Pin.input}) = run given
```

```toml
libraries = ["microphone", "sound", "button"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
a = { at = "A", pull = "up" }
```

The function is asked some thirty times a second. What was heard in the last hundredths of a second before you let go is
left out.

## Twice as long

One word in the project file makes a recording take less than half of the memory: `codec = "gsm"`, in the microphone's line.
This program listens for 20 seconds and says them again:

```toml
libraries = ["microphone", "sound"]

[devices]
microphone = { at = "MICROPHONE", codec = "gsm" }
speaker = "SPEAKER"
```

```sml
fun main {microphone : Microphone.microphone, speaker : Sound.speaker} =
  Sound.play (speaker, Microphone.record (microphone, 20000))
```

Nothing else changes, neither in the program nor in the speaker's line. GSM is what mobile phones used for many years. It is
made for voices: speech is somewhat rougher than without the word, and music or a whistle much. Write no `codec`, or
`codec = "adpcm"`, if what you record is short or no voice. The board also works harder for it, about an eighth of its time
while it listens. If the lights of the LEDs tremble meanwhile, that is why.

A sound may have recordings of both sorts in it, and each is played as it was made. A block by `gsm` is 65 bytes and lasts 40
thousandths of a second. It is not heard by itself: it says what is new behind the block before it, so keep the blocks of a
recording together and in their order. If one is missing, put a `Sound.tone (0, 40)` in its place. The voice is right again
some hundredths of a second behind it.

Nobody has heard such a recording from a board yet.

## How much fits

A second of speech takes about 4,800 bytes of the memory of the process that keeps it, or 2,200 with `codec = "gsm"`. When a program with a microphone and
a speaker starts, `smlm run` says how much that would be in all:

```text
Its memory would hold about 11 seconds of recorded speech, if nothing else were in it.
```

With `codec = "gsm"` it says about 25, and a recording of 23 fits beside what else the program needs.

- **Everything else takes of it too**: an older recording above all. In `say_again` the last one is still there while the
  new one is recorded, so each can be half as long.
- **A recording that finds no room ends the process**: it ran out of memory. Ask for fewer seconds.
- **A second process takes its share.** State how much a small one needs, as `heap_space_bytes = 2048` does for the one that
  lights the LEDs.

## When something is missing

The board listens by itself, and the library fetches what it heard. If another process keeps the processor for more than a
quarter of a second, a piece is lost. The recording is then shorter, and the library says so, as in
`the recording lacks 361 ms: the program was late`.

It is the same with playing. If the speaker has nothing to play in the middle of a sound, there is a gap, and `Sound.play`
says how many there were, as in `the sound had gaps: 2, the program was late`. If you see no such line, nothing was missing. `Sound.start` does not
wait for the end of its sound and says nothing.

**What it stands on:** `Samples.record`, `Samples.take` and `Samples.sendRecorded`, which a program can also use
[without the libraries](every-device.md#a-microphone).
