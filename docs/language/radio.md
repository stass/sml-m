# Messages from board to board

Two boards with Bluetooth, or a whole class of them, can send each other texts and numbers with no wire and no phone. This
program says "hello" some two seconds apart, and shows on the computer what the other boards say. Load it onto two boards:

```toml
libraries = ["radio"]

[devices]
radio = "RADIO"
```

```sml
fun listen (radio, 0) = ()
  | listen (radio, left) =
      ( case Radio.heard radio of
          SOME (Radio.Text text) => Log.line text
        | _ => ()
      ; Process.sleep (Time.fromMilliseconds 10)
      ; listen (radio, left - 1) )

fun run radio =
  ( Radio.send (radio, "hello")
  ; listen (radio, 200)
  ; run radio )

fun main {radio : Radio.radio} = run radio
```

`Radio.send` sends to everybody who listens, and `Radio.heard` answers the oldest message that came and that you have not
seen yet, or `NONE`. It never waits, so a program looks often and does other things in between.

**Tried:** the programs of this page were run beside a made-up radio. What they stand on, the messages themselves, was
sent between a micro:bit V2 and an nRF52840 Dongle. No board has run the programs yet.

## A heart on the other board

Load [`examples/hearts`](../../examples/hearts/hearts.sml) onto two micro:bits. Press A on one, and a heart appears for a second
on the other. Its project file has the lines of the LEDs, and these:

```toml
libraries = ["grid", "radio", "button"]

[devices]
radio = "RADIO"
a = { at = "A", pull = "up" }
```

A board with one LED takes part with this program. On the nRF52840 Dongle the button is the white one, and the green light
is on while its pin is low:

```toml
libraries = ["radio", "button"]

[devices]
radio = "RADIO"
button = { at = "SW1", pull = "up" }
lamp = { at = "LD1", end = "high" }
```

```sml
fun light (lamp, isOn) = Pin.set (lamp, not isOn)

fun run (radio, button, lamp, finger) =
  let val finger = Button.step (finger, Button.down button) in
    if Button.pressed finger then Radio.send (radio, "heart") else ();
    case Radio.heard radio of
      SOME (Radio.Text "heart") =>
        (light (lamp, true); Process.sleep (Time.fromSeconds 1); light (lamp, false))
    | _ => Process.sleep (Time.fromMilliseconds 10);
    run (radio, button, lamp, finger)
  end

fun main {radio : Radio.radio, button : Pin.input, lamp : Pin.output} =
  (light (lamp, false); run (radio, button, lamp, Button.released))
```

## What can be said

| You write | The others get |
|---|---|
| `Radio.send (radio, "hello")` | `SOME (Radio.Text "hello")` |
| `Radio.sendNumber (radio, 42)` | `SOME (Radio.Number 42)` |
| `Radio.sendNamed (radio, "light", 42)` | `SOME (Radio.Named ("light", 42))` |

A text has room for 124 letters, or fewer with accents, and a name for 32. What is longer is cut off at its end.

Nobody answers that a message has arrived. Instead each one is said six times within a fifth of a second, and you hear it
once. Where you have to know, let the other program send something back.

Two messages can be on their way at a time. A third `Radio.send` waits until the first has gone out, so a program that sends
without a pause sends five a second. On the other side eight messages wait for you. If your program sleeps through more than
that, some of them are lost.

## Your own group

In one room there may be others who do the same. Give your boards a number of their own, from 0 to 255, in the project file
of each:

```toml
radio = { at = "RADIO", group = 7 }
```

A board hears only its own group. Without a number it is in group 0.

**A group is a house number and no lock.** Anybody nearby can hear what your boards say, and can send a message that looks
like theirs, or send one of theirs again. So send no secret, and let no message open a door.

## Wait for a message and for other things

A program that waits for several things has the radio tell it, as a button does. This one lights an LED for as long as the
last message was "on", and every second sends how often that changed:

```toml
libraries = ["radio"]

[devices]
radio = { at = "RADIO", group = 7 }
lamp = "P0"
```

```sml
datatype event = Heard | Tick

fun run (given as {radio, lamp}, self, changes) =
  case Process.receive self of
    Heard =>
      ( case Radio.heard radio of
          SOME (Radio.Text text) =>
            (Pin.set (lamp, text = "on"); run (given, self, changes + 1))
        | _ => run (given, self, changes) )
  | Tick =>
      (Radio.sendNamed (radio, "changes", changes); run (given, self, changes))

fun main (given : {radio : Radio.radio, lamp : Pin.output}, self) =
  ( ignore (Process.watch (#radio given, self, Heard))
  ; ignore (Process.sendEvery (self, Time.fromSeconds 1, Tick))
  ; run (given, self, 0) )
```

Take one message for each `Heard`. If more wait, the next `Heard` is on its way already. And a `Heard` can come with nothing
behind it, so the `_` has to be there.

## Which boards

The BBC micro:bit V2, with the firmware that has Bluetooth, the nRF52840 Dongle and the nRF54L15-PDK, each with its ready-made
firmware. They understand each other.

A micro:bit with MakeCode or MicroPython does not hear these messages, and you do not hear its: those speak a radio of
their own. A phone hears them only with an app for it, and we have none.

A board that names `RADIO` listens all the time, which empties two small batteries within days.
