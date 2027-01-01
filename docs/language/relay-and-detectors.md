# A motion detector, a relay and a rain plate

Three parts that many kits have need no library. A motion detector and a relay are each one pin that
is high or low, and a rain plate is a voltage. This page joins them to a Raspberry Pi Pico. A Pico W and
a Pico 2 have the same pins in the same places.

**None of the three has been tried with a real part.** The programs were run against pins that a
computer plays. If you have one of the parts, tell us what it does.

**Low voltage only.** Nothing on this page is joined to a wall socket, and it does not teach how. The
wires and screws of such a table are open to your fingers, and the voltage of a socket kills. To
switch a lamp of the house, buy a finished switched socket and leave its case closed.

**No more than 3.3 V may reach a pin of the Pico.** More can destroy the board, and two of these parts
run at 5 V. Each part below says what it sends, and how that is known.

Change wires only with the USB cable unplugged. A board starts whatever program it already holds,
which may drive these pins. So load the new program while no part is joined, unplug, join the
wires, count the pins once more, and plug in.

## A motion detector

It sees warm things that move, such as people, through a white cap of plastic. Such a detector is
called a PIR sensor, and the one in most kits is an HC-SR501. Its `OUT` is high while it has seen
somebody and low else.

| Leg of the detector | Pin of the Pico |
|---|---|
| `VCC` | `VBUS`, pin 40, which is 5 V from the USB cable |
| `GND` | `GND`, pin 38 |
| `OUT` | `GP14`, pin 19 |

**Read the names beside the legs**: their order is not the same on every board, and on some the cap
hides them.

**Is its `OUT` safe?** An HC-SR501's is: its [data sheet](https://digsys.upc.edu/csd/chips/comp/HC_SR501.PDF)
says 5 to 20 V for `VCC`, and for `OUT` 3.3 V or 0 V. Other makers build detectors that look the same. If
yours has another name, or none, measure it first: join `VCC` and `GND` alone, and hold a voltmeter between
`OUT` and `GND` while somebody moves. Above 3.3 V, do not join it to the Pico.

```toml
[devices]
motion = { at = "GP14", pull = "none" }
```

```sml
datatype message = Changed

fun run (motion, inbox) =
  ( case Process.receive inbox of Changed => ()
  ; Log.line (if Pin.read motion then "somebody moves" else "nobody")
  ; run (motion, inbox) )

fun main ({motion : Pin.input}, inbox) : unit =
  ( Process.watch (motion, inbox, Changed)
  ; run (motion, inbox) )
```

`smlm run` shows a line at the start and one at each change. `pull = "none"` is right because the
detector holds the pin high or low itself ([which pull](buttons.md#which-pull)).

Three things look like faults and are none:

* **For about a minute after it gets power** the detector gets used to the room. By its data sheet
  `OUT` may go high up to three times in that minute though nobody is there.
* **It stays high for a while** after the movement, from a few seconds to five minutes. One of its two small
  screws sets how long, and the other how far it sees. Turned to the left, the first makes the time shorter, and the second
  the distance. If yours are not marked, turn one a little and see which of the two has changed.
* **It may be blind for some seconds** after `OUT` has gone low.

If it has a jumper with the letters `H` and `L`, `H` makes each new movement begin the time again, so that `OUT`
stays high as long as somebody moves. At `L` it goes low when the time is over, whoever is there.

## A relay

A relay is a switch that a magnet moves, and you hear it click. Your program
drives the magnet, and the switch is joined to nothing else on the board. So it can switch a thing that a
pin cannot feed.

**Relay boards differ. Look for these before you join one:**

| Look for | What you want |
|---|---|
| The voltage of its supply, printed on the relay as `5VDC` or `05VDC`, or said by the shop | 5 V. One for another voltage is not for this page |
| A jumper between `H` and `L`, or the words "high level trigger" or "low level trigger" | The jumper at **`H`**: the relay is on while `IN` is high |
| The trigger voltage, in the shop's text | One that begins at 3.3 V or less, [as here](https://diyables.io/products/relay-5v-1-channel). A board that wants more never clicks |

**Do not join a board that is for "low level trigger" alone, or whose jumper is at `L`.** At `IN` it can have the
5 V of its supply, which is too much for a pin. With the jumper at `H` the board takes the voltage that
the pin gives. We have measured neither. With a voltmeter you can: join the board's supply alone,
and measure between `IN` and its ground. Above 3.3 V, do not join it.

| Contact of the relay board | Pin of the Pico |
|---|---|
| `VCC` or `DC+` | `VBUS`, pin 40 |
| `GND` or `DC-` | `GND`, pin 38 |
| `IN` | `GP15`, pin 20 |

On its other side are three screws. `COM` and `NO` are joined while the relay is on, and `COM` and `NC` while it is off.

### Off at the start, at a mistake and at the end

A relay that stays on by itself is the one thing to be careful about. Two lines see to most of it.

* **At the start** nothing drives the pin until the program does. So the first thing that the program does is
  `Pin.set (relay, false)`.
* **When the program ends, or stops at a mistake** such as a division by zero, the project file says what the pin does. In
  `relay = { at = "GP15", end = "low" }` it is `end`, and `"low"` is off for a board whose jumper is at `H`.

**At a reset, or when the power dips**, nothing drives the pin until the program runs again, whatever `end` says. A resistor of
about 10,000 ohms from `IN` to `GND` holds it low for that time.

None of this helps when a program hangs, when the firmware itself fails, or while you load new firmware: the
relay can stay on then. [What a pin does when your app ends](when-your-app-ends.md) has each case. So let it
switch only what may stay on for a day without harm: no heater, no pump that can flood a room.

## A lamp that goes on when somebody comes

Join the detector and the relay as above. `VBUS` and `GND` each go to both, so take a row of the breadboard for each.
The lamp is an LED, which the relay joins to 3.3 V:

| From | To |
|---|---|
| `3V3`, pin 36 | the relay's `COM` |
| the relay's `NO` | a resistor of about 330 ohms; the kit's of 220 will do |
| the resistor's other end | the long leg of the LED |
| the short leg of the LED | `GND` |

A lamp with a battery of its own, of 12 V at the most, can take the LED's place. First take away the wire to `3V3`, the
resistor and the LED. Take the battery out, cut one of the lamp's two wires, and put its two ends under `COM` and `NO`.
Nothing of this lamp is joined to the Pico.

This is [`examples/visitor`](../../examples/visitor/visitor.sml):

```toml
[devices]
motion = { at = "GP14", pull = "none" }
relay = { at = "GP15", end = "low" }
```

```sml
datatype message = Changed

(* How long the lamp stays on once the detector says that nothing moves. *)
val stays = Time.fromSeconds 30

fun run (motion, relay, inbox) =
  let val moves = Pin.read motion in
    if moves then Pin.set (relay, true) else ();
    case Process.receiveBy (inbox, Time.deadline stays) of
      SOME Changed => ()
    | NONE => Pin.set (relay, moves);
    run (motion, relay, inbox)
  end

fun main ({motion : Pin.input, relay : Pin.output}, inbox) =
  ( Pin.set (relay, false)
  ; Log.line "the detector needs a minute to get ready"
  ; Process.sleep (Time.fromSeconds 60)
  ; Log.line "ready"
  ; Process.watch (motion, inbox, Changed)
  ; run (motion, relay, inbox) )
```

* The program waits out the detector's first minute with the lamp off. Then it listens.
* `Process.receiveBy` waits for the next change, but for 30 seconds at the most, and then gives `NONE`. Nothing
  has changed for so long: if nobody moves, the lamp goes off.
* If somebody comes again within the 30 seconds, the lamp stays on, and the time begins anew.
* The lamp goes off 30 seconds after **`OUT`** went low. The time for which the detector itself stays high comes before that.

## A rain plate

It is a plate with two combs of metal that do not touch. Water joins them. A small board beside it, with
a blue screw, makes a voltage of that.

| Leg of the small board | Pin of the Pico |
|---|---|
| `VCC` | `3V3`, pin 36. **Never `VBUS`** |
| `GND` | `GND`, pin 38 |
| `AO` | `A0`, which is `GP26`, pin 31 |
| `DO` | nothing |

The two legs that are left go to the plate, either way round.

**Is its `AO` safe?** At `3V3` it is. No data sheet of this part was found. That `AO` and `DO` are no higher than
`VCC` is inferred from `VCC` being its only supply. So at 5 V both may reach 5 V.

```toml
[devices]
rain = "A0"
```

```sml
(* It rains when the reading is under this.  Put a number of your own here. *)
val wet = 45000

fun run rain =
  let val reading = Analog.read rain in
    Log.line (Int.toString reading ^ (if reading < wet then ": take the washing in" else ": dry"));
    Process.sleep (Time.fromSeconds 2);
    run rain
  end

fun main {rain : Analog.input} = run rain
```

`smlm run` shows a line every two seconds, such as `65535: dry`. The 45000 is a guess. Look at the number while
the plate is dry, put a wet finger on it, look again, and write a number between the two. On most of these boards the
number falls when the plate gets wet. If yours rises, write `>` in the place of `<`.

One reading may be [off by two hundredths](analog.md#one-reading-may-be-off-by-two-hundredths), so do not take a
number close to either.

`DO` says only wet or dry, and the blue screw sets where one becomes the other. To use it in the place of `AO`, join
it to a pin and read that as [a button](buttons.md) with `pull = "up"`: on most boards it is low when the plate is wet.

## When it does not work

| You see | What to look at |
|---|---|
| The detector says `somebody moves` and never `nobody` | The first minute. Then the screw for the time, and whether a lamp, or wind, is close to it |
| It says `nobody` once and nothing more | The three wires, by the names beside the legs |
| The relay never clicks | Its jumper, its supply, and its trigger voltage: 3.3 V may be too little for it |
| The relay clicks and the lamp stays dark | The LED the wrong way round, or a wire under `NC` in the place of `NO` |
| The relay is on when it should be off | Its jumper is at `L`. Unplug the cable first |
| The rain plate's number does not change | The two wires to the plate, and whether the wire is at `AO` and not at `DO` |
