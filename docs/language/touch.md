# A touch on the micro:bit

The gold logo of a BBC micro:bit V2 feels a finger. This program turns a lamp on with one touch and off with the next:

```toml
libraries = ["button"]

[devices]
logo = "LOGO"
lamp = "P0"
```

```sml
fun run (logo, lamp, finger, lit) =
  let
    val finger = Button.step (finger, Touch.down logo)
    val lit = if Button.pressed finger then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (logo, lamp, finger, lit)
  end

fun main {logo : Touch.pad, lamp : Pin.output} = run (logo, lamp, Button.released, false)
```

`Touch.down logo` is `true` while a finger is there. The library [`button`](buttons.md) tells from it when a touch begins, as
it does for a button. The lamp is an LED with its resistor between ring 0 and `GND`; the logo needs no wire.

**Tried:** the programs of this page were run beside a made-up finger. No board has run them yet.

## The rings feel a finger too

`"TOUCH0"`, `"TOUCH1"` and `"TOUCH2"` are the rings 0, 1 and 2. Here a program waits until ring 1 changes, and uses no time
until then:

```toml
[devices]
ring = "TOUCH1"
```

```sml
datatype message = Changed

fun run (ring, inbox) =
  ( case Process.receive inbox of Changed => ()
  ; Log.line (if Touch.down ring then "touched" else "let go")
  ; run (ring, inbox) )

fun main ({ring : Touch.pad}, inbox) : unit =
  ( Process.watch (ring, inbox, Changed)
  ; run (ring, inbox) )
```

It says `let go` once at the start, since the first message comes at once.

- **One ring is one thing at a time.** `"TOUCH1"` and `"P1"` are the same gold: a program has a finger there, or a light, a knob,
  a wave or a wire, and `smlm run` refuses both. The other rings stay free for anything.
- **Hold `GND` with the other hand** if a ring does not feel you, above all on a battery.
- **A wire or a fruit** clipped to a ring carries the finger further. The board learns what hangs there, and that takes
  minutes while the program runs, so clip it on before the program starts.

## What the board learns

Each pad takes a moment to become high when the board lets go of it, and longer with a finger on it. The board looks about 110
times a second, and learns how long the pad takes alone. So:

- Take your finger away as the program starts. One that is there from the beginning is felt once it has gone and come again.
- A finger that stays is taken for a part of the pad in the end, and `Touch.down` is `false` again. That takes from two minutes
  to half an hour: the longer, the more of the finger is on it.
- A touch is known within about 30 thousandths of a second.
