# 44 Displays: a picture is a value

## Decisions every reader needs

- **A picture is a value, and every dot of its rectangle has exactly one source.** A text, a box of one color and a picture of dots are pictures; `beside` and `above` set pictures next to each other. Nothing lays one picture over another and nothing is transparent, so what a picture means is a pure function from a place to a color, `Screen.dot`, which a test runs with no device.
- **`Screen.show (screen, x, y, picture)` replaces exactly that rectangle on the glass, and erases nothing first.** No dot is ever dark between its old color and its new one, so nothing flickers, by construction and not by care. A value that changes is the same field shown again, and alignment is a picture of a stated width.
- **One surface for a small screen of one color and for a color screen that is too large for a frame.** The chip of a color screen holds the only copy of what is on it: the program has no frame, at any size. The chip of a one-color screen packs eight dots into a byte, which a picture that begins at any row shares with its neighbors, so the library keeps its copy of them, 1,024 bytes for 128 by 64 dots, in the heap of the process that started the screen. That is a stated cost and no second model: the program's calls and what it sees are the same.
- **Nothing is native, and the library adds no byte to any firmware.** It is written in the language over `I2c`, `Spi` and `Pin`. The dearest leg that was measured, moving bytes from an array into a lent room, does not exist for a color screen, where every byte comes from an immutable value by the builder's own copy, and is one kilobyte at the most for a one-color screen.
- **A chip is data.** `Screen.ssd1306` and `Screen.st7789` make a panel of the devices that the program holds; the next chip of either family is a record of bytes and numbers, in a program or a library, and no C.
- **Four fonts of fixed cells come with it**, from Spleen under the BSD-2-Clause license, named `small`, `medium`, `large` and `digits`. Text is UTF-8, the degree sign is in every one, and a font that no entry reaches costs no byte.
- **One process holds the screen**, as it holds any device, and another process sends it a message of the program's own type. The library has no process, no entry and no mailbox.
- **`oled` goes, and `screen` is what a program names.** Its four lines of text are `Screen.text` in the font `medium` or `large`. `Grid` and the LED panels stay apart, and `Screen.dot` is the bridge where a panel is to show a text.

## Context and requirements

The owner asked on 28 December 2026 for "a good design for us for something small, i.e. not lvgl level", and said "we need something of our own" (section 20). The library `oled`, four lines of text on one chip, was the stand-in until this section.

Two studies of that day carry the design: what CircuitPython, MicroPython, Arduino's libraries, U8g2, TFT_eSPI, Espruino, TinyGo and embedded-graphics ship and what their users draw, and what this language, its buses and its engine can carry (`records:research/2026-12-28-small-displays@171dd51`, `survey.md` and `ours.md`; "the survey" and "the costs study" below). What the design takes from them:

- **People draw text.** In 49 sketches of a beginners' site 40 draw text alone. Everywhere the core is: clear, a text at a place in a size and a color, a filled rectangle; then pictures; where alignment is one call two thirds use it, and 42% of CircuitPython's guides change a text in place. Lines, circles and single dots are each used by a fifth at the most; arcs, clipping and scrolling by nobody (survey, 3).
- **A frame decides everything, and a hidden one leaks.** 128 by 64 dots of one bit are 1,024 bytes and fit everywhere. 320 by 240 at 16 bits are 153,600 bytes: more than a micro:bit leaves a program, and all but 4 KB of what a Pico leaves (costs study, 2). Libraries that give both kinds one surface over a frame on one and none on the other behave differently on the two, and their users meet it (survey, 1.3, 1.4).
- **Flicker has one cause**: erasing, then drawing, on a screen that shows both steps. A text sent with its background in one pass needs no memory and has none, on the condition that the boxes of its characters do not overlap (survey, 5).
- **A retained scene costs most and is regretted most**: CircuitPython replaced the renderer of its scene after some eight years on the chips that can pay for the new one (survey, 1.1).
- **In this language drawing by bytes is fast enough and moving an array is not.** A build step that puts one element of an array into a lent room costs 431 modeled cycles of an RP2040 for a byte, and the builder's copy of an immutable `bytes` value 31. A picture of 40 glyphs, two lines and a rectangle on 128 by 64 dots is about 7 ms of drawing by bytes; a whole color frame from an array is 156 to 316 ms before the wire (costs study, 3 and 4).
- **A room is lent only while nothing of its part is on the wire** (section 38), so computing and sending add up, and what a library does between two exchanges of a run counts as much as the bytes.

What the section must give, in the owner's order: a first program that a beginner reads and understands, shorter than MicroPython's and CircuitPython's for the same; one way to do a thing, in section 37's vocabulary; memory only for what a program names; speed on bytecode, with native code only where a measurement shows what breaks without it; and nothing that a small library does not need. The screens that it is judged on are the owner's two: a kit's SSD1306 of 128 by 64 dots on I2C [F22], and the T-Deck's ST7789 of 320 by 240 on the SPI bus that the board's radio and card share (section 41).

## Overview

### The first program

The chip's temperature in large letters, once a second, on a Raspberry Pi Pico.

```toml
libraries = ["screen"]

[devices]
sensor = "TEMPERATURE"
wires = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
fun tenths t =
  (if t < 0 then "-" else "") ^ Int.toString (abs t div 1000) ^ "." ^ Int.toString (abs t mod 1000 div 100)

(* A field as wide as the glass, so a shorter text leaves nothing of a longer one. *)
fun reading (screen, sensor) =
  Screen.left (Screen.width screen, Screen.text (Screen.large, tenths (Temperature.read sensor) ^ " \u00B0C"))

fun run (screen, sensor) =
  case Screen.show (screen, 0, 0, reading (screen, sensor)) of
    Ok () => (Process.sleep (Time.fromSeconds 1); run (screen, sensor))
  | Err _ => ()                         (* the screen does not answer: the process ends *)

fun main ({sensor : Temperature.sensor, wires : I2c.device}, _) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => run (screen, sensor)
  | Err _ => ()
```

MicroPython's program for the same, on the same board, and CircuitPython's, shortened from its driver's own example (survey, 1.1 and 1.2; neither was run):

```python
from machine import Pin, I2C, ADC
import ssd1306, time
i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=400000)
display = ssd1306.SSD1306_I2C(128, 64, i2c)
sensor = ADC(4)
while True:
    volts = sensor.read_u16() * 3.3 / 65535
    display.fill(0)
    display.text("%.1f C" % (27 - (volts - 0.706) / 0.001721), 0, 0, 1)
    display.show()
    time.sleep(1)
```

```python
import board, displayio, terminalio, microcontroller, time
import adafruit_displayio_ssd1306
from i2cdisplaybus import I2CDisplayBus
from adafruit_display_text import label
displayio.release_displays()
bus = I2CDisplayBus(board.I2C(), device_address=0x3C)
display = adafruit_displayio_ssd1306.SSD1306(bus, width=128, height=64)
group = displayio.Group()
display.root_group = group
text = label.Label(terminalio.FONT, text="", scale=3, x=0, y=24)
group.append(text)
while True:
    text.text = "%.1f C" % microcontroller.cpu.temperature
    time.sleep(1)
```

MicroPython's letters are 8 dots high, with no other size and no degree sign, and its program clears and sends all 1,024 bytes each time. CircuitPython's has a scene of three objects before the first letter, and its large letters are small ones drawn three times as large. Neither says what happens when the screen does not answer: both stop with an exception.

### Pictures

| Function | Gives |
|---|---|
| `Screen.text : font * string -> picture` | One line of text: a cell of the font for each character |
| `Screen.box : int * int * u32 -> picture` | A width and a height in dots, in one color |
| `Screen.picture : string list -> picture` | Rows from the top, each of `1` for a dot in ink and `0` for one in paper, as `Grid.picture` takes them. Rows of unequal length or another character are a fault, which stops the build where the picture is a top-level value (section 4) |
| `Screen.beside : picture list -> picture` | The pictures from left to right, their tops in one line |
| `Screen.above : picture list -> picture` | The pictures from the top down, their left edges in one line |
| `Screen.left`, `center`, `right : int * picture -> picture` | A field of that width with the picture at that side of it, and paper beside it. A picture wider than the field is cut at the far side |
| `Screen.tint : u32 * u32 * picture -> picture` | The picture with its texts and dots in that ink on that paper. Without it ink is white and paper black. Boxes keep their own color |
| `Screen.size : picture -> int * int` | Its width and height in dots |
| `Screen.dot : picture * int * int -> u32` | The color of the dot at a place from its left top corner: what the picture means |

All are pure, and a picture is an immutable value of an abstract type, built of a few words for each part. Where the parts of `beside` or `above` differ in height or width, the shorter one is continued in paper, so a picture is always a full rectangle.

**Why tiling and nothing over it.** With one source for each dot, a picture can be sent in one pass in the order in which a chip takes it, with no frame to compose it in, no order of layers, no dirty rectangles to merge and no background color that a font may or may not honor: the cases that the surveyed libraries handle one by one do not arise. What people do draw comes out of the two joins. Alignment is `right (width, picture)`. A bar is two boxes beside each other. A graph is a column for each reading. A text on a colored panel is a tint. Clearing is a box. A program that wants a moving thing over a background wants a library that composes, and this is not it ("Stages").

### Showing

| Function | When it returns |
|---|---|
| `Screen.start : panel -> (screen, error) result` | `Ok`: the chip is set up, whatever an earlier program left in it, every dot is dark, and the screen is on. It is dark from its first byte until its memory is cleared, so no noise is seen. `Err`: as below |
| `Screen.show : screen * int * int * picture -> (unit, error) result` | `Ok`: the dots of the picture are on the glass, its left top corner at that place, and no other dot has changed. What lies beyond an edge of the glass is not sent and not computed. It waits for each exchange of its run, as section 37's libraries wait |
| `Screen.clear : screen -> (unit, error) result` | `show` of a black box of the glass's size |
| `Screen.width`, `Screen.height : screen -> int` | The glass's size in dots, as it is turned |

`error` is `Registers.error`, replicated: `NoAnswer`, `Bus`, `Unexpected` (section 37). After an `Err` the program starts the screen again, as for every part.

**A picture arrives in one pass.** `show` states one window of the chip's memory, the picture's rectangle cut to the glass, and sends its dots in the chip's order. While it runs, the glass shows the new picture up to some column and the old one beyond: a moving edge inside the rectangle, never a blank. A process that is preempted or ended in the midst leaves that edge where it was. Nothing is synchronized with the glass's own refresh.

**Both kinds take a picture column by column.** A one-color chip's byte is eight dots of a column, and an ST7789 counts its memory in either direction on request [D1, 9.1.28]. So a font's bits lie in the image once, in the one order that both kinds are sent in, and a glyph is copied and never turned at run time.

**A one-color screen.** `show` puts the picture's dots into the library's copy and sends the columns and the rows of bytes that the picture touched, each byte once. The copy is what lets a picture begin at any row: the other dots of a byte that it shares come from there. After every `Ok` the copy and the chip's memory are equal. A last exchange asks the chip whether it is lit, since a chip that lost its power takes every byte and shows none: that is `Err Unexpected`.

**A color screen.** `show` states the window in five short exchanges, since the level of the data or command line holds for a whole exchange (section 38), and then sends the dots, 16 bits each, a room at a time. The select rises after every exchange; the chip waits and goes on with the picture where it paused [D1, 8.6], so a run needs no held select, and an exchange of the radio's on the same bus between two of the screen's harms neither. Nothing on SPI says that a part is there, so a color screen that is absent or unpowered answers `Ok` to everything, and its page says so.

**The wait between two exchanges of a run** is a sleep and a question, repeated, with no mailbox, as section 37 has it. An exchange of a room at a display's clock is over in 0.13 to 0.74 ms, so a sleep of a thousandth of a second is the larger part of a picture's time (a measured exchange awaited so takes 1.25 ms where its wire time is 0.3: `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@30cabec`). The library therefore sleeps for no length, which lets every other process run and returns at the next reading of the clock, where plan row L2.1 shows that this ends within an exchange's own time; else it sleeps a thousandth. This is the one figure of the design that a measurement sets before any code ("Risks").

**A device's room.** The library sends 31 bytes of a picture in an exchange on I2C and 256 on SPI, the rooms that every board's entries have (sections 13 and 38). No operation that answers a room is added for it: no board has another figure, and one that had a smaller room would be found by the library's tests on that board, not by a program (tracker `i2c_room`).

### Color

A color is the Basis's `u32` of 24 bits (section 29), and `Color.rgb` makes one. A color screen takes the upper five, six and five bits of red, green and blue. A one-color screen lights a dot whose red, green or blue is 128 or more, so white, yellow and a strong blue are lit, black and a dark blue paper are dark, and a program that tints its text for a color screen reads the same on a one-color one. The conversion is made once for each part of a picture, never for each dot.

### Fonts

| Name | Cell | Characters | Bytes in an image that uses it |
|---|---|---|---|
| `Screen.small` | 5 by 8 | Printing ASCII and five signs of readings: degree, plus or minus, micro, squared, cubed | 500 |
| `Screen.medium` | 8 by 16 | The same | 1,600 |
| `Screen.large` | 16 by 32 | The same | 6,400 |
| `Screen.digits` | 32 by 64 | The digits, the space and `. , : - + %` and the degree sign | 4,608 |

The source is Spleen 2.3.0 [D2], whose license is this project's own, BSD-2-Clause: one family from 5 by 8 to 32 by 64, with the degree sign in every size. It is imported whole with its notice and an `ORIGIN.md`, and the build makes the library's four values from its files. A product that ships a firmware with these fonts owes Spleen's notice in its documents, as it owes SMLMicro's. Left aside: X11's fixed fonts, public domain, whose largest is 10 by 20; Terminus, whose license asks for a renamed font and its text beside it; every font taken from GNU FreeFont, and U8g2's collection, whose terms differ from font to font (survey, 6).

A text is UTF-8, as every `string` is (section 4). A character that the font lacks is the font's empty box, one for a character. No byte of a text moves a place or ends a line. Cells are fixed, so the boxes of two characters never overlap, which is the condition of a text that is sent in one pass with its paper.

**A font is a value** of a cell's size, the characters it holds and a bit for each dot, and a program names it in the call. A person adds one as a value of the program's own or as a library of the project (section 37), made by `Screen.font` from rows of `0` and `1` or written by the converter of "Stages". Until that stage a sign that the fonts lack is a `Screen.picture` set `beside` the text.

### Chips, glass and wires

| Panel | Is handed | Notes |
|---|---|---|
| `Screen.ssd1306 : I2c.device -> panel` | The part's line, with `speed = 400000` where every part of the bus bears it (section 13) | 128 by 64 dots |
| `Screen.st7789 : glass * {bus : Spi.device, command : Pin.output} -> panel` | The part's line with its select, `rate` and `mode`; the data or command line as an output with `end = "hold"` | A `glass` is plain data: the size, where the glass lies in the chip's memory, how it is turned in quarter turns, whether its colors are inverted and whether red and blue are exchanged. The library has a value for each glass that ran on a board, the first `Screen.tdeck` |

**The next chip is data.** Chips of the SSD1306's family differ in the bytes that set them up, in the width of their memory and in where the glass begins in it (an SH1106 has 132 columns, and the glass begins at the third). Chips of the ST7789's family, the ILI9341, GC9A01 and ST7735 among them, share the commands of a window and differ in the same three things. So inside the library each chip is a record that its family's one function takes. The stage that adds chips puts those two functions into the signature, and a person then writes a chip's record in a program, from its sheet; one that ran on a board joins the library, with its page. A panel carries the function that draws for its family, so a program that names one family has no code of the other (section 37, "Unused code is never emitted").

**The lines beside the bus are the program's devices.** The data or command line is set by the library, only inside the callbacks of the screen's own exchanges, which is section 38's rule and the one place in the library where a pin is set. The backlight is a `Pin.output` or a `Pwm.output` that the program sets itself, after `start`, with the end that its line states. A reset line is wired to the supply or is a pin that the program pulses before `start`: `start` resets the chip by command and waits the times that its sheet asks [D1, 9.1.2], so no board needs the line.

**A shared bus needs nothing here.** Each part has its select, the bus's driver alone moves it, and holders take turns of one exchange (section 38). On the T-Deck the screen's process and the radio's each hold their own part.

### Processes

A screen is held by the process whose entry's record has its devices (section 13), and the started `screen` holds them, so it cannot be sent. Where a second process has something to show, it sends the holder a message of a type that the program declares, such as a temperature, and the holder makes the picture: a picture is a tree, which is not sendable, and a message is 64 bytes unless the class states more (section 12). The library ships no entry and no type of commands: a text, a place and a font in a message would be a second vocabulary beside the pictures, and whoever writes the holder knows what its screen shows. A program of one process needs none of this.

### The programs

Each is whole with its project file; `tenths` is the first program's. The T-Deck's entries are those of "Questions for the owner".

**The same reading on the T-Deck's color screen.** `reading` and `run` are the first program's, word for word.

```toml
libraries = ["screen"]

[devices]
sensor = "TEMPERATURE"
lcd = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }
command = { at = "SCREEN_DC", end = "hold" }
light = { at = "BACKLIGHT", end = "low" }
```

```sml
fun main ({sensor : Temperature.sensor, lcd : Spi.device, command : Pin.output, light : Pin.output}, _) =
  case Screen.start (Screen.st7789 (Screen.tdeck, {bus = lcd, command = command})) of
    Ok screen => (Pin.set (light, true); run (screen, sensor))
  | Err _ => ()
```

**A value that changes ten times a second.** A stopwatch in tenths of a second. The field is 64 dots wide and is replaced whole each time, so nothing flickers and no digit of a longer number stays.

```sml
datatype message = Tick

fun count (screen, inbox, n) =
  case Process.receive inbox of
    Tick =>
      case Screen.show (screen, 32, 24, Screen.right (64, Screen.text (Screen.medium, tenths (n * 100)))) of
        Ok () => count (screen, inbox, n + 1)
      | Err _ => ()

fun main ({wires : I2c.device}, inbox) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => (Process.sendEvery (inbox, Time.fromMilliseconds 100, Tick); count (screen, inbox, 0))
  | Err _ => ()
```

**A graph of the last readings, and a bar.** A knob's last 64 readings as columns, the newest at the right, and the newest as a bar below them. The project file adds `knob = "GP26"`.

```sml
val white = Color.rgb (255, 255, 255)
val black = Color.rgb (0, 0, 0)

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
    | Err _ => ()
  end

fun main ({wires : I2c.device, knob : Analog.input}, _) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => follow (screen, knob, [])
  | Err _ => ()
```

**A picture.** One that is typed is a value of the program. One from a file is a library that the converter of "Stages" writes into the project, `logo/logo.sml`, which gives `Logo.picture`; the project file names it as any library, `libraries = ["screen", "logo"]`. A board has no files, so a file is read when the program is built and never when it runs.

```sml
val heart = Screen.picture ["0110110",
                            "1111111",
                            "1111111",
                            "0111110",
                            "0011100",
                            "0001000"]

fun main ({wires : I2c.device}, _) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen =>
      ( ignore (Screen.show (screen, 32, 0, Logo.picture))
      ; ignore (Screen.show (screen, 104, 28, heart)) )      (* a screen that fails here stays as it is *)
  | Err _ => ()
```

**Two processes.** One reads a DHT11, which takes its time and may fail; the other holds the screen. A reading that finds the screen's mailbox full is dropped, and the next one replaces it.

```toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
wires = { at = "I2C", address = 0x3C, speed = 400000 }

[[process]]
entry = "main"

[[process]]
entry = "display"
name = "display"
heap_space_bytes = 4096
```

```sml
datatype reading = Temperature of int | Humidity of int | NoSensor

fun line reading =
  case reading of
    Temperature t => (0, tenths t ^ " \u00B0C")
  | Humidity h => (32, Int.toString (h div 1000) ^ " %")
  | NoSensor => (0, "no sensor")

(* Shows each reading on its line, and returns when the screen fails. *)
fun serve (screen, inbox) =
  let val (y, words) = line (Process.receive inbox) in
    case Screen.show (screen, 0, y, Screen.left (Screen.width screen, Screen.text (Screen.medium, words))) of
      Ok () => serve (screen, inbox)
    | Err _ => ()
  end

fun display ({wires : I2c.device}, inbox) =
  ( case Screen.start (Screen.ssd1306 wires) of
      Ok screen => serve (screen, inbox)
    | Err _ => Process.sleep (Time.fromSeconds 1)
  ; display ({wires = wires}, inbox) )

fun measure climate =
  ( case Dht11.read climate of
      Ok {temperature, humidity} =>
        ( ignore (Service.send (Services.display, Temperature temperature))
        ; ignore (Service.send (Services.display, Humidity humidity)) )
    | Err _ => ignore (Service.send (Services.display, NoSensor))
  ; Process.sleep (Time.fromSeconds 2)
  ; measure climate )

fun main ({climate : Pulse.line}, _) = measure climate
```

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| Every dot of a picture has one source | The type is abstract and its functions only tile; none takes a place inside another picture | A function that lays one picture over another | `Screen.dot` answers for every place of every test picture; no such function is in the signature |
| A `show` writes each dot of its rectangle once and no dot outside it | The window is the rectangle cut to the glass, and the run has exactly its dots; on a one-color screen the other bits of a shared byte come from the copy | An erase before the run; a window larger than the picture | The stand-in chip counts the writes of each dot |
| After every `Ok` of a one-color screen, the library's copy equals the chip's memory | Both take the same bytes in the same call, and `start` clears both | A copy that is changed and not sent, or sent and not changed | After every call of a test, the stand-in's memory equals what the pictures shown so far mean |
| The data or command line changes only between two exchanges of the screen | One function of the library sets it, inside the callback of the exchange that it qualifies (section 38) | A set outside a callback | The stand-in records the line's level at each byte |
| What a `show` computes is bounded by the glass, never by the picture | The rectangle is cut before any dot is made | A text of a thousand characters from a phone that costs a thousand glyphs | A counting test of the steps of such a text |
| A program pays for the font and the family that it names | A font and a family's drawing are reached only through the value that names them (section 37) | A `show` that chooses the family by a case over both | The images of the tests below |

## Failure handling

- **A part that does not answer, a failed bus, a chip that lost its power** are the three cases of `error`, from `start`, `show` and `clear`. The glass and a one-color screen's copy may then differ, and the one answer is to start again, which the examples do or decline by ending.
- **A color screen cannot say that it is absent** ("Showing").
- **A holder that ends in the midst of a picture** leaves the glass as far as the picture came. Its devices go to the ends that their lines state (section 13): the exchange on the wire is finished whole, the data or command line holds, and a backlight with `end = "low"` goes dark. The next holder's `start` sets the chip up again from whatever it was left in.
- **Faults, at the library's own line** (section 37): the rows of a `Screen.picture` that are no rectangle of `0` and `1`; a `glass` whose turn is no quarter turn or whose size its chip's memory does not hold; a room smaller than every board's. Sizes below zero count as zero, and a place beyond the glass shows nothing: outputs are held to their range.
- **The library adds no refusal of the build and no diagnostic.** A program that still names `oled` gets the build's words for a library that is not there.

## Security

The library is a program's own code: compiled, verified and run as any, with no instruction, kind, image section or primitive of its own, so the verifier and the loader meet nothing that they did not meet before, and a hostile image gains no step that a program without the library lacks. What it sends reaches only the devices that its process holds. A text may come from a phone or a radio: it is validated UTF-8 before it is a `string`, no byte of it is a command to the library, and its cost is bounded by the glass. A font or a picture of a program is a constant of its image, read through bounds-checked views as any `bytes` is; `Screen.font` checks that its bits fit its cell and its characters when it makes the value. The converter of "Stages" reads files of a person's computer, which are untrusted input, and lands with a fuzz target.

## What is native

Nothing. Each alternative was held against what would break without it.

| Route | What it would give | Why it lost |
|---|---|---|
| None, with the builder's copy of a `bytes` view as the only fast move (chosen) | 31 modeled cycles a byte for runs of one color and for glyphs through a table of sixteen ready runs | The fallback is named below, and plan row L2.1 measures what would call for it |
| A kind whose driver holds a frame and draws, as the LED panel's | No exchange for each room; drawing in C | 153,600 bytes of place for the T-Deck's glass, which a micro:bit cannot give; a part and not a unit of a chip, and speed is no ground for a kind (section 37); C in every port; the evaluator meets a stand-in, so dots are compared only against a second model of the drawing |
| A row of the kernel family (section 22) | Drawing into the program's arrays in C, with the body in the language as the oracle | It draws into an array, and the array is then moved at the dearest price; no row takes an offset or a count; the family's first slice is unbuilt |
| An instruction of its own | Anything | Some 1,600 lines of runtime and 264 bytes of an RP2040's SRAM for the last one (costs study, 5), in every firmware, for every program |

**Fuel.** No step is new, so no price is. Every step of a `show` is an instruction of the table at its price; its longest is one chunk of the builder's copy, 32 bytes for 12 units (`spec/isa`). A `show` is preempted between any two steps and costs fuel in proportion to the bytes it sends, from its own app's share. **The evaluator** runs the library's source over the same stand-in chips as the compiled program, so the differential suite compares every byte sent, at every stop and with a collection at every reservation, with nothing of the library's own.

**If the measurement shows a leg that only native code shortens**, two routes are named, each generic: a field of the builder that expands bits through two values into the open build, in chunks as the copy is, for a glyph's leg; and a longer run of one room's content in the SPI kind (section 38), for the exchanges of a whole glass in one color. Neither is designed here, and neither is a kind that draws.

## Verification

Each test stands over the stand-in chips that the runners have by their sheets, the SSD1306's [F22] and one of the ST7789 [D1], in the evaluator and compiled. Each has a seeded fault that it must catch.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Meaning | For pictures of every function, nested, at places inside, across each edge and at rows that share a byte: every dot in the stand-in's memory is `Screen.dot`'s color for it, in the chip's bits, and every dot outside the rectangle is as before | A `beside` that begins its second part one column early; a glyph whose top row is dropped |
| One pass | The stand-in saw each dot of the rectangle once | A `show` that clears its rectangle first |
| A changed value | A shorter text shown in the field of a longer one leaves no dot of the longer | `right` that adds no paper |
| Text | A degree sign of two bytes is one glyph; a character that the font lacks is one box | A text read byte by byte |
| Color | Known colors give their 16 bits, and a dark blue and a white their bit | Red and blue exchanged; a threshold at zero |
| Failures | An unplugged part, a failed bus and a chip that lost its power answer their three cases, and `start` then works | An exchange whose refusal is ignored |
| The lines | The data or command level never changes under a byte; another part's exchange between two of a run leaves the picture whole | The line set before the exchange's callback |
| Counting | The table of "Costs": exchanges and bytes of each example's `show`; no object left in the heap by a `show`; the region's bytes; the steps of a glyph and of a byte moved, each under its figure; the steps of a text far wider than the glass | A window stated for each glyph; a picture kept by the screen's value |
| What a program pays | A program that names `screen` and calls nothing builds the image that it builds without the line, byte for byte; one that uses `medium` has no byte of `large`; one that starts an SSD1306 has no code of the color family | A `show` that matches on the family |
| On the glass, by eye | Every character of each font, the four edges, the stopwatch without flicker, on the owner's two screens | None: a person looks |

## Costs

**What the figures stand on.** Measured on a board: an I2C exchange awaited by a sleep of a thousandth takes 1.25 ms at 400 kHz where its wire time is 0.3 ms (Pico WH, `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@30cabec`); a room on SPI takes 9.5 periods a byte in mode 0 and some 40 microseconds beside its wire time at 15.6 MHz (tracker `spi_unmeasured`). Modeled, as cycles of an RP2040 with flash misses left out, up to a tenth short of a board (costs study, head): 431 cycles for a byte moved from an array into a room, 31 for a byte of a `bytes` value, 5,250 for a glyph of 8 by 16 put into bytes at a byte's edge and 12,100 at any row, about 0.9 ms for the 256 bytes of such a glyph in 16-bit color made dot by dot. Everything else below is computed from these. The micro:bit's and the T-Deck's computing are not modeled; their wire and their counts are the table's.

**Time**, on a Pico. "Whole" runs from waits that cost nothing to each exchange awaited by a sleep of a thousandth; plan row L2.1 says where between the two a board is.

| What is shown | Bytes, exchanges (computed) | Wire (computed) | Computing (from modeled parts) | Whole | A second |
|---|---|---|---|---|---|
| SSD1306 on I2C at 400 kHz: the reading in `large` across the glass, 128 by 32 | 512, 19 | 12.5 ms | 3 ms | 16 to 34 ms | 29 to 62 |
| A changed value, `medium`, a field of eight characters | 128, 7 | 3.4 ms | 0.8 ms | 4 to 11 ms | 90 to 250 |
| The graph and the bar, 128 by 48 | 768, 27 | 18.7 ms | 5.3 ms | 24 to 51 ms | 19 to 41 |
| A picture of 64 by 64 | 512, 19 | 12.5 ms | 3.1 ms | 16 to 34 ms | 29 to 62 |
| The whole glass | 1,024, 36 | 24.8 ms | 3.5 ms | 28 to 64 ms | 15 to 35 |
| ST7789 on SPI at 15.6 MHz, mode 0: the reading in `large` in a field of eight characters | 8,192, 37 | 6.5 ms | 29 ms at the most | 36 to 73 ms | 13 to 27 |
| A changed value, `medium`, eight characters | 2,048, 13 | 1.8 ms | 7.2 ms at the most | 9 to 22 ms | 45 to 110 |
| The graph and the bar, 128 by 48 | 12,288, 53 | 9.6 ms | 4 ms | 14 to 67 ms | 15 to 70 |
| The whole glass of 320 by 240 in one color | 153,600, 605 | 118 ms | 48 ms | 0.17 to 0.77 s | 1 to 6 |

The T-Deck's chip sends the whole glass in 31 ms of wire at 40 MHz by arithmetic, a clock that its port has not set, and its 605 exchanges cost what the Pico's do where each is awaited by a sleep. The color screen's computing is the dot-by-dot figure, a ceiling: the table of sixteen ready runs replaces eight steps a dot by two copies for eight dots, which row L2.1 measures. On a micro:bit an SPI room takes 0.38 ms at its 8 MHz (`records:measurements/2026-12-28-spi-on-the-microbit.md@171dd51`), so a whole color glass of 240 by 240 is 0.17 s of wire: text and small fields, and no more.

**Memory.**

| What | Bytes | How known | Held by |
|---|---|---|---|
| A one-color screen's copy | 1,024 and an array's header, in the holder's heap, from `start` on | Computed | Counting: the objects that `start` leaves |
| A color screen's frame | None, on every board | By construction | Counting: the objects that `start` leaves |
| While a picture is shown | A region of under 512 bytes, given back at the return: the bytes of a window, a table of sixteen runs, a run of one color | A bound of this design | Counting: the region's high mark |
| A picture's value | A text: about 16 bytes and its string. The graph of 64 columns: about 5 KB, garbage after its `show` | Estimated from object sizes | Counting: the objects of each example's picture |
| A device's place | An SPI part 320 bytes; an I2C part as section 13 states | Linked, on the KB2040 (tracker `spi_unmeasured`) | The boards' memory figures |
| Fonts in the image | 500, 1,600, 6,400 and 4,608, each only where it is used | Computed from the cells | The images of "What a program pays" |
| The library's code in the image | Not known before it is built | | The size report of each example |
| Any firmware | 0 | By construction | The firmwares' link maps are unchanged |
| A process for the screen, as the last example's | About 7 KB with a heap of 4,096 | Computed by section 37's arithmetic for `Grid`'s | The loader's figure for the example |

A Pico leaves a program 166,736 to 171,800 bytes and a micro:bit 87,384 to 112,984 (costs study, 2); what the T-Deck's chip leaves is not sized (tracker `esp32_s3_arena_unsized`).

## Stages

- **The first version** is what the owner's small screen needs: pictures, the four fonts, `Screen.ssd1306`, `start`, `show`, `clear`, the one-color drawing, and the examples and page that `oled`'s were. It replaces `oled`.
- **The second** is the color family: `Screen.st7789`, a `glass`, the T-Deck's three entries (section 41) and its page.
- **Next, each when a program asks**: more chips as data, each after a board (SH1106, 128 by 32, ILI9341, GC9A01, ST7735); `Screen.font` and a converter that writes a font or a picture from a file as a library of the project, with its home and its formats decided then; a picture of dots made by a function of the place, for a line, a circle or a curve; pictures of a few colors; characters of their own widths, as long as their boxes do not overlap; a text twice as large.
- **Never in this library**: a frame for a color screen; a scene that is kept and redrawn; layers, transparency and blending; widgets and layout; fonts of outlines or of gray; decoding a compressed picture on a board; a moving whole picture on a color screen. A program that needs these needs another library, which may stand beside this one on the same kinds. Electronic paper, whose glass takes two seconds, and touch are parts of their own.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| The drawing model | Pictures that tile, shown in one pass | *A frame in the program, sent whole or by its changed box*: right for 1,024 bytes and impossible for 153,600 on two of three boards; from an array it is the dearest leg; two models or a leak. *Drawing straight to the glass with a transparent text*: the flicker that every such library's users report. *A page loop that runs the drawing once for each strip*: a value makes it safe, since each strip sees the same picture, but it sends the whole glass for one changed digit, 25 ms of wire on I2C and 118 on SPI. *A scene that is kept*: memory for each object, hidden costs, merging of rectangles; the survey's most regretted |
| One surface or two | One | *`Mono` and `Color` as two structures*: the same nine functions twice, and a program that moves from the kit's screen to the T-Deck's is rewritten. The difference that is real is a kilobyte and is stated |
| The operations | Text, box, dots; two joins; three alignments; a tint | *A cursor, a current color and a current font*: state that a text depends on, which a value does not have. *Lines, circles and single dots*: a fifth of programs at the most; a picture from a function serves all three ("Stages"). *A call for a bar or a graph*: two lines of a program |
| Color on a one-color screen | Lit from 128 in any part | *Every color but black lit*: a tinted text on a dark paper becomes a full rectangle |
| A chip | Data, in one library | *A library for each chip*: a second name in a first program's `libraries` line, for a record of bytes. *A kind*: nothing of a chip's unit is needed beyond the bus |
| Who holds the screen | One process; messages of the program's type | *An entry of the library with a type of commands*: a second vocabulary beside pictures. *Pictures as messages*: a tree is not sendable, and a frame is 4 to 600 messages |
| `oled` | Goes | *Stays as the text part*: two ways to write a line, and two fonts. *Stays as the one-color chip's library under `screen`*: a second name for what `Screen.ssd1306` says |
| LED matrices | Apart | *One picture type*: `Grid`'s picture is 25 bits and a message; a panel's frame is its driver's, set a pixel at a call (section 29). `Strip.draw (panel, fn i => Screen.dot (picture, i mod 64, i div 64))` shows a text on a panel with nothing shared but that function |

## Risks and open questions

1. **The first measurement, plan row L2.1, can prove the color half wrong.** The design sends a color picture through the bus kind's rooms of 256 bytes. It holds if an exchange of a run costs under half a thousandth of a second beside its wire time, with a wait that lets other processes run: a changed value then takes 9 to 15 ms and the whole glass under half a second. It is wrong for color if no such wait brings an exchange under 1.5 ms beside its wire: the whole glass then passes a second and a field of large digits nears a tenth of one, and color needs a run that the bus's driver sends by itself, which is section 38's to design and not a library's. The same row holds the one-color half to the owner's screen: the whole glass in under 70 ms and a changed value in under 15.
2. **The glyph's leg in color is modeled dot by dot, and the copies of ready runs that are to replace it are not modeled.** Row L2.1 measures both; the dot-by-dot figure already fits the examples.
3. **The ST7789's pause across a raised select is read from its sheet [D1, 8.6] and seen on no board**, and the T-Deck's chip may be a variant of it. A chip that does not go on needs its run restated by the command that continues a write, at two exchanges a room.
4. **`Screen.tdeck`'s turn, inversion and order of colors are unread, and so is what a steady high level does to the T-Deck's backlight**, whose driver counts pulses (section 41). The maker's example and the board's first run are their source.
5. **A picture is built for each `show`.** The graph's 5 KB a picture is 25 KB a second of garbage at five pictures a second, which the collector takes in its stride on a heap of 84 KB and not on one of 4 KB. The guide says where a process that draws graphs states its heap.

### Questions for the owner

Each is an `asks` of its tracker item.

1. **The names** (`screen_names`). The library `screen`; `Screen.start`, `show`, `clear`, `width`, `height`; `text`, `box`, `picture`, `beside`, `above`, `left`, `center`, `right`, `tint`, `size`, `dot`; the fonts `small`, `medium`, `large`, `digits`; the panels `Screen.ssd1306` and `Screen.st7789`. Recommended: as they are. `display` is the other word for the library; it is longer, and `screen` is what the kit's page already calls the part.
2. **`oled` goes** (`screen_replaces_oled`). The library of 28 December 2026 and its three functions leave with the first version of `screen`, and `examples/screen` and its page are rewritten. Recommended: yes; nothing was released.
3. **The scope of 0.1** (`screen_in_the_first_release`). Recommended: the first version is in 0.1 in `oled`'s place; the color family runs beside 0.1 with the T-Deck, as that board does.
4. **The fonts' license** (`screen_fonts_from_spleen`). Spleen 2.3.0, BSD-2-Clause, imported whole with its notice. Recommended: yes. The other choice is X11's fixed fonts, public domain, with no notice owed and no size above 10 by 20.
5. **The T-Deck's three entries** (`tdeck_screen_entries`). `SCREEN_CS`, the screen's select as a part's; `SCREEN_DC`, its data or command line; `BACKLIGHT`, an output that is on at full while it is high. Recommended: these, beside `RADIO_CS` and its neighbors (tracker `tdeck_names`).
