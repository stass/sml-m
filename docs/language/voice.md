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

**Tried:** this page's programs were run beside a made-up radio. Nobody has heard a voice from another board yet.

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

## A parrot

With one micro:bit you need somebody who answers. An nRF52840 Dongle can: it has no microphone and no speaker, but it can hear a
voice and say it again a second later.

```toml
libraries = ["voice"]

[devices]
voice = "RADIO"
```

```sml
fun main {voice : Voice.radio} =
  ( case Voice.heard (voice, 7700) of
      SOME said => (Process.sleep (Time.fromSeconds 1); Voice.send (voice, said))
    | NONE => Process.sleep (Time.fromMilliseconds 10)
  ; main {voice = voice} )
```
