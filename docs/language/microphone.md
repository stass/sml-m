# How loud it is

Some boards have a microphone of their own. This program says how loud it is around the board, twice a second:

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
missed: the next call answers it. There is nothing to wire.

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

## When it listens

- The microphone is off until your program first asks. Then it stays on.
- `Microphone.rest microphone` turns it off. The next call of another function turns it on again.
- When the process ends it is off too, and nothing that it heard is left for the next one.
- This library answers how loud it is, and nothing else: no sound that was heard comes to your program.

**What it stands on:** a `Samples.input`, which a program can also use [without the library](every-device.md#a-microphone).
