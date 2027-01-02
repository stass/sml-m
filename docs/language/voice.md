# Your voice on the other board

Two BBC micro:bits V2 can send each other what you say, with no wire and no phone. Hold button A, speak, and let go: some
seconds later the other one says it. Load this program onto both:

```toml
libraries = ["voice", "microphone", "sound", "button"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
voice = "RADIO"
a = { at = "A", pull = "up" }
```

```sml
val longest = 4000  (* thousandths of a second *)

fun run (given as {microphone, speaker, voice, a}) =
  ( if Button.down a then
      Voice.send (voice, Microphone.recordWhile (microphone, longest, fn () => Button.down a))
    else
      case Voice.heard (voice, longest) of
        SOME said => Sound.play (speaker, said)
      | NONE => Process.sleep (Time.fromMilliseconds 10)
  ; run given )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   voice : Voice.radio, a : Pin.input}) = run given
```

**Tried:** this page's programs were run beside a made-up radio. On a micro:bit V2
a person heard their own voice come back from another board, quiet and noisy.

## With a button to hear it again

[`examples/voice_messages`](../../examples/voice_messages/voice_messages.sml) is the same with two things more. Button B says the
last message again, for as long as you hold it, and the LEDs show what the board is doing: an ear while it listens to you,
waves while it sends, and a mouth while it says something.

```toml
# A voice messenger for two or more BBC micro:bits V2, with nothing wired: the same files for
# each of them.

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

```sml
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

**Speak once you see the ear.** The program does one thing at a time, and while a message of another board is coming in, up to
four seconds, it looks at no button. After four seconds of your own it sends what it has, and the waves take the place of the
ear: what you say then is lost. While the ear, the waves or the mouth is there, it hears no other board, and what one
says in that time may be lost.

`run` keeps the last message in `last`: every turn hands it on to the next, and only a
new one takes its place. What you said yourself is not kept.

[Send your voice from one micro:bit to another](../tutorials/voice-messages-on-a-microbit.md) makes this program from a clap on,
in five steps that run in the page.

## Between a micro:bit and a T-Deck

A [LilyGO T-Deck](../t-deck.md#the-microphones) has the same parts, and
[`examples/voice_messages_tdeck`](../../examples/voice_messages_tdeck/voice_messages_tdeck.sml) is the messenger for it. Hold
the trackball down and speak; any key says the last message again. The T-Deck has no light that shows when its microphone is on,
so its screen says `Listening` for as long as it is, and then `Sending`. It says `Playing` while a voice comes out of it.

Its messages have the same form and the same length as the micro:bit's, and both programs are in group 0. So a micro:bit
with `voice_messages` and a T-Deck with `voice_messages_tdeck` hear each other, and a third board hears both.

## Two functions

`Voice.send` sends the recordings of a sound to every board that listens. What you said goes out in pieces of 30
thousandths of a second, all of them twice, which takes about two thirds of the time that you spoke. It returns when the last
piece is on its way.

`Voice.heard` answers `NONE` at once while nobody speaks to you. Once somebody does, it waits until it has all of it, and
answers it as a sound: play it, keep it to say it again, or send it on. The number is the longest message that you have
room for, in thousandths of a second. It is also the longest time that the call takes. What is longer is cut off, and each pause between two
recordings counts as a piece.

Nobody answers that a voice has arrived. A piece that was lost both times is a short silence, and a message of which more
than a quarter was lost is not heard at all. A board that records, sends or plays hears nobody meanwhile. If two speak at
once, one of them is heard at the most.

## How long

A message has at most 255 pieces, which are 7.7 seconds. With `codec = "gsm"` in the microphone's line they are 10.2
seconds ([Record what you say](recording.md)). The other board needs no such line.

The message is in the memory of your program while it is recorded, and on the other board while it comes. A second of it takes
about 5 KB, and 5.5 KB while it comes, so a program on the micro:bit has room for two messages of four seconds: the one that
it keeps and the one that comes.

## Who else hears it

Everybody nearby can hear what you say, keep it, and send you a voice of their own, which your program then plays. Give your
boards a group of their own in both project files, so that a neighbor's program does not meet yours:

```toml
voice = { at = "RADIO", group = 7 }
```

**A group is a house number and no lock.** Say nothing that a stranger must not hear.

A program can send texts and numbers too ([Messages from board to board](radio.md)). It then has two lines for the radio,
`radio = "RADIO"` and `voice = "RADIO"`. A text waits while a voice is being sent.

## Which boards

Every board that [sends messages](radio.md#which-boards) sends and hears voices: the micro:bit V2, the nRF52840 Dongle, the
nRF54L15-PDK and the LilyGO T-Deck. What a board can say aloud or record is another question, and its own page answers it.

## A parrot

With one micro:bit you need somebody who answers. An nRF52840 Dongle can: it has no microphone and no speaker, but it can hear a
voice and say it again two seconds later. It waits for so long because the other board says everything twice and hears nobody
until it is done.

```toml
libraries = ["voice"]

[devices]
voice = "RADIO"
```

```sml
fun main {voice : Voice.radio} =
  ( case Voice.heard (voice, 7700) of
      SOME said => (Process.sleep (Time.fromSeconds 2); Voice.send (voice, said))
    | NONE => Process.sleep (Time.fromMilliseconds 10)
  ; main {voice = voice} )
```
