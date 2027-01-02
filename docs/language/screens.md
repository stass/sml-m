# Text and pictures on a small screen

This program writes a word on a small screen:

```sml
fun main {oled : I2c.device} =
  let val screen = Screen.create oled in
    Screen.print (screen, "Hello!")
  end
```

It needs a second file beside it, the project file. That file says what is wired to the board:

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

[Wire the screen](#the-wiring). Save the program as `hello.sml` and the project file as `hello.toml`, in a
directory of their own. Type `smlm run` there. `Hello!` is on the screen, and it stays when the program
has ended.

**What the words mean.**

- `fun` begins a function: something with a name that the program can do. The function `main` is where the
  program begins. In the braces is what it uses: a device named `oled`, which is a kind of small screen.
- The project file has a line for the same name, `oled`. It says where the screen is wired: to the two pins
  for `I2C`, at the address `0x3C`. The address is the number by which the board calls this one part. The
  `0x` only marks a way to write numbers. In the program such a device is an `I2c.device`.
- `Screen.create oled` makes a screen of that device. Write it once for each screen and use the name
  everywhere: it remembers what your program did to the screen, and a second one would not know that.
- `let val screen = ... in ... end` gives it the name `screen`, for the lines between `in` and `end`.
- `Screen.print` makes the whole screen the text: four lines of 16 characters. What was there before is
  gone.

**If the screen does not answer**, `smlm run` shows one line that says what to look at. The program waits
until the screen answers and has the text. The next line of your program does not run before that. If your
program has other work, see [below](#when-the-program-has-other-work). To put a wire right, unplug the USB
cable first. Then run the program again.

**Which screen.** Many kits have it: black, the size of a stamp, 128 by 64 dots, four pins. The shop's
page must say **SSD1306**, the name of its chip. A screen of 1.3 inches looks the same and often has
another chip, an SH1106. That one shows a shifted picture or random dots. [The page of the
SSD1306](../tutorials/ssd1306.md) has more on the part: how to find its address, and what goes wrong. For
a screen with colors, as on a LilyGO T-Deck, see [a color screen](#a-color-screen).

**Which board.** A Raspberry Pi Pico or Pico 2, an Adafruit KB2040 or Feather RP2040 DVI, or a micro:bit V2
at its edge. It has been tried on a Raspberry Pi Pico WH with a kit's screen and on no other
board.

## A count

```sml
fun count (screen, n) =
  ( Screen.print (screen, Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (screen, n + 1) )

fun main {oled : I2c.device} = count (Screen.create oled, 0)
```

The project file is the same. `count` shows the number `n`, waits a second, and begins again with the next
number. The three steps stand in brackets with a `;` between them, and run in that order. `Int.toString n`
is the number as a text. `Screen.print` takes only a text.

## Two screens

Many of these screens can have one of two addresses, `0x3C` or `0x3D`. A tiny part on the back chooses it,
and moving that part takes a soldering iron. Two screens with different addresses share the same two pins.
This has not been tried on a board yet:

```toml
libraries = ["screen"]

[devices]
left = { at = "I2C", address = 0x3C, speed = 400000 }
right = { at = "I2C", address = 0x3D, speed = 400000 }
```

```sml
fun show (screen, text) = Screen.print (screen, text)

fun main {left : I2c.device, right : I2c.device} =
  ( show (Screen.create left, "left")
  ; show (Screen.create right, "right") )
```

`show` takes any screen. If the left one does not answer, `Screen.print` waits for it, and the right one gets
its text only after that. The line that `smlm run` shows does not say which of the two is missing. Try each
one alone first.

## Temperature and humidity

A DHT11 is a sensor for the temperature and the humidity of the air. This shows both, again and again:

```sml
(* The room's temperature and humidity on a small screen.  For degrees
   Celsius write celsius in the place of fahrenheit, and C in that of F. *)
fun words climate =
  Int.toString (Dht11.fahrenheit climate) ^ " \u00B0F\n"
  ^ Int.toString (Dht11.percent climate) ^ " %"

fun run (climate, screen) =
  ( Screen.print (screen, words climate)
  ; run (climate, screen) )

fun main {climate : Dht11.sensor, oled : I2c.device} =
  run (climate, Screen.create oled)
```

```toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

On a micro:bit the sensor's `line` is `"P1"`. The screen shows, for example:

```
72 °F
45 %
```

- What stands between `(*` and `*)` is a note for you. The board does not see it.
- `Dht11.sensor` is the kind of the sensor, as `I2c.device` is that of the screen.
- `Dht11.fahrenheit climate` is the temperature in whole degrees Fahrenheit, `Dht11.celsius climate` in
  degrees Celsius. `Dht11.percent climate` is the humidity.
- `^` joins two texts. `\u00B0` is the sign `°`; you can type `°` itself.
- `\n` begins a new line on the screen.
- Below zero, `~10` means -10.

Each of the two numbers takes two seconds, since the sensor needs that rest. So the screen changes every
four seconds. If the sensor does not answer, `smlm run` shows one line that says so, and the program waits
for it. The old numbers stay on the screen until then.

This is [`examples/screen`](../../examples/screen/screen.sml). The sensor has
[a page of its own](climate.md).

## What a print shows

- The letters are 16 dots high. A new text takes the place of the old one, all of it.
- A line longer than 16 characters goes on in the next line, also within a word.
- What does not fit in four lines is not shown.
- The letters, digits and signs of an English keyboard are there, and `°`, `±`, `µ`, `²` and `³`. Any other
  character is an empty box.

Each print sends the whole screen. On a Pico W at `speed = 400000` that takes about 36 thousandths of a
second. `speed` makes the wires faster. All parts on the same two wires must state that speed, or the wires
run at the usual one ([more](i2c.md#a-faster-bus)), and a print takes about a tenth of a second.

## More than a text

`Screen.print` is enough for a text. The rest of this page is for more: a program that must go on without
its screen, other letters, bars, graphs and pictures, and a small part of the screen that changes fast.
The part of the screen that has the dots is called the **glass** there.

## When the program has other work

This program runs a fan from 26 degrees on and shows the temperature. If the screen comes loose, the
fan must still be switched. `Screen.print` would wait for the screen, so this program does not use it:

```sml
(* A fan that runs from 26 degrees on, and the temperature on a small screen.  The fan is
   switched every two seconds, also while the screen does not answer. *)
fun measure (climate, fan) =
  case Dht11.read climate of
    Ok {temperature, humidity = _} =>
      let val degrees = Int.quot (temperature, 1000) in
        Pin.set (fan, degrees >= 26);
        Int.toString degrees ^ " \u00B0C"
      end
  | Err _ => (Pin.set (fan, false); "no reading")

(* A line is as wide as the glass, so a shorter text leaves nothing of a longer one. *)
fun show (screen, words) =
  Screen.show (screen, 0, 0, Screen.left (Screen.width screen, Screen.text (Screen.medium, words)))

(* One try: the screen is started where it was not, and shows the words.  What comes back
   is the screen to go on with. *)
fun try (screen, isStarted, words) =
  let
    val* screen = if isStarted then Ok screen else Screen.start screen
    val* () = show (screen, words)
  in
    Ok screen
  end

fun run (climate, fan, screen, isStarted) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val words = measure (climate, fan)
  in
    case try (screen, isStarted, words) of
      Ok screen => run (climate, fan, screen, true)
    | Err error => (Log.line (Screen.explain error); run (climate, fan, screen, false))
  end

fun main {climate : Dht11.sensor, fan : Pin.output, oled : I2c.device} =
  run (climate, fan, Screen.create oled, false)
```

```toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
fan = { at = "GP15", end = "low" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

**Use an LED for the fan**, from `GP15` through a resistor of about 330 ohms to `GND`, its long leg towards
`GP15`. A pin cannot feed a motor. A real fan needs a circuit of its own between, which this page does not
describe. `end = "low"` makes the pin low when the program stops, so the LED is off then. This is
[`examples/fan`](../../examples/fan/fan.sml).

**The sensor.** `Dht11.fahrenheit` would wait for the sensor, so this program uses `Dht11.read`. It asks
once. It answers `Ok` with both numbers, or `Err` when there was no reading. `case` has a line for each of
the two. The numbers are thousandths, the temperature in degrees Celsius: `Int.quot (temperature, 1000)`
divides by 1000 and drops the rest. The sensor needs two seconds between two questions, so the program
sleeps that long.

**The fan.** `Pin.set (fan, true)` makes the pin high, and `false` makes it low. `degrees >= 26` is `true`
from 26 degrees on, and `false` below. When there is no reading, the fan is off until the next one.
`humidity = _` says that the program does not use the humidity. The steps between `in` and `end` run in
order, and the last one is the answer.

**One try, and an answer.** `Screen.start` and `Screen.show` try once. They answer `Ok`, or `Err error`. The
program then decides what to do. This one says why, goes on with the fan, and starts the screen again at
the next turn. `Screen.explain error` is the sentence that `Screen.print` would say.

**Starting the screen.** `Screen.create oled` only makes the value; nothing is sent. `Screen.print` starts a
dark screen itself. `Screen.show` does not, so this program calls `Screen.start`, which sets the screen up,
makes it black, and answers `Ok` with the screen to go on with. After an `Err` from `show`, start the screen
again. `isStarted` says whether it was.

**Two steps in one.** `val*` goes on when the answer is `Ok`. At an `Err` it stops there, and that `Err` is
the answer of the whole `let`.

**A picture.** A picture is a rectangle of white and black dots. It is a value, like a number or a
text: you make it first and show it afterwards. `Screen.text (Screen.medium, words)` is a picture of
one line of text in the font `medium`. In such a line `\n` is an empty box. `Screen.print` cuts a long
text itself, and `Screen.text` does not. A text from a phone or a radio can be very long: cut it first.

**A field.** `Screen.left (width, picture)` is a picture of that width with the other picture at its
left side. What the text does not fill is black. `Screen.width screen` is the width of the screen, 128.
`Screen.right` puts the picture at the right side of its field, as numbers in a column stand.

**Stacking.** `Screen.above [a, b]` puts `a` over `b`. `Screen.beside [a, b]` puts `a` to the left of
`b`.

**Showing.** `Screen.show (screen, x, y, picture)` draws the picture with its left top corner `x` dots
from the left of the screen and `y` dots from its top. It changes the dots of that rectangle and no
others. When it answers `Ok ()`, the picture is there.

`Screen.clear screen` makes the whole screen black.

On a Raspberry Pi Pico WH at `speed = 400000` a change of eight characters of `medium` takes about
5 thousandths of a second, a whole screen of text about 40 and a graph of 64 columns with a bar about
50 (`records:measurements/2026-12-28-the-library-screen-on-a-pico.md@d9be7f7`).

## Why the field

`show` draws the rectangle of the picture and leaves the rest of the glass as it is. A new, shorter
text is a narrower rectangle. Leave the field out, so that the program shows only
`Screen.text (Screen.medium, words)`. Let the screen show 10 degrees and then 9. It now reads:

```
9 °CC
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

## A picture of lines

`Screen.lines (width, height, paths)` makes a picture from straight lines. A path is a list of points,
and a white line goes from each point to the next. A point is a pair: how many dots from the left, and
how many from the top. This is a ship that points up, in a picture of nine by nine dots:

```sml
val ship = Screen.lines (9, 9, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])
```

The last point is the first one again, so the path closes. A path of one point is one dot. A line that
goes outside the picture is cut off at its edge.

The ship is nine dots high, so on this glass `show` answers `Err RowsOfEight`. With 16 as the height it
can be shown at row 0, 8, 16 and so on. `Screen.frame` takes it as it is, at any place
([a moving picture](games.md)).

### A clock's hand

This program draws a clock with twelve dots for the hours and a hand that moves on once a second:

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
(* The place so far from the middle of the clock toward a second.  The middle is 32 dots from
   the left and from the top, and a sixtieth of a turn is 0.10472 in the measure of Math.sin. *)
fun place (far, second) =
  let val angle = Real.fromInt second * 0.10472
  in (32 + Real.round (far * Math.sin angle), 32 - Real.round (far * Math.cos angle)) end

val tips = Vector.tabulate (60, fn second => place (26.0, second))
val hours = List.tabulate (12, fn hour => [place (30.0, 5 * hour)])

fun face second = Screen.lines (64, 64, [(32, 32), Vector.sub (tips, second)] :: hours)

fun turn (screen, second) =
  ( Screen.frame (screen, [(32, 0, face second)])
  ; Process.sleep (Time.fromSeconds 1)
  ; turn (screen, (second + 1) mod 60) )

fun main {oled : I2c.device} = turn (Screen.create oled, 0)
```

`place` finds the end of the hand from its angle. `tips` and `hours` are at the top of the program, so
all 72 places are worked out when the program is built, and the board has only to look them up. `face`
is one picture of thirteen paths: the hand, and a path of one point for each hour.

The hand moves on after a sleep of one second and a little work, so it is slowly late. For the time of
day, take the seconds from a [clock chip](clock.md). The needle of a gauge is made the same way,
with a reading in the place of the second.

## A graph

This needs a board with an analog input, such as the Pico, or the micro:bit at one of its rings.

A graph is a column for each reading, side by side. This program shows the last 64 readings of a
potentiometer, the newest at the right, with a bar under them and the heart once at the start. The
potentiometer's middle leg is on `A0`, its other two on 3V3 and ground
([reading a voltage](analog.md)).

```toml
libraries = ["screen"]

[devices]
knob = "A0"
oled = { at = "I2C", address = 0x3C, speed = 400000 }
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

fun main {oled : I2c.device, knob : Analog.input} =
  case Screen.start (Screen.create oled) of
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

`smlm run` shows the sentence that the program says. `Screen.print` says it once and tries again each
second. The next print that has to wait says it again, so a loose wire can give several lines.

| What you see | What to look at |
|---|---|
| `no screen answers: look at its four wires, then at its address` | Nothing answers at this address. Look at the four wires. Then try `address = 0x3D` in the project file, which some screens have. A back that says `0x78` means `0x3C`, and `0x7A` means `0x3D` |
| `the screen's wires fail: one is loose or touches another` | A wire touches another, or `SDA` and `SCL` are joined to each other |
| `the screen is not lit: it lost its power, another part has this address, or Grid.scan ended` | The screen answered and says that it is not lit: it lost its power for a moment and forgot how it was set up, or another part has this address. `Screen.print` starts it again. On [LEDs](#leds-as-a-screen) it says that the process that lights them has ended |
| `this screen takes a picture only on rows of eight: ...` | See [rows of eight](#rows-of-eight). `Screen.print` never says this |
| It works at first and then fails now and then | Shorter wires, or leave `speed = 400000` out |
| The text is upside down, moved, dark on light, or too dim to see | Another program left the screen lit with its own settings. Take the screen's power away once: unplug the board. `Screen.start` puts it right too |
| The two numbers of the sensor do not change, or never come | The sensor does not answer, or its answer comes broken. `smlm run` shows a line that says which. See [its page](climate.md) |
| The screen is dark, and nothing is said | The program has ended, and the screen lost its power after that. Run the program again |
| A picture that is shifted, or a stripe of random dots at one side | The chip is probably an SH1106 |

## LEDs as a screen

The 25 LEDs of a micro:bit V2 are a screen too, of 5 by 5 dots, and so is a panel of color LEDs. The
same functions draw on them, so what you know from this page and from [the games](games.md) works there.

This program lets a dot bounce on a bar on the micro:bit's LEDs. Its project file names `grid` beside
`screen`: that library has the process that lights the LEDs, row after row, as
[the micro:bit's page](../microbit.md) tells.

```toml
libraries = ["grid", "screen"]

[devices]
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
val white = Color.rgb (255, 255, 255)
val dot = Screen.box (1, 1, white)
val bar = Screen.box (3, 1, white)

(* The dot is six frames, a fifth of a second, at each height. *)
fun bounce (screen, frames) =
  let
    val step = frames div 6 mod 6
    val y = if step < 3 then step else 6 - step
  in
    Screen.frame (screen, [(1, 4, bar), (2, y, dot)]);
    bounce (screen, frames + 1)
  end

fun main () = bounce (Screen.grid Services.screen, 0)
```

- `Screen.grid Services.screen` is the screen. `Services.screen` is the process with
  `name = "screen"` in the project file.
- An LED is on or off. It is on where the color's red, green or blue is 128 or more.
- Any `x` and `y` will do: these LEDs know no rows of eight.
- **`Screen.print` leaves them dark**, since its letters are 16 dots high. For a text use
  `Grid.scroll (Services.screen, "HELLO!")`, also between two frames.
- `Ok` says that the process has your picture, and not that an LED is lit.

`Screen.panel (panel, 64)` makes a screen of a panel whose line in `[devices]` is a `ColorLed.strip`
([color LEDs](color-leds.md)). 64 is how many LEDs are beside each other, and the panel is as high as its
`pixels` allow: with `pixels = 2048` it is 32. The LEDs must count from the left top corner to the right,
and begin at the left again in each row. In a panel that is one long strip laid to and fro, every second
row runs the other way, and its pictures come out wrong. All colors work, and `Ok` says that the picture
is on its way: nothing tells whether a panel is there.

Neither has been tried on a board yet.

## A color screen

The library also draws on a color screen with the chip **ST7789**. The one that has been tried is in
the LilyGO T-Deck: 320 dots wide and 240 high, on the board already, so there is nothing to wire.
The [T-Deck page](../t-deck.md) says how to get SML/M on the board. Other boards with an
[SPI bus](spi.md) have not been tried with such a screen, and this page gives no wiring for one.

The project file names three things:

```toml
libraries = ["screen"]

[devices]
bus = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }
command = { at = "SCREEN_DC", end = "hold" }
light = { at = "BACKLIGHT", end = "low" }
```

- `bus` is the SPI bus, and `select` says that the screen is meant. `rate` is how fast the board may
  send, in hertz.
- `command` is a pin by which the screen tells a command from a color. Its line states `end = "hold"`.
- `light` is the light behind the screen. The screen is dark until a program makes this pin high.
  `end = "low"` turns the light off when the program stops.

This program writes a word:

```sml
fun wait () = ( Process.sleep (Time.fromSeconds 3600); wait () )

fun main {bus : Spi.device, command : Pin.output, light : Pin.output} =
  let val screen = Screen.createColor (Screen.tdeck, {bus = bus, command = command}) in
    ( Screen.print (screen, "Hello!")
    ; Pin.set (light, true)
    ; wait () )
  end
```

`Screen.createColor` makes a screen of the two devices. Its first part, `Screen.tdeck`, says what glass
it is. `print` draws white letters on black, as on the small screen. The glass holds 15 lines of 40
characters. `wait` keeps the program running, since the light goes off when the program ends.

### Colors, and a text that changes

A color is `Color.rgb (red, green, blue)`, each from 0 to 255. `Screen.box` takes one.
`Screen.colors (ink, paper, picture)` draws a picture with its white dots in the color `ink` and its
black dots in the color `paper`. This program shows a red bar and, under it, a count in yellow on
blue:

```sml
val red = Color.rgb (255, 0, 0)
val yellow = Color.rgb (255, 255, 0)
val blue = Color.rgb (0, 0, 255)

fun count (screen, n) =
  let
    val field = Screen.left (320, Screen.text (Screen.large, Int.toString n))
  in
    case Screen.show (screen, 0, 100, Screen.colors (yellow, blue, field)) of
      Ok () => (Process.sleep (Time.fromSeconds 1); count (screen, n + 1))
    | Err error => Log.line (Screen.explain error)
  end

fun main {bus : Spi.device, command : Pin.output, light : Pin.output} =
  case Screen.start (Screen.createColor (Screen.tdeck, {bus = bus, command = command})) of
    Err error => Log.line (Screen.explain error)
  | Ok screen =>
      case Screen.show (screen, 0, 0, Screen.box (320, 10, red)) of
        Err error => Log.line (Screen.explain error)
      | Ok () => ( Pin.set (light, true); count (screen, 0) )
```

The field is as wide as the screen, so its blue goes from side to side and wipes a longer number.

**`print` or `show`.** The first `Screen.print` sets the screen up and makes it black. Each later one
only draws, but it draws [the whole screen](#how-long-a-whole-screen-takes). For what changes often,
start the screen once with `Screen.start` and show the part that changes, as above.

**What is different from the small screen.**

- A picture can go anywhere: there are no [rows of eight](#rows-of-eight).
- `Screen.width` is 320 and `Screen.height` is 240. The four fonts give 30 lines of 64 characters
  (`small`), 15 of 40 (`medium`), 7 of 20 (`large`) and 3 of 10 (`digits`).
- The screen does not tell the board that it is there. Where it stays black, the program gets no
  error.
- It does not tell the board that it lost its power either. If only the screen's power went away and came
  back, the screen stays dark, also for `Screen.print`. Run the program again, or call `Screen.start`.

**Another glass.** A screen of another maker may need other numbers in the place of `Screen.tdeck`:
[the T-Deck page](../t-deck.md#5-draw-on-the-screen) shows them.

### How long a whole screen takes

Nobody has measured it on a board. A calculation for the processor of a Raspberry Pi Pico gives
about a fifth of a second for a whole screen of black or white, a third of a second for another
color, and 0.6 seconds for a screen full of text. The T-Deck has another processor, and nothing has
been calculated for it. Where only a part changes, show that part: it takes far less.
