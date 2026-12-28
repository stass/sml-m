# Measuring a distance

An HC-SR04 is the small board with two round metal eyes that many kits have. One eye sends
a sound too high to hear and the other listens for its echo. The library `hcsr04` turns the
time between the two into millimeters.

**No board can run this yet.** The time of an echo is kept by a part of the chip that
SMLMicro does not use on any board so far. The boards with an RP2040, such as the Raspberry
Pi Pico, are to be the first. Until then a board refuses the program, and so does `smlm` on
your computer. The program is tested against a made-up part, and nobody has tried a real
one. The wiring below comes from data sheets and is not measured yet.

**Read [the wiring](#the-wiring) before you join anything.** Many of these parts need 5 V
and send 5 V back, and that can destroy a pin.

## The program

```sml
(* Says how far away the nearest thing is, about twice a second. *)
fun run sonar =
  ( case Hcsr04.millimeters sonar of
      SOME distance => Log.line (Int.toString distance ^ " mm")
    | NONE => Log.line "nothing in range"
  ; Process.sleep (Time.fromMilliseconds 500)
  ; run sonar )

fun main ({sonar : Pulse.line}, _) = run sonar
```

The project file names the library and the two pins:

```toml
libraries = ["hcsr04"]

[devices]
sonar = { at = "PULSES", line = "GP14", trigger = "GP15" }
```

This is [`examples/sonar`](../../examples/sonar/sonar.sml). `smlm run` will show what it
says as it comes, here for a hand that moves closer and then goes away:

```text
main: 1000 mm
main: 200 mm
main: nothing in range
```

* `Hcsr04.millimeters sonar` measures once, now. It gives `SOME distance`, or `NONE` where
  there is no distance to tell. The program must say what it does with each.
* A distance is from 19 to 4001: the part measures from 2 cm to 4 m, and each end has a
  millimeter for the error of the clock.
* A call takes from 60 to about 130 thousandths of a second. The first 60 are a pause, so that
  the sound of the last measurement has died away; you need no pause of your own. While it
  waits, other processes run.
* `at = "PULSES"` is the part of the chip that keeps the times. `line` is the pin that the
  part's `Echo` goes to, and `trigger` the pin that its `Trig` goes to. Any two free pins of
  the board's edge that can be both an input and an output will do.

## The wiring

The part has four pins: `Vcc`, `Trig`, `Echo` and `Gnd`. There are two sorts of it, which
look alike:

* **One runs from 3.3 V.** Its sheet or its shop gives a supply that begins at 3.3 V or
  below, such as "3.3V~5V". It needs four wires and no resistor.
* **The older one needs about 5 V.** Its supply is given as 5 V, or begins above 3.3 V. Its
  `Echo` goes up to about 5 V, and a pin of a Pico must never get more than 3.6 V. It needs
  two resistors at its `Echo`, and a meter that measures voltage to check them.

What is printed on the board does not settle which one you have: both are sold as "HC-SR04",
and none of the data sheets that were read tells them apart by a mark. The **supply voltage**
on the shop's page, or on the sheet that came with it, does.

**If you do not know, treat it as one that runs from 3.3 V.** `Vcc` is the part's only
supply, so its `Echo` should have no more than those 3.3 V to give, whichever sort it is. If
the distances are right, measured with a ruler, you are done. If it finds nothing, or what it
says is wrong or comes and goes, it is probably the older sort. Then **do not just move
`Vcc` to 5 V**: that puts 5 V straight on the pin. Take all of its wires off and begin again
with the steps for 5 V.

If you buy one, buy one that runs from 3.3 V. Unplug the board whenever you change a wire.

### A part that runs from 3.3 V

| The part | A Raspberry Pi Pico |
|---|---|
| `Gnd` | `GND`, first |
| `Echo` | `GP14` |
| `Trig` | `GP15` |
| `Vcc` | `3V3` (pin 36), **never** `VBUS` or `VSYS` |

Count the pins twice. With the USB plug at the top, `VBUS`, pin 40, is the first pin on the
right, and `3V3`, pin 36, is the fifth. If you have a meter, join `Vcc` and `Gnd` first: from
one to the other it must show about 3.3 V before `Echo` and `Trig` are joined.

Such a part runs from 5 V as well, and its `Echo` is then at 5 V like the older one's. What
makes it safe is the wire to `3V3`, not the part.

### A part that needs 5 V

**Without a meter, do not wire this sort.** A resistor of the wrong value or in the wrong
place looks right and can put 5 V on a pin. Go in this order, and join `GP14` and `GP15` last.

This is where it ends. The two resistors divide the 5 V, and the pin gets 3.0 V:

```text
Echo ---[ 2.2 kΩ ]---+--- GP14
                     |
                 [ 3.3 kΩ ]
                     |
                    GND
```

1. **Build the two resistors, with the part not joined.** Read the colors of each, or measure
   it. Put the one of 3.3 kΩ from `GND` to a free row of the breadboard, and the one of 2.2 kΩ
   from that row to another, the `Echo` row. Put one end of a wire into the row between the two
   resistors and leave its other end free. This is the wire for `GP14`.
2. **Check that wire.** Join the `Echo` row to `VBUS` (pin 40, the first on the right with the
   USB plug at the top), the 5 V of the cable, and plug the board in. From the free end of the
   wire to `GND` the meter must show **2.7 to 3.3 V**. Near 5 V: the wire is in the `Echo` row,
   or the resistor to `GND` is missing, too large, or on the wrong side of the wire. About 2 V:
   the two are exchanged. Unplug, and take the wire to `VBUS` off again. The wire for `GP14`
   stays where it is from now on.
3. **Give the part its supply alone:** `Gnd` to `GND`, then `Vcc` to `VBUS`. Plug in. From the
   part's `Vcc` to its `Gnd` the meter must show about 5 V; without that the next measure says
   nothing. Then, with one probe still on `Gnd`, measure at `Trig`. More than 3.3 V: the part
   has a resistor of its own that would put 5 V on `GP15`. Do not use it; take one that runs
   from 3.3 V. Unplug.
4. **Read the names on the part once more.** `Echo` goes to the `Echo` row and to nothing else.
   With `Trig` and `Echo` exchanged, `GP15` gets the 5 V.
5. Plug the free end of the measured wire into `GP14`, and join `Trig` to `GP15`. Plug the
   board in.

The steps are for this pair. Two equal resistors show 2.5 V in step 2.

Do not leave the resistors in for a part at 3.3 V: the pin would get about 2.0 V, which may
not be read.

### Why these values

What a pin asks for, from the data sheets of the RP2040 (section 5.5.3) and of the RP2350,
the chip of the Pico 2 (section 14.9), for a chip that runs from 3.3 V:

| | RP2040 | RP2350 |
|---|---|---|
| Reads high from | 2.0 V | 2.0 V |
| Reads low up to | 0.8 V | 0.8 V |
| The most in use | 3.6 V | 5.5 V, only while the chip has power; 3.6 V on those that also read a voltage |
| May be damaged beyond | 3.8 V | 5.5 V; 3.8 V on those that also read a voltage |
| The weak resistor up to 3.3 V, which stays on | 50 to 80 kΩ | 32 to 86 kΩ |

What the pin gets from some pairs, with resistors that are up to 5 % off and that weak
resistor on. The first is the one at `Echo`, the second the one to `GND`:

| Pair | Echo at 5 V | Echo at 5.5 V, at the worst | Echo at 0 V | Echo unplugged | |
|---|---|---|---|---|---|
| 2.2 kΩ, 3.3 kΩ | 3.0 V | 3.4 V | 0.1 V | 0.3 V or less | **Take this** |
| 1 kΩ, 1.5 kΩ | 3.0 V | 3.4 V | 0.1 V | 0.2 V or less | As good; the part must drive 2 mA in place of 1 |
| 4.7 kΩ, 4.7 kΩ | 2.5 V | 2.9 V | 0.2 V | 0.4 V or less | Good while `Echo` reaches 4.2 V |
| 10 kΩ, 10 kΩ, which some shops pack with the part | 2.6 V | 2.9 V | 0.3 to 0.5 V | 0.6 V; on a Pico 2 just over 0.8 V | For a Pico, not for a Pico 2 |
| 1 kΩ, 2 kΩ, which is often drawn | 3.3 V | **3.8 V** | 0.1 V | 0.2 V or less | Not this one: a supply a little above 5 V takes the pin past 3.6 V |

Take 8.2 kΩ or less to `GND` on a Pico 2: a pin of its chip's first version (A2) leaks, and
no weaker resistor is sure to hold it low (the RP2350's data sheet, RP2350-E9).

### What is not known

* The data sheets call `Echo` and `Trig` "TTL" and state no voltage and no current for
  either. The table takes an `Echo` that goes as high as the part's supply. With the pair
  above it must reach 3.5 V to be read; one that does not gives `NONE` each time and harms
  nothing.
* None says in so many words that `Echo` goes no higher than `Vcc`. That is only likely, since
  `Vcc` is the part's one supply, and nobody here has measured it yet.
* They do not say whether `Trig` has a resistor of its own up to `Vcc`. On a part at 5 V that
  would put up to 5 V on `GP15` while no program drives it, which is why step 3 measures it.
* `Trig` gets 3.3 V where the older part's supply is 5 V. TTL takes that for high, and
  [Adafruit](https://learn.adafruit.com/ultrasonic-sonar-distance-sensors) says of the parts
  that it sells that 3 V will do.

## What the part cannot do

* **`NONE` does not say why.** Nothing within 4 m, something closer than 2 cm, a thing that
  swallows the sound or throws it aside, and a wire that came off all read the same.
* **It needs something to bounce off.** Its data sheet asks for half a square meter that is
  smooth and faces the part. Cloth, foam, a thin pole and a wall at a slant may not be found,
  or something behind them is.
* **It hears whatever is nearest** in a cone of about 15 degrees, a table's edge too.
* **Two of them hear each other.** Measure with one and then with the other in one process,
  as two lines of `[devices]` and two calls.
* **It counts 58 millionths of a second for a centimeter**, which is right at about 20 °C.
  For each degree colder it tells about 0.2 % too much, and for each degree warmer too
  little.
* **One wrong reading comes now and then.** A stray echo or a disturbed wire can look like a
  distance. A program that must be sure measures a few times and takes the middle one.

## When it does not work

| You see | Look at |
|---|---|
| `nothing in range`, always | Unplug first. `Gnd` not joined; `Trig` and `Echo` exchanged, which at 5 V harms the pin; the two resistors exchanged; an older part at 3.3 V, which you wire anew by the steps for 5 V and never by moving `Vcc` alone |
| `nothing in range`, now and then | A small, soft or slanted thing, or one beyond 4 m |
| A distance that never changes | The part sees something at the side: the table, a wire, its own holder |
| The board refuses the program and names `PULSES` | The board cannot keep the times of an echo |

Another shape, such as the US-100, has a jumper on its back and a second way to speak. Pull
the jumper off, and by Adafruit's description it answers as an HC-SR04 and runs from 3.3 V.
