# Lighting a strip of color LEDs

A strip is a row of color LEDs of the WS2812B's kind, often sold as NeoPixels: three
wires go in, and each LED passes on what is meant for those behind it. A panel of such
LEDs is a strip that is folded. The project file says on which pin it is and how many
LEDs it has:

```toml
[devices]
strip = { at = "D5", pixels = 30 }
```

The program sets colors, and `ColorLed.show` puts them all on the strip at once. This
one lets a red dot run along it:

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
tick again; one that draws only when something happens
[watches the strip](watching.md).

## Which boards

| Board | A strip on | At most | The board's own color LED |
|---|---|---|---|
| KB2040 | each pad of its edge | 512 LEDs | `NEOPIXEL`, also `LED` |
| Raspberry Pi Pico and Pico W | each contact of its edge that is a pin of the chip | 512 LEDs | none |
| Feather RP2040 DVI | each pad of its edge | 512 LEDs | `NEOPIXEL` |

* One strip at a time, beside the board's own color LED. For a second one, wire it
  behind the first and count the LEDs of both.
* If red and green are exchanged, the strip wants its colors in another order: add
  `order = "rgb"`. A strip that has a white LED in each pixel takes `"grbw"` or
  `"rgbw"`.
* When the program ends, the strip goes dark. With `end = "hold"` it keeps its
  last picture.

## Power

At full white an LED takes so much current that a board feeds a few dozen of them at
best. Give a longer strip a supply of its own of 5 V, and join its ground to the
board's. Fed with 5 V, a strip asks for a signal of 3.5 V at the least, and the board's
pins give 3.3 V. That often works over a short wire; if colors flicker or are wrong,
put a level shifter such as a 74AHCT125 between the pin and the strip.
