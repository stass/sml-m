# Lighting a strip of color LEDs

A strip is a row of color LEDs of the WS2812B's kind, often sold as NeoPixels: three
wires go in, and each LED passes on what is meant for those behind it. A panel of such
LEDs is a strip that is folded. The project file says on which pin it is and how many
LEDs it has:

```toml
[devices]
strip = { at = "D5", pixels = 30 }
```

`D5` is a contact of a KB2040 or a Feather. On a Pico, a Pico W or a Pico 2 write one of theirs, such as `"GP15"`.

## With the library `strip`

The library draws a whole picture with one call. Name it above the tables:

```toml
libraries = ["strip"]

[devices]
strip = { at = "D5", pixels = 30 }
```

This program, [`examples/rainbow`](../../examples/rainbow/rainbow.sml), lets a rainbow run
along the strip. It was seen on a ring of 16 such LEDs at a Raspberry Pi Pico W:

```sml
fun run (strip, step) =
  ( Strip.draw (strip, fn pixel => Color.dim (Strip.rainbow step pixel, 40))
  ; Process.sleep (Time.fromMilliseconds 20)
  ; run (strip, (step + 1) mod 256) )

fun main {strip : ColorLed.strip} = run (strip, 0)
```

* `Strip.fill (strip, color)` gives every LED one color.
* `Strip.draw (strip, picture)` asks the function `picture` for the color of each LED, by
  its number from 0, and shows them all at once.
* `Strip.rainbow step` is such a function. It comes round every 32 LEDs, and at each step
  the colors move along a little. Write your own beside it:
  `fn pixel => if pixel mod 2 = 0 then Color.rgb (60, 0, 0) else Color.rgb (0, 0, 60)`.

While the strip still sends the picture before, both wait, so the last picture that a
program draws is the one that you see.

## LED by LED

Without the library a program sets colors, and `ColorLed.show` puts them all on the strip at
once. What it does not set keeps its color, so little changes cost little. This one lets a
red dot run along the strip:

```sml
datatype message = Tick

fun run (strip, inbox : message Process.mailbox, dot) =
  case Process.receive inbox of
    Tick =>
      ( ColorLed.set (strip, dot, Color.rgb (0, 0, 0))
      ; ColorLed.set (strip, (dot + 1) mod ColorLed.length strip, Color.rgb (60, 0, 0))
      ; ColorLed.show strip
      ; run (strip, inbox, (dot + 1) mod ColorLed.length strip) )

fun main ({strip : ColorLed.strip}, inbox) : unit =
  ( ignore (Process.sendEvery (inbox, Time.fromMilliseconds 50, Tick))
  ; run (strip, inbox, 0) )
```

While a picture is on its way, 30 millionths of a second for each LED, `ColorLed.set`
and `ColorLed.show` answer `Busy` and change nothing. This program draws at the next
tick again; one that draws only when something happens uses the library or
[watches the strip](watching.md).

## Which boards

| Board | A strip on | At most | The board's own color LED |
|---|---|---|---|
| KB2040 | each pad of its edge | 512 LEDs | `NEOPIXEL`, also `LED` |
| Raspberry Pi Pico and Pico W | each contact of its edge that is a pin of the chip | 512 LEDs | none |
| Raspberry Pi Pico 2, not tried yet | the same contacts | 512 LEDs | none |
| Feather RP2040 DVI | each pad of its edge | 512 LEDs | `NEOPIXEL` |

* One strip at a time, beside the board's own color LED. For a second one, wire it
  behind the first and count the LEDs of both.
* A Pimoroni Interstate 75 W drives a HUB75 panel of 64 by 32 LEDs as a strip of 2048,
  at `HUB75`, in test firmware only. The example `flames` has drawn on it, without the library `strip`.
* If red and green are exchanged, the strip wants its colors in another order: add
  `order = "rgb"`. A strip that has a white LED in each pixel takes `"grbw"` or
  `"rgbw"`.
* When the program ends, the strip goes dark. With `end = "hold"` it keeps its
  last picture.

## Power

At full white an LED takes so much current that a board feeds a few dozen of them at
best. On a Pico `VBUS`, pin 40, gives the 5 V for a ring or a short strip. Give a longer strip a supply of its own of 5 V, and join its ground to the
board's. Fed with 5 V, a strip asks for a signal of 3.5 V at the least, and the board's
pins give 3.3 V. That often works over a short wire; if colors flicker or are wrong,
put a level shifter such as a 74AHCT125 between the pin and the strip.
