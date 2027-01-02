# How bright it is, by a micro:bit's LEDs

The LEDs of a BBC micro:bit V2 also feel light. This program is a night light: all 25 LEDs are on while the room is dark.

```toml
# On a BBC micro:bit V2, whose LEDs these are.  Nothing is wired.
libraries = ["grid"]

# The LEDs: a row lights those of its LEDs whose column is low.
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

# The program, which starts in the function main.
[[process]]
entry = "main"

# The process that lights the rows in turn, and measures the light between two rounds.
[[process]]
entry = "Grid.scanWithLight"
name = "screen"
heap_space_bytes = 2048
```

```sml
(* The LEDs are a lamp that lights itself when the room is dark. *)

val lit = Grid.picture ["11111", "11111", "11111", "11111", "11111"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun run self =
  ( case Grid.light (Services.screen, self) of
      SOME light => ignore (Grid.show (Services.screen, if light < 40 then lit else dark))
    | NONE => ()
  ; Process.sleep (Time.fromSeconds 1)
  ; run self )

fun main ((), self : int Process.mailbox) = run self
```

`Grid.light` asks the process that lights the LEDs, and gives `SOME` of a number from 0, dark, to 255. The program is
`examples/night_light`. Hold your hand over the LEDs, or turn off the lamp, and within a second they light.

**Tried:** one board has measured one room by daylight, in the morning. Its LEDs took 10 thousandths of a second, which is about 105
on this scale; 40 is where they take 14. Nobody has watched the night light yet, or measured a room in the evening.

## Find your own number

The number has no unit: it is not lux. Put this in the place of `run`, and see what it says by day, by lamp light and under
your hand. Then write a number between the last two where the night light has 40.

```sml
fun run self =
  ( Log.line (case Grid.light (Services.screen, self) of
        SOME light => Int.toString light
      | NONE => "no light")
  ; Process.sleep (Time.fromSeconds 1)
  ; run self )

fun main ((), self : int Process.mailbox) = run self
```

## What to know

- **The process of the LEDs is `Grid.scanWithLight`** in the project file, in the place of `Grid.scan`. It shows pictures and
  texts as that one does. With `Grid.scan` the answer is `NONE`.
- **`NONE` is not darkness.** It says that no answer came: from `Grid.scan`, from a process that has ended, or within a
  quarter of a second from a board that is very busy.
- **0 is as dark as it can tell.** A dim room may give 0 as well as a dark one.
- **Lamps may move it.** Many lamps go dark and bright again 100 or 120 times a second. A number by lamp light can differ a
  little each time, and more so near 0.
- **It is the light on the LEDs themselves.** A hand, a case or the table under a board that lies on its face makes them dark,
  however bright the room is. Any light on them counts, also that of a lamp that the program itself turns on.
- **`main` has a mailbox of numbers**, `self : int Process.mailbox`, to which the answer comes. Every other
  message that is there already, or comes before the answer, is lost. So in a program that waits for messages of its own, give the light a process for itself.
- **No LED is lit while it measures**, for 17 thousandths of a second behind each question. Once a second is enough for a room.
  A program that asks all the time makes the picture darker, and it will likely flicker.
- Everything else goes on beside it: the microphone, a knob on a contact, Bluetooth. By how
  much a radio moves the number has still to be seen on a board. A touch of the logo is known up to three hundredths of a second later
  if it comes while the light is measured.

To know how many lux there are, wire a sensor for it: [Measuring light](light.md).

## How it works

An LED that is off and has a little charge loses it the faster, the more light falls on it. The process charges the LEDs of the
first row, lets go of them, and the chip notes when the charge is gone. In the dark it takes longer than the 17 thousandths of a
second that the process waits, and the number is 0. In bright light it is over at once, and the number is 255.

The pin of that row is a device of the type `Light.row`, which the process gets with the line `row1 = "ROW1"`. A program that
lights the LEDs without the library can use it too: [`Light.row`](every-device.md#a-row-that-measures-light).
