# When a light shows the wrong colors

A strip of color LEDs and a panel of them are both a `ColorLed.strip` to your program,
which says each color as red, green and blue. Not every maker wires the three in the same
order. If your red comes out green, or your orange pink, nothing is broken: tell the
project file the order of your part with `order`:

```toml
[devices]
panel = { at = "HUB75", pixels = 2048, order = "rbg" }
```

Your program stays as it is. (A panel at `HUB75` is offered by a test firmware of the
Interstate 75 W only.)

## Find the order with three bars

For the test, name the library `strip` and state `order = "rgb"`. Keep the `at` and `pixels`
of your own part, here the panel's:

```toml
libraries = ["strip"]

[devices]
panel = { at = "HUB75", pixels = 2048, order = "rgb" }
```

Let a program show three bars: the first pixels red, the next green, the last blue. On a
panel each bar here is one row of 64:

```sml
fun bars pixel =
  if pixel < 64 then Color.rgb (60, 0, 0)
  else if pixel < 128 then Color.rgb (0, 60, 0)
  else if pixel < 192 then Color.rgb (0, 0, 60)
  else Color.rgb (0, 0, 0)

fun wait inbox : unit = case Process.receive inbox of () => wait inbox

fun main ({panel : ColorLed.strip}, inbox) : unit =
  (Strip.draw (panel, bars); wait inbox)
```

A strip shorter than 192 pixels needs shorter bars. A strip with a white LED in each
pixel takes four parts for each: test it with `order = "rgbw"`, and add a `w` to the
letters that you find.

Now write down the first letter of each color that you see, in the order red bar, green
bar, blue bar. That is your `order`:

| You see | `order` |
|---|---|
| red, green, blue | `"rgb"` |
| red, blue, green | `"rbg"` |
| green, red, blue | `"grb"` |
| green, blue, red | `"gbr"` |
| blue, red, green | `"brg"` |
| blue, green, red | `"bgr"` |

Put it into the project file and run the program again: the bars are red, green and blue.

## When you leave `order` out

The line then means the usual order of the part, which `order = "default"` says as well:

* a strip takes green first, then red and blue, as `"grb"`;
* a panel has its lines wired as they are named, as `"rgb"`;
* a board's own LED needs no `order`, since the firmware knows its part.

Strips with a white LED in each pixel have `"grbw"` or `"rgbw"`. A panel has no white, so
an app that asks for one of these on a panel is not started: the message says that the
board does not admit what the line asks for. The same happens with an order that the
board's own LED does not have.
