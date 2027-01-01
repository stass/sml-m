# Letters on a character display

This is the display of two lines of 16 characters that comes in many kits, often called LCD1602, or its larger
sister of four lines of 20, LCD2004. It shows letters and no pictures. The library `lcd` writes on it.

**It has not been tried with a real part.** The library follows the makers' data sheets and was tested against a
display that a program plays. Nobody has looked yet whether its letters can be read at 3.3 V: see
[the wiring](#the-wiring). If you have one, tell us.

**It has to be the sort with four pins,** `GND`, `VCC`, `SDA` and `SCL`, on a small board at its back. A display with
a row of 16 pins and no such board is not for this library.

**These boards run this:** every board with an [I2C bus](i2c.md#the-project-file) but the T-Deck, whose bus takes too
few bytes at a time.

## The program

```sml
fun main {lcd : Lcd.display} = Lcd.print (lcd, "21 C\n28 %")
```

The project file names the library and the two wires:

```toml
libraries = ["lcd"]

[devices]
lcd = { at = "I2C", address = 0x27 }
```

`smlm run` puts it on the board. `21 C` is in the first line and `28 %` in the second, and they stay when the program
has ended.

- **`Lcd.print` makes the whole display the text.** What was there before is gone. `\n` begins the next line.
- **A line that is longer than the display is cut,** where [`Screen.print`](screens.md) goes on in the next one. The
  library does not know how wide yours is, and so nothing has to be said about it: the same program serves both sizes.
- **The call waits for the display**, about a tenth of a second for a text. Where none answers it says one line, such
  as `main: no display answers: look at its four wires, then at its address, mostly 0x27 or 0x3F`, and tries again each
  second until one does. Then the program goes on by itself.
- It has the letters, digits and signs of an English keyboard, and `°` and `µ`, but no `\`. Any other character is a
  full box. The sign `~` is shown as a minus, so `Int.toString ~5` reads `-5`.

[`examples/lcd`](../../examples/lcd/lcd.sml) shows how warm the board's chip is, and needs no other part:

```toml
libraries = ["lcd"]

[devices]
lcd = { at = "I2C", address = 0x27 }
chip = "TEMPERATURE"
```

```sml
fun run (lcd, chip) =
  ( Lcd.print (lcd, "The chip has\n" ^ Int.toString (Temperature.read chip div 1000) ^ " \u00B0C")
  ; Process.sleep (Time.fromSeconds 1)
  ; run (lcd, chip) )

fun main {lcd : Lcd.display, chip : Temperature.sensor} = run (lcd, chip)
```

## The wiring

Unplug the USB cable first.

| Display | Raspberry Pi Pico or Pico 2 |
|---|---|
| `GND` | `GND`, pin 38: right side, third from the top |
| `VCC` | `3V3`, pin 36: right side, fifth from the top |
| `SDA` | `GP4`, pin 6: left side, sixth from the top |
| `SCL` | `GP5`, pin 7: left side, seventh from the top |

**Use `3V3`, never `VBUS`** or another 5 V pin, although many guides and the display's own label say 5 V. The board at
its back pulls `SDA` and `SCL` up to what it is fed. A pin of the Pico bears 3.8 V at the most, and 5 V there can
destroy it.

The top of the Pico is its USB socket. Read the words beside the display's pins before you join them: on some boards
they stand in another order, and a part that gets its power backwards can be destroyed.

**At 3.3 V the letters may be faint.** The chips work at 3.3 V, but the glass wants almost all of it. Run the program
and turn the small screw on the board at the back, slowly and from one end to the other, until you see letters.

If `smlm run` shows no line about the display and you still see no letters at any turn, this display probably needs
5 V. Then it needs a **level shifter** too, a small board that stands in the two wires `SDA` and `SCL`. Without one do
not try 5 V. This is how such a board is joined; we have not tried it:

| Level shifter | Joined to |
|---|---|
| `LV`, and the two wires of the low side | The Pico's `3V3`, and its `GP4` and `GP5` |
| `HV`, and the same two wires of the high side | The Pico's `VBUS`, and the display's `SDA` and `SCL` |
| `GND` | `GND` of the Pico and of the display |

The display's own `VCC` then goes to `VBUS` and no longer to `3V3`. Every other part on the two wires stays on the low
side, with its power from `3V3`.

## Its address

Most of these displays are at `0x27`, and most of the others at `0x3F`. So write `0x27` first. If the program says
that no display answers, and the four wires are right, write `0x3F`.

The largest chip on the board at the back tells it too: `PCF8574T` is `0x27`, and `PCF8574AT` is `0x3F`. Beside it are
three pairs of pads, `A0`, `A1` and `A2`. They are open as the display is sold. A drop of solder over a pair makes the
address less: by 1, by 2 and by 4.

## Other parts on the same wires

A motion sensor, a clock or a small screen can share `SDA` and `SCL` with it. Each has a line of its own in the project
file, with its own address.

Do not write `speed = 400000` in the display's line. Its chip bears 100,000 bits a second, and
[all parts of a bus run at the speed of the slowest](i2c.md#a-faster-bus). That slows a small screen beside it: on a
Pico W one took 14 whole pictures in 3 seconds at that speed, and 23 at the faster one.

## A program with other work

`Lcd.show` tries once and never waits for a display that is not there. It gives `Ok ()`, or an `Err` that the program can
match or say:

```toml
libraries = ["lcd"]

[devices]
lcd = { at = "I2C", address = 0x27 }
```

```sml
fun main {lcd : Lcd.display} =
  case Lcd.show (lcd, "Hello!") of
    Ok () => Log.line "it is there"
  | Err error => Log.line (Lcd.explain error)
```

`Lcd.explain error` is the sentence that `Lcd.print` writes.

It too takes a tenth of a second, and other processes run on meanwhile. Each call starts the display anew,
so one that lost its power, or shows nonsense since a wire was touched, is right again at the next call. A flicker
at each call should not be seen, but nobody has looked yet.

## When it does not work

| What you see | `show` gives | What to look at |
|---|---|---|
| `no display answers: ...` | `Err NoAnswer` | The four wires, then [the address](#its-address) |
| `the display's wires fail: ...` | `Err Bus` | A wire touches another or is held low |
| `the part that answers is no such display: ...` | `Err Unexpected` | Another part on the two wires has this address |
| No line, the light is on, and there are no letters | `Ok ()` | The screw at the back. Then see [the wiring](#the-wiring) about 3.3 V |
| A line of full boxes | | The display has power and was told nothing: the program does not run, or has another address |
| Another sign in the place of `°` or `µ` | `Ok ()` | The display has another set of characters. Its letters and digits are the same |
| Letters that are not yours | `Ok ()` | A board that joins its chip to the display in another order. Tell us what is printed on it |
