# Text and pictures on a small screen

Many kits have a black screen the size of a stamp, called an OLED: 0.96 inches across, 128 by 64 dots,
four pins. The library `screen` puts words, bars and small pictures on it. The screen needs two wires
beside power and ground.

**These boards can run this:** every board with an RP2040 or an RP2350, such as the Pico and the
Pico 2, and the micro:bit V2 at its edge. It has been tried on a Raspberry Pi Pico WH with a kit's
screen and on no other board: the text read well and a graph worked.

The library is for screens whose chip is an **SSD1306**, which the shop's page names. A screen of
1.3 inches looks the same and often has another chip, an SH1106. The library does not promise to work
with that one: expect a picture that is shifted or full of dots.

## A first program

Wire the screen ([below](#the-wiring)), and this writes a word on it:

```sml
fun main ({wires : I2c.device}, _) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => ignore (Screen.show (screen, 0, 0, Screen.text (Screen.large, "Hello!")))
  | Err error => Log.line (Screen.explain error)
```

with this project file:

```toml
libraries = ["screen"]

[devices]
wires = { at = "I2C", address = 0x3C, speed = 400000 }
```

`Screen.start` sets the screen up. `Screen.text` makes a picture of the word, and `Screen.show` puts it
on the glass, 0 dots from the left and 0 from the top. The word stays there when the program has ended.
If the screen does not answer, `smlm run` shows a sentence that says what to look at.

## Temperature and humidity

A screen is of more use when it shows something that changes. This shows the temperature and the
humidity that a DHT11 measures, every two seconds:

```sml
(* The room's temperature and humidity on a small screen, read every two seconds.  A
   screen that does not answer is said why and looked for again each second. *)
fun tenths thousandths =
  (if thousandths < 0 then "-" else "") ^ Int.toString (abs thousandths div 1000)
  ^ "." ^ Int.toString (abs thousandths mod 1000 div 100)

fun lines climate =
  case Dht11.read climate of
    Ok {temperature, humidity} => (tenths temperature ^ " \u00B0C", Int.toString (humidity div 1000) ^ " %")
  | Err _ => ("no sensor", "")

(* A line is as wide as the glass, so a shorter text leaves nothing of a longer one. *)
fun line (screen, words) =
  Screen.left (Screen.width screen, Screen.text (Screen.medium, words))

fun find (climate, wires) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => show (climate, wires, screen)
  | Err error => again (climate, wires, error)

and again (climate, wires, error) =
  ( Log.line (Screen.explain error); Process.sleep (Time.fromSeconds 1); find (climate, wires) )

and show (climate, wires, screen) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val (upper, lower) = lines climate
    val both = Screen.above [line (screen, upper), line (screen, lower)]
  in
    case Screen.show (screen, 0, 0, both) of
      Ok () => show (climate, wires, screen)
    | Err error => again (climate, wires, error)
  end

fun main ({climate : Pulse.line, wires : I2c.device}, _) = find (climate, wires)
```

The project file names the two libraries, the pin of the sensor and the screen:

```toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
wires = { at = "I2C", address = 0x3C, speed = 400000 }
```

On a micro:bit the sensor's `line` is `"P1"`.

This is [`examples/screen`](../../examples/screen/screen.sml). `smlm run` puts it on the board. The
screen then shows two lines at its top, for example:

```
22.6 °C
45 %
```

Wire the parts first ([below](#the-wiring)).

## What each part does

**The sign for degrees.** `\u00B0` in the program is the sign `°`, written with keys that every
keyboard has. You can type `°` itself instead.

**The project file.** `libraries = ["dht11", "screen"]` brings in the two libraries. `wires` is the
screen: the two wires `I2C`, at the address `0x3C`. `speed = 400000` makes the wires faster. All parts
on the same two wires must state that speed, or the bus runs at the usual one
([more](i2c.md#a-faster-bus)).

**Starting the screen.** `Screen.ssd1306 wires` says that a screen with an SSD1306 is on those wires.
`Screen.start` sets it up and makes it black. It answers `Ok screen`, which you use from then on, or
`Err error`.

**A picture.** A picture is a rectangle of white and black dots. It is a value, like a number or a
text: you make it first and show it afterwards. `Screen.text (Screen.medium, words)` is a picture of
one line of text in the font `medium`.

**A field.** `Screen.left (width, picture)` is a picture of that width with the other picture at its
left side. What the text does not fill is black. `Screen.width screen` is the width of the glass, 128.
`Screen.right` puts the picture at the right side of its field, as numbers in a column stand.

**Stacking.** `Screen.above [a, b]` puts `a` over `b`. `Screen.beside [a, b]` puts `a` to the left of
`b`.

**Showing.** `Screen.show (screen, x, y, picture)` draws the picture with its left top corner `x` dots
from the left of the glass and `y` dots from its top. It changes the dots of that rectangle and no
others. When it answers `Ok ()`, the picture is there.

`Screen.clear screen` makes the whole glass black.

**When something fails.** `start`, `show` and `clear` answer `Ok` or `Err error`.
`Screen.explain error` is a sentence that says what to look at. The program writes it with `Log.line`,
which `smlm run` shows, and starts the screen again.

On a Raspberry Pi Pico WH at `speed = 400000` a change of eight characters of `medium` takes about
5 thousandths of a second, a whole glass of text about 40 and a graph of 64 columns with a bar about
50 (`records:measurements/2026-12-28-the-library-screen-on-a-pico.md@d9be7f7`).

## Why the field

`show` draws the rectangle of the picture and leaves the rest of the glass as it is. A new, shorter
text is a narrower rectangle. Leave the field out, so that `line` is only
`Screen.text (Screen.medium, words)`. Let the screen show a temperature of 10.0 and then 9.5. It now
reads:

```
9.5 °CC
```

The last `C` of the old text stayed: nothing drew over it. A field as wide as the glass draws the black
behind the text too.

## Rows of eight

This glass takes a picture only on **rows of eight**. Its top, the `y` of `show`, must be 0, 8, 16 and
so on. Its height must be 8, 16, 24 and so on. The `x` can be any number. All fonts have such heights,
so text is no problem.

If either number does not divide by eight, `show` sends nothing and answers `Err RowsOfEight`.
`Screen.explain` then says:

```
this screen takes a picture only on rows of eight: put its top at row 0, 8, 16 and so on, and make it 8, 16, 24 dots high and so on; add rows of black
```

A box five dots high is such a picture. Put three rows of black under it:

```sml
Screen.above [Screen.box (20, 5, white), Screen.box (20, 3, black)]
```

where `white` and `black` are the colors below.

## The four sizes

| Font | One character | What fits on the glass |
|---|---|---|
| `Screen.small` | 5 by 8 dots | 8 lines of 25 characters |
| `Screen.medium` | 8 by 16 | 4 lines of 16 |
| `Screen.large` | 16 by 32 | 2 lines of 8 |
| `Screen.digits` | 32 by 64 | 1 line of 4 |

`small`, `medium` and `large` have the letters, the digits and the signs of an English keyboard, and
`°`, `±`, `µ`, `²` and `³`. `digits` has only the digits, the space, `. , : - + %` and `°`. A
character that a font lacks is an empty box. What is too wide or too low for the glass is cut off at
its edge.

For a large number that fills the glass:

```sml
Screen.show (screen, 0, 0, Screen.right (128, Screen.text (Screen.digits, "23")))
```

## A box as a bar

`Screen.box (width, height, color)` is a rectangle of one color. A color is made with `Color.rgb`; this
screen lights a dot where the red, green or blue is 128 or more.

A bar that is `level` dots long, out of 128, and eight dots high, is a white box and a black box beside
each other. The black box wipes what a longer bar left:

```sml
val white = Color.rgb (255, 255, 255)
val black = Color.rgb (0, 0, 0)

fun bar level = Screen.beside [Screen.box (level, 8, white), Screen.box (128 - level, 8, black)]
```

`Screen.show (screen, 0, 56, bar 77)` puts it at the bottom of the glass.

## A picture that you type

`Screen.picture` makes a picture from rows of `1` for a white dot and `0` for a black one. All rows are
of one length. This is a heart of seven by eight dots. Its last two rows are black, so that it is eight
high:

```sml
val heart = Screen.picture ["0110110", "1111111", "1111111", "0111110", "0011100", "0001000", "0000000", "0000000"]
```

`Screen.show (screen, 60, 56, heart)` puts it near the bottom.

A row of another length, or a character other than `0` and `1`, is a mistake in the program. For a
picture at the top of the program, as `heart` is, `smlm run` stops before anything runs. It says
`fault Unreachable at screen/screen.sml` and ends with the place of your picture, such as
`in the declaration at graph.sml:5:1`: line 5 of the file `graph.sml`.

## A graph

This needs a board with an analog input, such as the Pico. The micro:bit has none in SMLMicro yet.

A graph is a column for each reading, side by side. This program shows the last 64 readings of a
potentiometer, the newest at the right, with a bar under them and the heart once at the start. The
potentiometer's middle leg is on `A0`, its other two on 3V3 and ground
([reading a voltage](analog.md)).

```toml
libraries = ["screen"]

[devices]
knob = "A0"
wires = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
val white = Color.rgb (255, 255, 255)
val black = Color.rgb (0, 0, 0)

(* Eight rows, the last two black: this glass takes a picture on rows of eight. *)
val heart = Screen.picture ["0110110", "1111111", "1111111", "0111110", "0011100", "0001000", "0000000", "0000000"]

fun column level = Screen.above [Screen.box (2, 40 - level, black), Screen.box (2, level, white)]
fun bar level = Screen.beside [Screen.box (level, 8, white), Screen.box (128 - level, 8, black)]

fun follow (screen, knob, levels) =
  let
    val newest = Analog.read knob
    val levels = newest * 40 div 65535 :: (if List.length levels < 64 then levels else List.take (levels, 63))
    val graph = Screen.right (128, Screen.beside (List.map column (List.rev levels)))
  in
    case Screen.show (screen, 0, 0, Screen.above [graph, bar (newest * 128 div 65535)]) of
      Ok () => (Process.sleep (Time.fromMilliseconds 200); follow (screen, knob, levels))
    | Err error => Log.line (Screen.explain error)
  end

fun main ({wires : I2c.device, knob : Analog.input}, _) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen =>
      ( case Screen.show (screen, 60, 56, heart) of
          Ok () => follow (screen, knob, [])
        | Err error => Log.line (Screen.explain error) )
  | Err error => Log.line (Screen.explain error)
```

Each column is two dots wide and at most 40 high. The black box above the white one wipes what a taller
column left. This program ends after an error instead of starting the screen again, to stay short.

## The wiring

Unplug the USB cable first.

**Read the words beside the screen's pins before you join them.** On some of these screens `GND` and
`VCC` are the other way round from the picture in the kit's book, and a screen that gets its power
backwards can be destroyed.

**Use 3.3 V only, never `VBUS`** or another 5 V pin: the screen's board pulls its two wires up to
what it is fed, and 5 V there can destroy the Pico.

| Screen | Raspberry Pi Pico or Pico 2 | micro:bit V2 |
|---|---|---|
| `GND` | `GND`, pin 38: right side, third from the top | `GND` |
| `VCC` or `VDD` | `3V3`, pin 36: right side, fifth from the top | `3V` |
| `SDA` | `GP4`, pin 6: left side, sixth from the top | `20` |
| `SCL` or `SCK` | `GP5`, pin 7: left side, seventh from the top | `19` |

The top of the Pico is its USB socket. For the DHT11 see
[the page on temperature and humidity](climate.md#the-wiring); both parts can share `3V3`.
Other parts on two wires, such as a motion sensor, join the same two pins as the screen.

## When it does not work

`smlm run` shows the sentence that the program writes, and the program looks for the screen again each
second.

| What you see | What to look at |
|---|---|
| `no screen answers: look at its four wires, then at its address` | Nothing answers at this address. Look at the four wires. Then try `address = 0x3D` in the project file, which some screens have. A back that says `0x78` means `0x3C`, and `0x7A` means `0x3D` |
| `the screen's wires fail: one is loose or touches another` | A wire touches another, or `SDA` and `SCL` are joined to each other |
| `the screen is not lit: it lost its power, or another part has this address` | The screen answered and says that it is not lit: it lost its power for a moment and forgot how it was set up, or another part has this address. The program starts it again |
| `this screen takes a picture only on rows of eight: ...` | See [rows of eight](#rows-of-eight). The first program never says this |
| It works at first and then fails now and then | Shorter wires, or leave `speed = 400000` out |
| `no sensor` on the first line | The screen works; the sensor does not answer. See [its page](climate.md) |
| A picture that is shifted, or a stripe of random dots at one side | The chip is probably an SH1106 |
