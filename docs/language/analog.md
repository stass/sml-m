# Reading a voltage

An analog input answers the voltage on a pin, for example that of a potentiometer
wired between the board's supply and ground with its middle leg on `A0`. Never put
more than the board's supply on such a pin.

| Board | Analog inputs | Supply | `65535` is |
|---|---|---|---|
| KB2040 | `A0` to `A3` | 3.3 V | 3.3 V |
| Raspberry Pi Pico and Pico W | `A0` to `A2` | 3.3 V | 3.3 V |
| Raspberry Pi Pico 2, not tried with a knob yet | `A0` to `A2` | 3.3 V | 3.3 V |
| Feather RP2040 DVI | `A0` to `A3` | 3.3 V | 3.3 V |
| BBC micro:bit V2, not tried yet | `P0`, `P1`, `P2`, `P3`, `P4`, `P10` | 3.3 V from the cable, less from batteries | the supply |
| nRF54L15-PDK, firmware built with Zephyr | `P1.12` | 1.8 V as delivered | 1.8 V |

If you have set the nRF54L15-PDK's supply above 1.8 V, every voltage from 1.8 V up
reads as `65535`.

A program names the input in what its entry takes, `{knob : Analog.input}`, and
the project file says which pin that is:

```toml
[devices]
knob = "A0"
```

Two functions read it, and each measures once:

- `Analog.read knob` answers from 0 to 65535: 0 at ground, 65535 at the supply, or up
  to a hundredth or two beside them, on a micro:bit up to three.
  Use it for a potentiometer, where only the part counts:
  [`examples/dimmer`](../../examples/dimmer/dimmer.sml) makes an LED as bright as one is turned. It is not
  tried on a board; a kit's potentiometer was, on a Pico W.
- `Analog.microvolts knob` answers millionths of a volt: 1650000 is 1.65 V. On the
  KB2040, the Pico and the Pico 2 it is as true as the 3.3 V supply, whose real voltage the board
  does not measure. The nRF54L15 compares with a voltage of its own, true to about one or two hundredths. So does the
  micro:bit, true to about three: its answer is the same on a battery as on the cable.

## One reading may be off by two hundredths

A knob that nobody turns does not give the same number each time. On a Pico W
single readings lay up to about 1,100 below the mean, out of 65,535: almost two
hundredths of the whole turn. The board's supply goes up and down a little while
the board has little to do. The knob follows it at once, and the voltage that the
converter compares with follows slowly. A Pico 2 has a supply of the same kind, and on
the one that was measured single readings lay up to about 600 from the mean, one
hundredth. Nobody has measured a plain Pico.

Often that does not matter: a light that is a hundredth too dark looks the same.
Where it does, take the mean of a few readings with a pause between them. A second
reading at once does not help, because the supply is still low:

```sml
(* The mean of 16 readings, a millisecond apart. *)
fun steady knob =
  let
    fun sum (0, total) = total
      | sum (n, total) =
          ( Process.sleep (Time.fromMilliseconds 1)
          ; sum (n - 1, total + Analog.read knob) )
  in
    sum (16, 0) div 16
  end
```

On the same Pico W the mean of 16 such readings stayed within about 300 of 65,535, half a
hundredth, and on the Pico 2 within about 250. It was measured with a test firmware, not
with this program.

A program that switches something at a level, such as a fan at half a turn, switches
back and forth while the knob stands there. Give it the mean too, and let it switch on
at one level and off at one that is two hundredths lower.

A servo that is turned to each reading trembles.
[`examples/knob`](../../examples/knob/knob.sml) is written to keep it still without
a mean; nobody has watched it with a servo yet ([how](motors.md#a-servo-that-trembles)).

## A thumb joystick

A thumb joystick, as many kits have it, is two knobs under one stick: one for left and right, one for up
and down. Press the stick, and a small switch closes too.

A board starts whatever program it already holds, which may drive these pins. So load the program below with
`smlm run` while nothing is joined. Then unplug the USB cable, join the wires, and plug it in again.

| Joystick | Raspberry Pi Pico |
|---|---|
| `GND` | `GND`, pin 28: right side, the eighth from the bottom |
| `+5V` or `VCC` | `3V3`, pin 36: right side, the fifth from the top |
| `VRx` | `GP26`, pin 31: right side, the tenth from the top |
| `VRy` | `GP27`, pin 32: right side, the ninth from the top |
| `SW` | `GP22`, pin 29: right side, the twelfth from the top |

The top is the end with the USB socket. The screen's supply wire goes to pin 36 too: on a breadboard put
both into the row of that pin. The pin beside it, `3V3_EN`, is no supply.

**Its supply comes from `3V3`, also where `+5V` is printed beside the pin.** The stick hands on the voltage that
it is given, and 5 V from `VBUS` or `VSYS` on `GP26` can destroy the Pico.

`Joystick.read` of the library `joystick` says how far the stick is pushed. This program,
[`examples/joystick`](../../examples/joystick/joystick.sml), moves a dot over [a small
screen](games.md#the-wiring), and a press of the stick brings the dot back to the middle:

```toml
libraries = ["button", "joystick", "screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
across = "GP26"
down = "GP27"
press = { at = "GP22", pull = "up" }  # held high until a press joins it to ground
```

```sml
(* A dot that a thumb joystick moves, the faster the further the stick is pushed.  A
   press of the stick brings it back to the middle. *)

val dot = Screen.box (4, 4, Color.rgb (255, 255, 255))

(* The dot's place counts in parts of which 25 are one dot of the screen, so that a
   small push moves it slowly. *)
val middle = (62 * 25, 30 * 25)

(* One picture, and then the next. *)
fun move (screen, across, down, press, (left, top)) =
  let
    val (left, top) = if Button.down press then middle else (left, top)
    val {x, y} = Joystick.read (across, down)
    (* The dot is 4 wide and 4 high, and stops at the edges. *)
    val left = Int.max (0, Int.min (124 * 25, left + x))
    val top = Int.max (0, Int.min (60 * 25, top + y))
  in
    Screen.frame (screen, [(left div 25, top div 25, dot)]);
    move (screen, across, down, press, (left, top))
  end

fun main {oled : I2c.device, across : Analog.input, down : Analog.input, press : Pin.input} =
  move (Screen.create oled, across, down, press, middle)
```

- **`x` and `y` go from `~100` to `100`**, in percent of the way. Both are 0 while nobody touches the stick.
- **Add them to a place, and the push is a speed.** A screen counts its dots from the left and from the top, so a
  larger `x` is further right and a larger `y` further down. All the way, 100 in each picture is 4 dots here.
- **The press is a button**, one that joins `SW` to ground, so [all that is said of buttons](buttons.md) holds for it.
  Here the program asks only whether it is held. To do something once for each press, use `Button.step`.

**The dot goes the wrong way?** That depends on how you hold the stick, and nothing is broken. If it goes left
where you push right, write `left - x` in the place of `left + x`; for up and down, `top - y`. If it goes up and down
where you push to the side, exchange `"GP26"` and `"GP27"` in the project file.

**Why a part of the way counts as 0.** A spring brings the stick back, but not to the same place each time. The maker of
one such stick promises it to 5 degrees, of the 23 that it goes to each side, so it may rest more than a fifth of the
way off, and [one reading](#one-reading-may-be-off-by-two-hundredths) adds a little to that. Without a wide middle the
dot would creep with nobody at the stick. So a little over a quarter of the way to each side is 0, and from
there the number grows from 1 to 100. It is 100 a little before the end, since not every stick reaches it.
Pushed into a corner, a round stick may give less than 100 on both.

The library cannot tell a stick that is not there. A wire that came off gives any number, often one that
stays at one side. A kit's joystick moved the example's dot on a Raspberry Pi Pico W.

## A broken converter reads as 0 V

The part of the chip that measures can fail. If it does not answer in its time,
both functions answer 0, and your program cannot tell that from an input at
ground. There is no error to handle, and no report says so. This is a limit of
version 0.1.

It takes a broken chip, so most programs need do nothing about it. If a wrong 0
could do harm, for example by switching a heater on, wire the sensor so that a
good reading is never 0, and treat 0 as a fault.
