# 44 Displays: a picture is a value

## Decisions every reader needs

- **A picture is a value, and every dot of its rectangle has exactly one source.** A text, a box of one color and a picture of dots are pictures; `beside` and `above` set pictures next to each other. No picture lays one over another and none is transparent, so what a picture means is a pure function from a place to a color, `Screen.dot`, which a test runs with no device. Only `Screen.frame` lays pictures over one another, as the things of a list (section 46).
- **`Screen.show (screen, x, y, picture)` replaces that rectangle in one pass, and erases nothing first.** No dot is given a color that is neither its old one nor its new one, so the flicker of erasing and then drawing cannot be written. A value that changes is the same field shown again, and alignment is a picture of a stated width.
- **One surface for both kinds of screen, with no frame and no copy on either.** The chip holds the only copy of what is on it. A screen's value holds no dot of the glass: it keeps one mark, which says what the library knows of it ("The mark"). LEDs keep their picture outside of the library as well, but for the 25 of `Screen.grid`, which are 25 bits of the screen's value ("LEDs as screens"). A one-color chip takes eight dots of a column in a byte, so on its glass a picture's `y` and height both divide by eight; `show` refuses any other with `RowsOfEight` and never moves a picture. A color glass takes every place. That is the whole difference, and a `show` that answers `Ok` means the same on both.
- **After an error of the bus or the chip the screen is started again**, as every part of section 37 is ("The holder's duty").
- **Nothing is native, and the library adds no byte to a firmware.** It is written in the language over `I2c`, `Spi` and `Pin`. The dearest leg that was measured, bytes from an array into a lent room, does not exist: every byte comes from an immutable value by the builder's own copy.
- **Between two exchanges of a run the library sleeps for no length**, where section 37's libraries sleep a thousandth of a second: measured, and the one case with its own length ("Showing").
- **A screen is made of the devices that the program holds**, by `Screen.create` for an SSD1306 and `Screen.createColor` for a color glass, which is a record of data; and it is one type, before its start and after it (section 45).
- **Four fonts of fixed cells come with it**, from Spleen under the BSD-2-Clause license: `small`, `medium`, `large` and `digits`. A font that no entry reaches costs no byte.
- **One process holds the screen**, as it holds any device, and another process sends it a message of the program's own type. The library has no process, no entry and no mailbox.
- **`oled` goes, and `screen` is what a program names.** Its four lines of text are `Screen.text` in the font `medium`. `Grid` and `Strip` stay the libraries of their parts, and `Screen.grid` and `Screen.panel` make a screen of each, so that one set of functions draws on all of them ("LEDs as screens").

## Context and requirements

The owner asked on 28 December 2026 for "a good design for us for something small, i.e. not lvgl level", and said "we need something of our own" (section 20). The library `oled`, four lines of text on one chip, was the stand-in until this section.

Two studies and one measurement of that day carry the design: what CircuitPython, MicroPython, Arduino's libraries, U8g2, TFT_eSPI, Espruino, TinyGo and embedded-graphics ship and what their users draw; what this language, its buses and its engine can carry (`records:research/2026-12-28-small-displays@171dd51`, `survey.md` and `ours.md`: "the survey" and "the costs study"); and the exchanges, the glyphs and whole pictures on a Pico WH with the kit's screen (`records:measurements/2026-12-28-first-real-parts-on-a-pico.md@c1b8513`, last part: "the board record"). What the design takes from them:

- **People draw text.** In 49 sketches of a beginners' site 40 draw text alone. Everywhere the core is: clear, a text at a place in a size and a color, a filled rectangle; then pictures; where alignment is one call two thirds use it, and 42% of CircuitPython's guides change a text in place. Lines, circles and single dots are each used by a fifth at the most; arcs, clipping and scrolling by nobody (survey, 3).
- **A frame decides everything, and a hidden one leaks.** 128 by 64 dots of one bit are 1,024 bytes and fit everywhere. 320 by 240 at 16 bits are 153,600 bytes: more than a micro:bit leaves a program, and all but 4 KB of what a Pico leaves (costs study, 2). Libraries that give both kinds one surface over a frame on one and none on the other behave differently on the two, and their users meet it (survey, 1.3, 1.4).
- **Flicker has one cause**: erasing, then drawing, on a screen that shows both steps. A text sent with its background in one pass needs no memory and has none, on the condition that the boxes of its characters do not overlap (survey, 5).
- **A retained scene costs most and is regretted most**: CircuitPython replaced the renderer of its scene after some eight years on the chips that can pay for the new one (survey, 1.1).
- **Bytes from an array are the dear leg.** 1,024 bytes go into 34 rooms in 1.64 ms from a constant and in 7.48 from an array, the largest part of what a whole one-color glass took beside its wire (board record).
- **A room is lent only while nothing of its part is on the wire** (section 38), so computing and sending add up, and what a library does between two exchanges of a run counts as much as the bytes.

What the section must give, in the owner's order: a first program that a beginner reads and understands, beside which MicroPython's and CircuitPython's for the same look longer or harder; one way to do a thing, in section 37's vocabulary; memory only for what a program names; speed on bytecode, with native code only where a measurement shows what breaks without it; and nothing that a small library does not need. The screens that it is judged on are the owner's two: a kit's SSD1306 of 128 by 64 dots on I2C [F22], and the T-Deck's ST7789 of 320 by 240 on the SPI bus that the board's radio and card share (section 41).

## Overview

### The first program

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
fun main {oled : I2c.device} =
  let val screen = Screen.create oled in
    Screen.print (screen, "Hello!")
  end
```

`Screen.create` makes a screen of the device and sends nothing, and `Screen.print` makes the whole glass the text and waits until it is there. It stands on `start` and `show` below, for a program whose one job is the screen; what it promises, its page and what it costs are section 45's.

### A program that keeps failures in its hands

A knob's position in percent, in large letters, with a tenth of a second between two readings, on a Raspberry Pi Pico. Whatever goes wrong, the program says it in words.

```toml
libraries = ["screen"]

[devices]
knob = "A0"
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
(* The field is as wide as the glass, so "9 %" leaves nothing of "10 %". *)
fun run (screen, knob) =
  let
    val words = Int.toString (Analog.read knob * 100 div 65535) ^ " %"
    val field = Screen.left (Screen.width screen, Screen.text (Screen.large, words))
  in
    case Screen.show (screen, 0, 0, field) of
      Ok () => (Process.sleep (Time.fromMilliseconds 100); run (screen, knob))
    | Err error => Log.line (Screen.explain error)
  end

fun main {knob : Analog.input, oled : I2c.device} =
  case Screen.start (Screen.create oled) of
    Ok screen => run (screen, knob)
  | Err error => Log.line (Screen.explain error)
```

MicroPython's program for the same, and CircuitPython's (survey, 1.1 and 1.2; neither was run):

```python
from machine import Pin, I2C, ADC
import ssd1306, time
display = ssd1306.SSD1306_I2C(128, 64, I2C(0, sda=Pin(4), scl=Pin(5), freq=400000))
knob = ADC(26)
while True:
    display.fill(0)
    display.text("%d %%" % (knob.read_u16() * 100 // 65535), 0, 0, 1)
    display.show()
    time.sleep(0.1)
```

```python
import board, displayio, terminalio, analogio, time
import adafruit_displayio_ssd1306
from i2cdisplaybus import I2CDisplayBus
from adafruit_display_text import label
displayio.release_displays()
bus = I2CDisplayBus(board.STEMMA_I2C(), device_address=0x3C)
display = adafruit_displayio_ssd1306.SSD1306(bus, width=128, height=64)
text = label.Label(terminalio.FONT, text="", scale=3, x=0, y=24)
display.root_group = text
knob = analogio.AnalogIn(board.A0)
while True:
    text.text = "%d %%" % (knob.value * 100 // 65535)
    time.sleep(0.1)
```

Ours is thirteen lines beside its comment, and a project file of four; MicroPython's is nine and CircuitPython's thirteen. So it is no shorter than either, and what it has for its length is below. Without the field, "9 %" shown over "10 %" reads "9 %%", which the library's page shows. MicroPython's letters have one size, 8 dots high, and it clears and sends all 1,024 bytes each time. CircuitPython's large letters are small ones drawn three times as large, behind a scene. Neither says what to do when the screen does not answer: both stop with an exception.

### Pictures

| Function | Gives |
|---|---|
| `Screen.text : font * string -> picture` | One line of text: a cell of the font for each character, white on black. It is always one cell high, the empty text too |
| `Screen.box : int * int * u32 -> picture` | A width and a height in dots, in one color |
| `Screen.picture : string list -> picture` | Rows from the top, each of `1` for a white dot and `0` for a black one, as `Grid.picture` takes them. Rows of unequal length or another character are a fault, which stops the build where the picture is a top-level value (section 4) |
| `Screen.lines : int * int * (int * int) list list -> picture` | A width, a height and paths, each a list of points: a white dot wherever a straight line from a point to the next one passes, both ends among them, on black. A line has the same dots from either end. A path of one point is a dot, and what lies outside the picture is not drawn (section 50, "A picture of lines") |
| `Screen.colors : u32 * u32 * picture -> picture` | The same picture with every white dot in the first color and every black one in the second: a text in two colors, with the rest of its field. A dot of another color keeps it |
| `Screen.beside : picture list -> picture` | The pictures from left to right, their tops in one line |
| `Screen.above : picture list -> picture` | The pictures from the top down, their left edges in one line |
| `Screen.left`, `Screen.right : int * picture -> picture` | A field of that width with the picture at that side of it |
| `Screen.size : picture -> int * int` | Its width and height in dots |
| `Screen.dot : picture * int * int -> u32` | The color of the dot at a place from its left top corner: what the picture means |

All are pure, and a picture is an immutable value of an abstract type, a few words for each part, with its size in each.

**One answer for every picture.** A negative width or height is 0, and one past what an `int` holds faults, as every overflow of an `int` does. Where the parts of `beside` or `above` differ in height or width, the shorter is continued in black, so a picture is always a full rectangle. `left (w, p)` is the left `w` columns of `p`, or `p` with black at its right; `right (w, p)` is its right `w` columns, or black at its left. `dot` outside the picture is black.

**Why tiling and nothing over it.** With one source for each dot, a picture can be sent in one pass in the order in which a chip takes it, with no frame to compose it in, no order of layers, no dirty rectangles to merge and no background color that a font may or may not honor: the cases that the surveyed libraries handle one by one do not arise. What people do draw comes out of the two joins. Alignment is `right (width, picture)`. A bar is two boxes beside each other. A graph is a column for each reading. Two pictures shown one after the other at places that overlap need no rule: the later one holds its rectangle.

### Showing

| Function | When it returns |
|---|---|
| `Screen.start : screen -> (screen, error) result` | `Ok`: every exchange of the setting up was accepted and ended, and a one-color chip then said that it is lit. They are, in this order: bytes that end a command that a cut left open, every setting that the library relies on, the memory made black while the screen is dark, and the settings once more with the word that turns the screen on. It wants a module that has its power and has come out of its own reset. The value is the one that was handed in: the devices, the glass's size and the mark, and no dot of the glass |
| `Screen.show : screen * int * int * picture -> (unit, error) result` | `Ok`: every exchange of the picture was accepted and ended, and a one-color chip, asked last, said that it is lit; or nothing of the picture lies on the glass, and nothing was sent or asked. Where the holder's duty is kept, on a chip that is there and has kept its power, each dot of the picture's rectangle on the glass then has its color in the chip's memory, and every other dot what it had. It waits for each exchange of its run |
| `Screen.clear : screen -> (unit, error) result` | `show` of a black box of the glass's size |
| `Screen.print : screen * string -> unit` | The whole glass is the text, and a one-color chip, asked last, said that it is lit (section 45, "`Screen.print`"). Until then it says one line and tries again each second |
| `Screen.frame : screen * thing list -> unit` | The glass shows these things, a later one over an earlier one, and no others, and the rest of a thirtieth of a second has passed (section 46) |
| `Screen.overlap : thing * thing -> bool` | At once: whether the rectangles of two things share a dot (section 46) |
| `Screen.width`, `Screen.height : screen -> int` | The glass's size in dots, as it is turned |
| `Screen.explain : error -> string` | A sentence for `Log.line` that says what to do |

`error` is the library's own type: the three cases of section 37's parts, under their names, and one more. `Result.mapErr` joins it to another library's where a program chains the two (section 4).

| Case | What it says, and what `Screen.explain` gives a person to read |
|---|---|
| `NoAnswer` | Nothing acknowledges: "no screen answers: look at its four wires, then at its address" |
| `Bus` | The bus failed, or did not end an exchange in its time: "the screen's wires fail: one is loose or touches another" |
| `Unexpected` | A one-color chip does not say that it is lit, a color screen was not started, or no process lights the 25 LEDs: "the screen is not lit: it lost its power, another part has this address, or Grid.scan ended" |
| `RowsOfEight` | On a one-color glass, the picture's `y` or its height does not divide by eight. Nothing was sent and the screen is as it was: "this screen takes a picture only on rows of eight: put its top at row 0, 8, 16 and so on, and make it 8, 16, 24 dots high and so on; add rows of black" |

**The mark.** A screen's value keeps one mark, which says what the library knows of the glass. Each function that sends leaves it saying what is then known:

| The mark says | Left so by |
|---|---|
| Nothing is known | `Screen.create` and `Screen.createColor`; any function that met `NoAnswer`, `Bus` or `Unexpected` |
| The screen was started and is lit, and what it shows is not known as things | `Screen.grid` and `Screen.panel`, which nothing has to start; a `start` that ended well; a `print` that started the screen itself; a `show`, a `clear` or a `print` that ended well where the mark knew of a start |
| The glass shows these things | A `frame` alone, once each of its exchanges has ended well, with its things and the time of its end (section 46) |

On a chip no function raises the mark by what it finds: a `show`, a `clear` or a `print` that a one-color chip took though nothing started it leaves the mark at nothing, since the chip may be set as another program left it. On LEDs, which nothing has to start, each picture that was taken leaves the mark at lit, behind an `Unexpected` too. A `start` does not make the glass known either: a one-color chip that loses its power in the midst of one and has it back can say that it is lit over a memory that is not black ("The holder's duty"), so the frame behind a start sends the whole glass. A `clear` is a `show` and knows no more than one. `RowsOfEight`, and a picture of which nothing lies on the glass, send nothing and leave the mark. Three functions read it. `frame` always does, and section 46 says what it does at each reading. A color chip tells nothing, so its `show` answers `Unexpected` and sends nothing where the mark knows of no start, and its `print` starts the screen where the mark knows of none and otherwise sends its page alone: a text that changes does not set the screen up at each call. A one-color chip is asked, by `show` and by `print`, as the table above has it, and its functions only lower the mark.

`print` keeps no text. It sends its whole page each time, on a color glass too, where a page is 0.1 to 0.6 s ("Costs"). Sending only the lines that changed would have every first program keep its last text and carry the comparing. A value that changes is a `show` of its field, or a frame of one text, and either sends that rectangle alone.

What the mark cannot know is a color screen that lost its power alone after its start. Nothing on SPI says so, and it stays dark until `Screen.start` or a new start of the program, for `print` and `frame` as it always did for `show`. That is accepted: a start at each `print` would cost a quarter of a second and a black glass each time on every screen that kept its power, and would repair nothing for `show`. The screen's page says it.

The mark holds no dot. In this section a frame is a copy of the glass in memory, which the library has none of; `Screen.frame` is named for one step of a moving picture, and what it keeps is the list of pictures that the program handed it.

**Any place is a place.** `x` and `y` are any `int`. The part of the rectangle that lies on the glass is found by comparing before anything is added, so no place faults, and it is cut in the picture's own columns: at `x = ~2` the picture's third column is the glass's first.

**A picture arrives in one pass.** `show` states one window of the chip's memory and sends the dots in the chip's order, on a one-color chip row of eight by row of eight from the top, each from the left, and on a color one column by column: each byte of a one-color chip and each pixel of a color one that the rectangle holds goes out once, and nothing outside it. While it arrives, the rectangle holds new rows above old ones or new columns beside them, which may be a shape that is neither picture, and a process that is preempted or ended in the midst leaves that. Nothing is synchronized with the chip's own refresh, so the edge between the two can be seen as a tear. What is promised is that no pass erases and no dot takes a third color.

**A one-color glass takes a picture on rows of eight, and refuses any other.** Its chip takes eight dots of a column in a byte, and a byte cannot be changed in part without knowing the rest. So `y` and the picture's height both divide by eight, or `show` answers `Err RowsOfEight`. It checks this first and wherever the picture lies, not after the glass has cut it. A picture is never moved and never widened: after an `Ok` the glass holds what the same call leaves on a color glass. Padding stands in the picture, where its writer sees it: a heart six dots high is typed as eight rows, the last two black. The fonts are 8, 16, 32 and 64 dots high, so a text needs none. A dot is lit where its red, green or blue is 128 or more.

**A color screen.** `show` states the window in five short exchanges, since the level of the data or command line holds for a whole exchange (section 38), and then sends the dots, 16 bits each from the upper five, six and five of red, green and blue, a room at a time. The chip counts its memory down a column of the picture first, whichever way the glass is turned [D1, 8.12, 9.1.28], so the eight dots of a font's byte go out one after another, as they lie, and a font's bits lie in an image once for both kinds. Along a row a text would take each dot from another byte, and a graph would break at each of its columns in every row; what the order costs is a stack of lines, whose parts are looked at anew in every column. The select rises after every exchange; the chip waits and goes on where it paused [D1, 8.6], so a run needs no held select. A text in two colors is `Screen.colors (ink, paper, picture)`, which one-color glasses take too: `Screen.dot` answers those colors, and each kind of glass makes its bits of `Screen.dot`'s color by its one rule, for every dot alike, so a text in a dark ink is dark on a one-color glass, as a dark box is. `colors` goes through the picture once and gives each text its two colors, and the sixteen runs of four dots that a color chip takes, made once for all that were black and white; so nothing is mixed while a picture is sent, and a one-color glass draws a text that nobody colored in the steps that it took. An ST7789 may be waking, when its sheet forbids the reset by command, so its `start` waits out that time, 120 ms, resets it, waits as long again, since a chip that slept is not woken sooner, wakes it and waits 5 ms more [D1, 9.1.2, 9.1.12]. The reset puts back every setting but the format of a dot and the order of the memory [D1, 9.1.28, 9.1.32], so those two, the inversion and the first window are what `start` states.

**The holder's duty.** After `NoAnswer`, `Bus` or `Unexpected`, start the screen again. While a screen is in use, nothing else writes to its device, and it is not started as another screen. A glass has one value: the one that `create` gave, which `start` gives back and whose copies share its mark. A second `create` of the same device makes a mark that knows nothing of what the first value sent, so after it, as after bytes of the program's own, the way on is `start`.

No value can check these, and where one was not kept, what a `show` leaves is not promised. A chip keeps the settings that every `show` relies on, and a command that was cut keeps it waiting for values, which it takes from the next bytes whatever they were meant for. So a one-color chip's `start` begins with no-operation commands, as many as the longest command has values, and then writes every setting: that repairs a cut at any byte of the library's own commands. Each window that a `show` states begins with the order of its bytes, which also ends a window that was cut (section 45). A color chip needs none: its line says that a byte is a command, and a command ends the one before it [D1, 8.5]. What a cut command takes from them can be a value that its table does not have, and the setting that follows replaces it. A one-color chip is asked last, by `start` and by `show`, whether it is lit, which finds one that lost its power or another part at its address, and no more, and is proven on each module that the library's page names (plan row L2.3). What `start` cannot repair:

- A setting that a program's own commands changed and that the library does not name, and a chip that answers nothing: these want the module's reset line, or its supply taken away.
- The memory of a one-color chip that lost its power in the midst of the `start`: it can say that it is lit over a memory that is not black. Its settings are right all the same, since they go out once more in the exchange that lights it; without that it would be lit with its LEDs unfed, say that it is lit at every later question, and stay dark for as long as nothing starts it.
- A color screen that is absent or unpowered: nothing on SPI says that a part is there, so once started it answers `Ok` to everything, and its page says so.

**The wait between two exchanges of a run is a sleep of no length, and a question.** Measured on a Pico WH, on I2C at 400 kHz, in microseconds for one exchange with its loop (board record):

| Awaited by | SPI, 256 bytes (wire 156): alone | beside a process that computes | which keeps | I2C, 31 bytes: alone | beside | which keeps |
|---|---|---|---|---|---|---|
| A sleep of a thousandth (section 37) | 1,186 | 1,291 | 82% | 1,149 | 1,278 | 85% |
| A sleep of no length | 322 | 440 | 48% | 928 | 1,164 | 65% |
| Asking again at once | 275 | 368 | 34% | 890 | 1,001 | 41% |
| `Process.watch` and a receive | 310 | 397 | 57% | 925 | 1,024 | 86% |

A sleep of no length is two waits that each end at a later reading of the clock (section 12). With it a `show` takes its turns as a process that computes does, and a process beside it keeps about half, or more. *The watch* is as fast and leaves the other process more. But a `show` would take the caller's mailbox and a message of the caller's type as two more arguments, and its receive would take the caller's other messages in their turn, which section 37 rules out for every library. So the watch stays the program's, by a `show` in steps ("Stages"). *Asking again at once* takes from what runs beside it. *A thousandth* makes a color glass 0.7 s where it can be 0.19. Section 37's thousandth stands for what a part needs time for; an exchange of a run, over in less than that, is the one case with another length, and section 37 states it.

**A device's room.** The library sends 31 bytes of a picture in an exchange on I2C and 256 on SPI, the rooms that every board's entries have (sections 13 and 38). No operation that answers a room is added: no board has another figure (tracker `i2c_room`).

### Fonts

| Name | Cell | Characters | Bytes of dots, the box's among them |
|---|---|---|---|
| `Screen.small` | 5 by 8 | Printing ASCII and five signs of readings: degree, plus or minus, micro, squared, cubed | 505 |
| `Screen.medium` | 8 by 16 | The same | 1,616 |
| `Screen.large` | 16 by 32 | The same | 6,464 |
| `Screen.digits` | 32 by 64 | The digits, the space and `. , : - + %` and the degree sign | 4,864 |

The source is Spleen 2.3.0 [D2], whose license is this project's own, BSD-2-Clause: one family from 5 by 8 to 32 by 64. Its smallest file has the five signs of readings as empty cells, so those of `Screen.small` are drawn by the generator, which refuses any other character without dots. Its four files that are used, its notice and an `ORIGIN.md` that names what is left out are imported, and the build makes four values from them, each a constant of its own with the same empty box, as one cell more, for a character that it lacks. They are a library of their own, `spleen`, which `screen` names and whose values it gives as its own: a library is one source file, and so the one of the fonts is made and the one of `screen` is written. A cell lies in its font as a one-color chip takes it: by rows of eight from the top, in each a byte for each column from the left, the upper dot in the lowest bit. So a character's part of a row of eight is one copy, and a color chip's column is every byte that is a cell's width further. An image that uses a font carries its dots and some hundred bytes more, which say its cell and its characters; the test of the images holds that. A product that ships a firmware with these fonts owes Spleen's notice in its documents, as it owes SML/M's. Left aside: X11's fixed fonts, public domain, whose largest is 10 by 20; Terminus, whose license asks for a renamed font and its text beside it; fonts from GNU FreeFont, and U8g2's collection, whose terms differ from font to font (survey, 6).

A text is UTF-8, as every `string` is (section 4): one cell for each character, and the box for one that the font lacks, a control character among them. No byte of a text moves a place or ends a line. Cells are fixed, so the boxes of two characters never overlap, which is the condition of a text that is sent in one pass with its background. A font is a value that a program names in the call; one of a program's own comes with `Screen.font` ("Stages"), and until then a sign that the fonts lack is a `Screen.picture` set `beside` the text.

### Chips, glass and wires

| Screen | Is handed | Notes |
|---|---|---|
| `Screen.create : I2c.device -> screen` | The part's line, with `speed = 400000` where every part of the bus bears it (section 13) | 128 by 64 dots |
| `Screen.createColor : glass * {bus : Spi.device, command : Pin.output} -> screen` | The part's line with its select, `rate` and `mode`; the data or command line as an output with `end = "hold"` | A `glass` is plain data: how many of the chip's 240 columns and 320 rows it has and how many lie before it, how many quarters the picture is turned clockwise on it, whether its colors are inverted and whether red and blue are exchanged. The size and the place are those of the chip's memory, so another turn changes one number and `Screen.width` and `Screen.height` follow. The first value is `Screen.tdeck`: 240 columns and 320 rows from the memory's first on, a quarter turn, colors inverted, red first (section 41) |

**A chip has a function, and the next chip shows what differs.** Panels of one chip differ in their glass, which is why a glass is data. Chips do not differ in bytes alone: an SH1106 has no window and wants its row of bytes named anew at each one, so it is no SSD1306 with other settings. What two chips of a family share is decided with the second one on a board. A screen carries the function that draws for it, so a program that names one chip has no code of the other (section 37, "Unused code is never emitted").

**The lines beside the bus are the program's devices.** The data or command line is set by the library, only inside the callbacks of the screen's own exchanges, which is section 38's rule and the one place in the library where a pin is set. The backlight is a `Pin.output` or a `Pwm.output` that the program sets itself, after `start`. A reset line is wired to the supply, or is a pin that the program pulses before `start`.

**A shared bus is section 38's, and on the T-Deck section 41's.** Each part has its select, the bus's driver alone moves it, and holders take turns of one exchange; another part's exchange between two of a run harms neither. On the T-Deck every wired select is high whenever its part is not in an exchange, whichever parts a program names, and the card's socket stays empty.

### LEDs as screens

| Screen | Is handed | Its glass |
|---|---|---|
| `Screen.grid : Grid.picture Service.service -> screen` | The service of the process that runs `Grid.scan`, as `Services.screen` | 5 by 5 dots of one color, at any place |
| `Screen.panel : ColorLed.strip * int -> screen` | A strip and how many of its LEDs are beside each other. They count along the rows from the left top corner, as a panel's do (section 29) | That width, by the strip's length over it, in every color, at any place |

Every function of a screen takes them, and a dot of the picture is one LED. Nothing has to be started: a new one is known as lit, so the first `show` or `frame` is sent at once, and a `start` makes the LEDs dark. A width below 1, or one that leaves a row in part, is a fault where the screen is made. A strip that turns round at the end of each row is no such panel.

**LEDs are handed whole pictures.** A chip shows each byte as it comes. LEDs show nothing of a picture that is being put together: the 25 bits of `Screen.grid` lie in the screen's value, since `Grid` takes pictures and gives none back, and a panel's colors lie in its driver's frame, which keeps them from one picture to the next (section 29). So a `show` puts the dots of its rectangle and then hands over all LEDs once, and a `frame` puts every rectangle that changed and hands over once behind the last. A person never sees one half of a frame beside the other half of the frame before.

**What an `Ok` says is less than on a chip that is asked.**

| On | `Ok` says | Nothing says |
|---|---|---|
| `Screen.grid` | The process that runs `Grid.scan` has the picture in its mailbox. It shows it from the beginning of one of its next two rounds on, 15 ms each, unless a later picture overtakes it | That an LED is lit |
| `Screen.panel` | The strip took the picture for its wires | That a panel is there, or has power |

A `show` of which nothing lies on the LEDs hands over nothing, as on a chip. Either waits while the taker is busy, as the libraries of the two do: for room in the mailbox, or for the wires to be done with the picture before. `Screen.grid` answers `Unexpected` where the process has ended, and `Screen.panel` never fails. `NoAnswer`, `Bus` and `RowsOfEight` come from neither.

**A frame on `Screen.grid` hands over its picture each time, an unchanged one too.** A process that was started again begins with dark LEDs and knows no picture, and nothing tells the holder. So the next frame is what brings the picture back, at the cost of one message: thirty a second, one in every two rounds of the process. A panel's driver keeps what it was handed for as long as the screen lives, so there an unchanged frame sends nothing. A `show` is one picture: after a start of that process its picture is gone until the next `show` or `frame`.

A frame that meets the moment in which the process has ended and is not there again finds nobody: `Unexpected`. It then does what a frame does on a chip that lost its power: it starts the screen, says one line where that fails too, and tries again a second later.

**A text on 25 LEDs is `Grid.scroll`'s.** The letters of `Screen.print` are 16 dots high, so a `print` on `Screen.grid` makes the LEDs dark, as it leaves out on every glass what does not fit; on a panel of 64 by 32 it has two lines of eight letters. `Grid.scroll` and `Grid.show` go to the same process, and a program may use them between two frames: the next frame puts the whole picture back.

### Processes

A screen is held by the process whose entry's record has its devices (section 13), and the started `screen` holds them, so it cannot be sent. A second `start` of the same screen clears the glass. What `start` gives is the screen that it was handed, with its mark set. Where a second process has something to show, it sends the holder a message of a type that the program declares, and the holder makes the picture, which is not sendable; a message is 64 bytes unless the class states more (section 12). The library ships no entry and no type of commands ("Alternatives considered").

### The programs

Each is whole with its project file. The T-Deck's entries are `SCREEN_CS`, `SCREEN_DC` and `BACKLIGHT`.

**The same on the T-Deck's color screen.** `run` is the knob program's, word for word; its reading here is half of the board's supply as a share of the input's range, and its field is the glass's 320 dots wide, 20,480 bytes in 85 exchanges for each reading.

```toml
libraries = ["screen"]

[devices]
knob = "BATTERY"
lcd = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }
command = { at = "SCREEN_DC", end = "hold" }
light = { at = "BACKLIGHT", end = "low" }
```

```sml
fun main {knob : Analog.input, lcd : Spi.device, command : Pin.output, light : Pin.output} =
  case Screen.start (Screen.createColor (Screen.tdeck, {bus = lcd, command = command})) of
    Ok screen => (Pin.set (light, true); run (screen, knob))
  | Err error => Log.line (Screen.explain error)
```

**A value that changes ten times a second.** A stopwatch in tenths of a second; its project file is the knob program's without the `knob` line. The field is replaced whole each time, so no digit of a longer number stays. A tick that waited stands for those that came due meanwhile, so the count is right however long a `show` took. The field holds eight characters, so the count begins again at zero after ten million tenths, eleven days.

```sml
datatype message = Tick

fun count (screen, inbox, tenths) =
  let val words = Int.toString (tenths div 10) ^ "." ^ Int.toString (tenths mod 10) in
    case Screen.show (screen, 32, 24, Screen.right (64, Screen.text (Screen.medium, words))) of
      Err error => Log.line (Screen.explain error)
    | Ok () =>
        case Process.receiveFrom inbox of
          {message = Tick, origin = Process.Timer {missed, ...}} =>
            count (screen, inbox, (tenths + 1 + missed) mod 10000000)
        | {message = Tick, ...} => count (screen, inbox, tenths)
  end

fun main ({oled : I2c.device}, inbox) =
  case Screen.start (Screen.create oled) of
    Ok screen => (Process.sendEvery (inbox, Time.fromMilliseconds 100, Tick); count (screen, inbox, 0))
  | Err error => Log.line (Screen.explain error)
```

**A graph of the last readings, a bar, and a picture that is typed.** The knob's last 64 readings as columns, the newest at the right, the newest as a bar below them, and a heart once at the start, with the knob program's project file. A picture from a file comes with the converter of "Stages".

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

**Two processes.** One reads a DHT11, which takes its time and may fail; the other holds the screen. Both numbers travel in one message and stand in one picture, so a `show` that has ended leaves two numbers that were measured together; while it arrives, the glass can hold the new upper line over the old lower one. The empty line under "no sensor" is as high as any, so it blackens the old humidity. When the screen fails, its process says why and ends, and what follows is its class's policy (section 12). A reading that finds the mailbox full is not shown; those that got in are shown in their order.

```toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }

[[process]]
entry = "main"

[[process]]
entry = "display"
name = "display"
heap_space_bytes = 4096
```

```sml
datatype reading = Climate of {temperature : int, humidity : int} | NoSensor

fun tenths t =
  (if t < 0 then "-" else "") ^ Int.toString (abs t div 1000) ^ "." ^ Int.toString (abs t mod 1000 div 100)

fun lines reading =
  case reading of
    Climate {temperature, humidity} => (tenths temperature ^ " \u00B0C", Int.toString (humidity div 1000) ^ " %")
  | NoSensor => ("no sensor", "")

fun serve (screen, inbox) =
  let
    val (upper, lower) = lines (Process.receive inbox)
    fun line words = Screen.left (Screen.width screen, Screen.text (Screen.medium, words))
  in
    case Screen.show (screen, 0, 0, Screen.above [line upper, line lower]) of
      Ok () => serve (screen, inbox)
    | Err error => Log.line (Screen.explain error)
  end

fun display ({oled : I2c.device}, inbox) =
  case Screen.start (Screen.create oled) of
    Ok screen => serve (screen, inbox)
  | Err error => Log.line (Screen.explain error)

fun measure climate =
  ( ignore (Service.send (Services.display, case Dht11.read climate of Ok both => Climate both | Err _ => NoSensor))
  ; Process.sleep (Time.fromSeconds 2)
  ; measure climate )

fun main {climate : Dht11.sensor} = measure climate
```

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| Every dot of a picture has one source | The type is abstract and its functions only tile; none takes a place inside another picture | A function that lays one picture over another | `Screen.dot` answers for every place of every test picture; no such function is in the signature |
| After an `Ok`, where the holder's duty is kept and the chip has kept its power, each dot of the rectangle on the glass has its color and every other dot what it had | The window is the rectangle on the glass, on a one-color glass always whole bytes; the run has exactly its bytes | A window larger than that; a picture that is moved; bits joined to what was there in place of replacing it | The stand-in chip's memory against its bits of `Screen.dot`'s color, with a black picture over a white one among the cases |
| Each byte or pixel of the rectangle is sent once | One window, one run | An erase before the run | As many windows went out as pictures were shown, and as many bytes behind each as it holds |
| A screen's value holds no dot of the glass | It is devices, sizes and the mark, and the mark holds pictures only after a `frame`, and then the program's own | A copy of the glass in the library; a text kept by `print` | The signature and the objects that `start`, `show` and `print` leave: none beyond the value |
| The mark says no more than the last call that sent left true, where one value is used for a glass | Each function that sends sets it, none raises it by what it finds, and a frame sets its things only when each of its exchanges has ended well | A `show` that leaves the mark at things; an error that leaves it at lit; a `start` or a `clear` that takes the glass for black | A frame behind each other function, and behind each error, on both stand-ins (section 46, "Mixing"); the test "The mark" |
| The data or command line changes only between two exchanges of the screen | One function of the library sets it, inside the callback of the exchange that it qualifies (section 38) | A set outside a callback | The stand-in records the line's level at each byte |
| LEDs are handed over once for each `show`, and once at most for each `frame`, with every dot in it | The dots are put into a memory that nobody sees, and one function hands it over, behind the last rectangle | A picture that is handed over with each rectangle; a frame that hands over nothing on `Screen.grid` | The pictures that the stand-ins are given, one for one against the rule for a dot; a process that lights the LEDs and is started again |
| No place faults | Places are compared before they are added | A sum of a place and a width | Places at both ends of `int` |
| A program pays for the font and the chip that it names | Each is reached only through the value that names it (section 37) | A `show` that chooses the chip by a case over both; one table of all fonts | The images of "Verification" |

## Failure handling

- **A part that does not answer, a failed bus, a chip that says it is not lit** are three cases of `error`, from `start`, `show` and `clear`, and each asks for the holder's duty. **A picture off the rows of eight** is the fourth, and nothing was sent. The programs above say each in words and end; `examples/fan` says it and starts the screen again at its next turn, and `Screen.print` each second.
- **A holder that ends in the midst of a picture** leaves the glass as far as the picture came. Its devices go to the ends that their lines state (section 13): on SPI the exchange on the wire is finished whole; on I2C it is cut, which can leave a command without its values; the data or command line holds; a backlight with `end = "low"` goes dark. The next holder starts the screen ("The holder's duty").
- **Faults, at the library's own line** (section 37): the rows of a `Screen.picture` that are no rectangle of `0` and `1`; a width or a height past an `int`; a `glass` whose turn is not 0 to 3 or that its chip's memory does not hold, found where the screen is made; a room smaller than every board's. A picture nested deeper than its process's stack holds is that process's fault, as any deep recursion is.
- **The process that runs `Grid.scan` ends.** A `show` answers `Unexpected`, and a `frame` or a `print` says one line and tries each second. Whether it is started again is its class's policy (section 12), so a program that wants its LEDs back states a restart there.
- **The library adds no refusal of the build and no diagnostic.** A program that still names `oled` gets the build's words for a library that is not there.

## Security

The library is a program's own code: compiled, verified and run as any, with no instruction, kind, image section or primitive of its own. Memory safety is the verifier's, the private heaps' and the checked reads' of every `bytes` value, as for all code, and the library asks for no rule of its own; what it sends reaches only the devices that its process holds. Pictures are built when a program runs, in its own heap and from its own fuel.

**What a picture costs has two parts, and the glass bounds one.** Making and sending dots is bounded by the rectangle on the glass. Building a picture and walking it are bounded by what the program built: the walk passes the parts that meet the visible rectangle and steps over the others by their stored sizes, a text's cells before the glass among them; making a text costs some steps for each of its characters and, where one of them is not printing ASCII, a list of them meanwhile; and nesting costs stack. So a text that comes from a phone or a radio is cut to a length by the program before it becomes a picture, as section 4 asks of every size from outside, and the guide says so. Such a text is validated UTF-8 before it is a `string`, no byte of it is a command to a chip, and where it reaches a diagnostic it passes the tools' own funnel. The converter of "Stages" reads files of a person's computer, which are untrusted input, and lands with a fuzz target.

## What is native

Nothing. Each alternative was held against what would break without it.

| Route | What it would give | Why it lost |
|---|---|---|
| None: the builder's copy of a `bytes` view is the only fast move (chosen) | A glyph of 16 by 32 in 16-bit color in 1.79 ms and a room of one color in an exchange of 322 microseconds, measured | Both fit the uses of "Costs" |
| A kind whose driver holds a frame and draws, as the LED panel's | No exchange for each room; drawing in C | 153,600 bytes of place for the T-Deck's glass, which a micro:bit cannot give; a part and not a unit of a chip, and speed is no ground for a kind (section 37); C in every port; the evaluator meets a stand-in, so dots are compared only against a second model of the drawing |
| A row of the kernel family (section 22) | Drawing into the program's arrays in C | It draws into an array, which is then moved at the dearest price; no row takes an offset or a count; the family's first slice is unbuilt |
| An instruction of its own | Anything | Some 1,600 lines of runtime and 264 bytes of an RP2040's SRAM for the last one (costs study, 5), in every firmware |

**Fuel.** No step is new, so no price is. Every step of a `show` is an instruction of the table at its price; its longest is one chunk of the builder's copy, 32 bytes for 12 units, which a shorter copy pays whole (`spec/isa`). A `show` is preempted between any two steps and pays from its own app's share. **The evaluator** runs the library's source over the same stand-in chips as the compiled program, so the differential suite compares every byte sent, at every stop and with a collection at every reservation.

**If a board shows a leg that only native code shortens**, two routes are named, each generic: a field of the builder that expands bits through two values into the open build, for a glyph's leg; and a longer run of one room's content in the SPI kind (section 38), for the 600 exchanges of a glass in one color. Neither is designed here, and neither is a kind that draws.

## Verification

Each test stands over the stand-in chips that the runners have by their sheets, the SSD1306's [F22] and one of the ST7789 [D1], in the evaluator and compiled. Each has a seeded fault that it must catch.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Meaning | For pictures of every function, nested, at places inside the glass, across each edge and wholly outside, a black one over a white one and a text in two colors among them: every dot in the stand-in's memory is its chip's bits of `Screen.dot`'s color, and every dot outside the rectangle is as before | A `beside` that begins its second part one column early; a text made lit by another rule than a box; a glyph whose top row is dropped |
| One pass | For each picture the stand-in saw one window and each byte or pixel of the rectangle once, and nothing for a picture that is outside or has no size | A `show` that clears its rectangle first |
| Rows of eight | On the one-color stand-in a picture whose `y` or height does not divide by eight answers `RowsOfEight` and no byte goes out, inside the glass, across its edge and outside it; the color stand-in takes each | A picture that is moved to a row; the check made after the glass has cut the picture |
| The mark | On the color stand-in a second `print` sends its page and no reset, a `show` before any start answers `Unexpected` and sends nothing, and a `print` behind a failed exchange starts the screen again; on both stand-ins a `start` gives back the value that it was handed. On the one-color stand-in, after a `start` behind any of whose exchanges the power was lost and came back, a frame of no things and then one of a small thing each leave every dot right; and a `clear` on a screen that nothing started, left white and inverted, leaves the mark at nothing | A `print` that starts at each call; an error that leaves the mark at lit; a `start` or a `clear` that leaves the mark at a black glass |
| A changed value | A shorter text, and the empty one, shown in the field of a longer one leaves no dot of the longer | `right` that adds nothing; an empty text of no height |
| Text | A degree sign of two bytes is one cell; a character that the font lacks, and a control character, is one box | A text read byte by byte |
| Failures | An unplugged part, a failed bus and a chip that is not lit answer their three cases. After a `start` and a `show` that were cut behind each byte of each command, a new `start` leaves the stand-in set up and black, and a `show` then is right. A stand-in that loses its power behind any exchange of a `start` before the word that lights it is set up all the same | A `start` without its first bytes; a screen that is lit without its settings; an exchange whose refusal is ignored |
| The lines | The data or command level never changes under a byte; another part's exchange between two of a run leaves the picture whole | The line set before the exchange's callback |
| Bounds | Places at both ends of `int`, and a text of ten thousand characters that begins far left of the glass: no fault, and steps under the figure of each | A width added to a place; columns drawn beside the glass |
| Counting | The exchanges and bytes of each row of "Costs", the one-color rows in plan row L2.2b and the color ones in L2.4a; the objects that `start` and the `show` of one changed text leave in the heap, none; over a thousand pictures of the graph, the bytes allocated, the largest live heap after a collection, the stack and the region, each under its figure | A window stated for each glyph; a picture kept by the screen's value |
| What a program pays | A program that names `screen` and calls nothing builds the image that it builds without the line, byte for byte; one that uses `medium` has no byte of `large`; one that starts an SSD1306 has no code of the ST7789 | A `show` that matches on the chip |
| LEDs as screens | Behind each of many calls, on 25 LEDs and on a small panel, the LEDs were given the picture that the rule for a dot gives, and no other in between, and nothing for a show beside them; a strip that is busy gets each picture whole: frames of things by chance, shows across each edge and beside the LEDs, a `clear`, a `start` and a `print`. A process of `Grid.scan` that is started again in the midst of frames of one unchanged picture shows it at the next frame; where it is not started again, a `show` answers `Unexpected`, and a frame says one line and goes on trying | A row turned round; a frame that is not handed over; one that is not where nothing changed; a picture for each rectangle; a `start` that leaves the LEDs lit |
| On the glass, by eye | Every character of each font, the four edges, the stopwatch, a wire pulled and put back, on the owner's two screens | None: a person looks |

## Costs

**Measured**, all on a Pico WH (RP2040, 125 MHz), the kit's SSD1306 at 400 kHz, SPI asked 20 MHz with nothing wired, firmware of `0d050c7c1`, counts over 3 s: the library's own pictures on the glass, each made anew (`records:measurements/2026-12-28-the-library-screen-on-a-pico.md@d54e2e1`); and, before it was built, the exchanges of "Showing", and a glyph of 16 by 32 in 16-bit color, filled and not sent, 3.12 ms dot by dot and 1.79 ms through an array of sixteen ready runs, which takes 0.59 ms to make (`records:measurements/2026-12-28-first-real-parts-on-a-pico.md@c1b8513`, "What a small display library would cost"). **Computed**: bytes and exchanges; the wire, at nine clocks a byte on I2C and 9.5 periods on SPI at 15.6 MHz in mode 0. The micro:bit's times are not measured. **The T-Deck's**, at 40 MHz, are measured apart from the table, whose color rows are a model of the RP2040 at 15.6 MHz: the whole glass 0.10 s in black and 0.16 s in another color, a `print` of four digits 0.11 s, eight characters of `medium` 4.2 ms, an exchange of 256 bytes with its room and its wait 0.15 ms, of which the wire has 0.05 (`records:measurements/2026-12-31-drawing-on-a-t-deck.md@8bf9630`).

| What is shown | Bytes, exchanges (computed) | Wire (computed) | Whole | A second |
|---|---|---|---|---|
| SSD1306: the whole glass in one color | 1,024, 36 | 24.8 ms | 32.2 ms measured | 31 |
| The whole glass, four lines of `medium` | 1,024, 36 | 24.8 ms | 36.5 ms measured | 27 |
| The whole glass, eight lines of `small`, the most text | 1,024, 36 | 24.8 ms | 41.0 ms measured | 24 |
| The whole glass, three lines of `medium` that begin five rows below a row of eight | 1,024, 36 | 24.8 ms | About 83 ms, modeled | 12 |
| Eight characters of `medium`, the changed value | 128, 7 | 3.4 ms | 5.2 ms measured | 190 |
| The graph and the bar, 128 by 48 | 768, 27 | 18.7 ms | 50.8 ms measured; about 46 modeled since the join of a list is cheaper, of which the program's making of 64 columns is 6 | 20 |
| ST7789: eight characters of `medium` | 2,048, 13 | 1.3 ms | About 7 ms, modeled, 4.4 of it drawing, and 0.6 more in two colors | 140 |
| Eight characters of `large` | 8,192, 37 | 5.0 ms | About 24 ms, modeled, 15.6 of it drawing | 41 |
| The whole glass of 320 by 240, black or white | 153,600, 605 | 94 ms | About 0.21 s, modeled, and 0.28 beside a process that computes | 4 to 5 |
| The same in another color | 153,600, 605 | 94 ms | About 0.31 s, modeled | 3 |
| The same as fifteen lines of `medium`, 38 characters each | 153,600, 605 | 94 ms | About 0.61 s, modeled, and 0.65 in two colors | 1.6 |

**Modeled**: the drawing without a device, for a Cortex-M0+, which with the wire and 0.21 ms for each exchange gives the board's times to within four in a hundred (the same record). For the color rows an exchange is taken for 0.1 ms, what is left of a measured one of 256 bytes without its wire and its copy; no color row is held against a board. What drawing costs is pieces: to look at a part of a picture and to copy from it once is some 3,000 cycles, whatever is moved. So a glass is held to 70 ms where its parts begin on rows of eight; a text between them is put a byte at a time, and a glass full of it takes longer. Plan rows L2.3 and L2.4c state the times to which the finished library is held on a glass.

**Memory.**

| What | Bytes | How known | Held by |
|---|---|---|---|
| While a picture is shown | A region of at most 128, given back at the return: the closure of what one exchange sends, and a window's bytes; for color at most 128 too, eight dots of a color of the program's among them | Counted | Counting: a process whose region has 128 |
| A picture and what a program allocates to make it | A text: its string, one object, and two for a field; where a character is not printing ASCII also a byte for each, and 12 for each while it is made. In two colors an object for each part and one of 128 bytes for each two colors that a text gets, with a list of 32 slices while that is made. The graph: its 64 readings stay live from one picture to the next; 11,700 bytes are allocated for each picture, garbage after the `show`, and a heap of 6,144 and a stack of 512 hold it | Counted | Counting, over a thousand pictures of the graph |
| A device's place | An SPI part 320 bytes; an I2C part as section 13 states | Linked, on the KB2040 (tracker `spi_unmeasured`) | The boards' memory figures |
| Fonts in the image | The dots of "Fonts" and some hundred bytes each, each only where it is used | Counted | The images of "Verification" |
| The library's code in the image | About 4,500 for a program that starts a screen and shows a box, 6,000 with a text and the smallest font, and 1,000 more with `Screen.colors`; on a color screen about 6,100 and 7,500, a run of black and one of white dots of 256 bytes each among them, with a window's start and one `show`. The first program's image is 9,256 bytes, the knob's 13,388, the stopwatch's 8,452, the graph's 7,504 and that of the two processes 10,960 | Counted | The size report of each example; the color figures by no test, until an example has such a screen |
| A firmware | Nothing from the library; the T-Deck's table gains three entries (section 41) | By construction | |
| A process for the screen, as the last example's | Its stated heap of 4,096, its stack as the build derives it, and the engine's records | Not loaded | The loader's figure for the example |

A Pico leaves a program 166,736 to 171,800 bytes and a micro:bit 87,384 to 112,984 (costs study, 2); what the T-Deck's chip leaves is not sized (tracker `esp32_s3_arena_unsized`).

## Stages

- **The first version** is what the owner's small screen needs: the pictures of "Pictures", the four fonts, `Screen.create`, `print`, `start`, `show`, `clear`, `explain`, and the examples and page that `oled`'s were. It replaces `oled`.
- **The second** is color: `Screen.createColor`, a `glass`, `Screen.colors`, the T-Deck's three entries (section 41) and its page.
- **Next, each when a program asks**: `Screen.center`; a `show` in steps for a program's own receive loop and its watch; more chips, each after a board (SH1106, 128 by 32, ILI9341, GC9A01, ST7735); `Screen.font` and a converter that writes a font or a picture from a file as a library of the project, which names `screen` in its own file, with the converter's home and formats decided then; a picture of dots made by a function of the place, for a circle or a curve; pictures of a few colors; characters of their own widths, as long as their boxes do not overlap.
- **Never in this library**: a copy of a color screen's glass in memory; things that stay on the screen and are changed in place; colors that mix, and an order of drawing that a person sees; widgets and layout; fonts of outlines or of gray; decoding a compressed picture on a board; a moving whole picture on a color screen. Electronic paper, whose glass takes two seconds, and touch are parts of their own.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| The drawing model | Pictures that tile, shown in one pass | *A frame in the program, sent whole or by its changed box*: right for 1,024 bytes and impossible for 153,600 on two of three boards; from an array it is the dearest leg. *Drawing straight to the glass with a transparent text*: the flicker that every such library's users report. *A page loop that runs the drawing once for each strip*: a value makes it safe, but it sends the whole glass for one changed digit. *A scene that is kept*: memory for each object, hidden costs, merging of rectangles; the survey's most regretted |
| The order on a one-color chip | Along each row of eight, then the next | *Down each column, then the next*, which the chip offers too and a color chip needs: a text under another has no two bytes of a column in one place of an image, so each byte is looked up and built alone. It was built and measured: four lines of `medium` take 66.6 ms and eight of `small` 103.4, against 36.5 and 41.0 along the rows, of which 25 are the wire ("Costs") |
| A picture between rows of eight on a one-color glass | Refused, with words that say what to do; no copy | *The library's own copy of the glass, 1,024 bytes*: it lets a picture begin at any row, and it is a second truth beside the chip's, which a failed exchange or a command of the program's own makes untrue. It is 1,032 bytes of a heap, and measured 7.5 ms of a whole glass's 40. It can come back as a stage if programs ask for rows between. *Moving the picture to a row of eight*: two calls whose rectangles do not meet could erase each other, and a place that looks right gives another picture |
| One surface or two | One | *`Mono` and `Color` as two structures*: the same functions twice, and a program that moves from the kit's screen to the T-Deck's is rewritten |
| The operations | Text, box, dots; two joins; two alignments | *A cursor, a current color and a current font*: state that a text depends on, which a value does not have. *Circles and curves*: a fifth of programs at the most ("Stages"). *A call that draws one line on the glass*: a picture of lines is a value as every other is, and has single dots too (section 50). *A call for a bar or a graph*: two lines of a program |
| A chip | A function, in one library | *A library for each chip*: a second name in a first program's line. *A record of data for every chip*: the SH1106 already differs in more than data |
| Who holds the screen | One process; messages of the program's type | *An entry of the library with a type of commands*: a second vocabulary beside pictures. *Pictures as messages*: a tree is not sendable |
| `oled` | Goes | *Stays as the text part*: two ways to write a line, and two fonts. *Stays as the SSD1306's library under `screen`*: a second name for what `Screen.create` says |
| LEDs that hold a picture back | One way in the library for both: dots are put, and all are handed over once | *A `show` that hands over nothing and a call that does*: the forgotten second call. *Each rectangle handed over*: a panel's driver is busy until its refresh ends, so a frame with three rectangles would wait three times, and a person would see them come one by one |
| How `Screen.grid` learns of a process that was started again | It does not: each frame sends | *A monitor on the process*: a mailbox and a message of the program's (section 12), for a library that has none. *Asking `Service.whereis` at each frame*: a question in the place of a message, and an address to keep, to save the message where nothing changed |
| `Unexpected` where no process lights the LEDs | The case that a chip has which is not lit, with its sentence made longer by the process | *A case of its own*: one more in every program that names the cases, for a process that by its class's policy is seldom gone for more than a moment |
| `Grid` with a function for one LED | None: `Screen.grid` writes the five rows that `Grid.picture` takes, where they changed | *A function that lights one LED of a picture*: some hundred steps fewer for a frame, and a surface that the owner did not choose (section 37, "A text that moves") |
| LED matrices | Screens of their own making, `Screen.grid` and `Screen.panel`, beside `Grid` and `Strip` (section 46) | *Apart, with `Screen.dot` as the bridge*, as `Strip.draw (panel, fn i => Screen.dot (picture, i mod 64, i div 64))`: a program that animates would have a second set of functions for each, or a second type of thing. *One picture type with `Grid`*: `Grid`'s picture is 25 bits and a message; a panel's frame is its driver's, set a pixel at a call (section 29) |
| What a screen's value remembers | One mark, and no text and no dot | *Nothing*: a color screen's `print` then starts the screen at each call, a quarter of a second and a black glass each time, and a moving picture needs a second value beside the screen. *The last text of `print`*: memory and code in every first program |

## Risks and open questions

1. **Rows of eight is what a beginner meets first on a one-color glass.** A text at row 12 or a bar five dots high is refused, in words that say what to do. Two fields that share a byte, one dot changed alone and a thing that moves down a dot at a time are not made by separate calls: the program builds the strip that holds them and shows it whole. "Alternatives considered" has the alternative and its price.
2. **On an RP2040 no time of a color glass is measured.** A T-Deck Plus shows its picture whole, colors, turn and place, at 40 MHz, so its chip goes on with a run of dots across a raised select, as the sheet has it [D1, 8.6]. The exchange and the glyph are measured with nothing wired; plan row L2.4c measures the two whole pictures against their times. A chip that does not go on needs its run restated by the command that continues a write, at two exchanges a room.
3. **What a real chip does at a cut** is read from the sheets and held against the stand-in alone. The SSD1306's answer that it is lit is known from `oled`'s runs on one module; row L2.3 holds it on the kit's screen, with the supply pulled once and a wire pulled once in a `start` and once in a `show`.
4. **`Screen.tdeck` is seen right on one board**, a T-Deck Plus. The maker notes a first series whose colors differ (section 41); there a wrong figure is one word.
5. **The wait of no length is measured on two ports**, the Pico's and the T-Deck's, where it lasts 0.04 ms. A port whose clock steps in thousandths gains nothing by it, so each is measured with its board. A second part that exchanges on the same bus during a run was not measured: rows L2.3 and L2.4c.
