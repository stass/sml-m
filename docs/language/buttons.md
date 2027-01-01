# Reading a button

A pin can tell your program whether something holds it high (at the supply) or low
(at ground). The simplest thing to connect is a button.

Put the button between a pin and ground: one leg on `D5`, the other on `GND`. No
resistor is needed. Then name the pin in the project file:

```toml
[devices]
button = { at = "D5", pull = "up" }
led = "D7"
```

`pull = "up"` switches on a weak resistor inside the chip that holds the pin high
while the button is open. Pressed, the button joins the pin to ground, and the pin is
low. So **a pressed button reads `false`**:

```sml
datatype message = Changed

fun run (button, led, inbox) =
  ( case Process.receive inbox of Changed => ()
  ; Pin.set (led, not (Pin.read button))
  ; run (button, led, inbox) )

fun main ({button : Pin.input, led : Pin.output}, inbox) : unit =
  ( Process.watch (button, inbox, Changed)
  ; run (button, led, inbox) )
```

The LED is lit while you hold the button. The program uses no time while nothing
happens: `Process.watch` puts `Changed` into its mailbox once at the start, and then
each time the pin has changed.

* `Pin.read button` answers `true` while the pin is high and `false` while it is low.
* Read the pin at each message. The next message comes only when the pin differs from
  what you read last, so a program that does not read hears nothing more.
* The message says that the pin changed, not what it is now, and not how often it
  changed.

## Which pull

| `pull` | Use it for |
|---|---|
| `"up"` | a button or switch between the pin and ground |
| `"down"` | a button or switch between the pin and the supply  |
| `"none"` | a part that drives the pin both high and low, as a [motion detector](relay-and-detectors.md#a-motion-detector) does |

The line has to say which. With `"none"` and a button, nothing holds the pin while the
button is open, and it reads as anything.

Never put more on a pin than the board's own supply gives, 3.3 V on most boards.

## One press, several changes

The metal of a button bounces: for some milliseconds after a press it closes and opens
again, and once more as you let go. SML/M shows your program what the pin does and
hides nothing. The LED above is not bothered. A program that does something at **each
press** would do it several times.

The library `button` knows about it; it has not run on a board yet. Name it above the tables
of the project file:

```toml
libraries = ["button"]

[devices]
button = { at = "D5", pull = "up" }
lamp = "D7"
```

In this program, [`examples/switch`](../../examples/switch/switch.sml), each press
switches the lamp once, however the metal bounces and however long you hold the button:

```sml
fun run (button, lamp, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (button, lamp, state, lit)
  end

fun main {button : Pin.input, lamp : Pin.output} =
  run (button, lamp, Button.released, false)
```

* The program looks at the button a hundred times a second. `Button.step` takes the state
  so far and what this look found, and gives the next state. The first state is
  `Button.released`.
* The button counts as down once two looks in a row have found it down. In the state of
  that look, and in no other, `Button.pressed` is `true`. A press that no two
  looks in a row find is missed: one shorter than about 20 ms, which takes a very quick
  finger, or a longer one where a turn of the loop has more work to do.
* The library keeps nothing: the program hands the state from look to look. Two buttons are
  two states.
* `Button.down` is for a button between its pin and ground. For one to the supply, write
  `Pin.read button` in its place.

So there are two ways, and what the program does decides:

| The program | Way |
|---|---|
| does something as long as the button is held, or follows a switch | `Process.watch`, and `Pin.read` at each message. It uses no time while nothing happens |
| does something once for each press | `Button.step`, at each turn of a loop that sleeps for 10 ms. The same loop can read a knob or a second button |

## The switch of a joystick

A thumb joystick has a switch that closes when you press the stick. It is a button like any other: its pin `SW` goes
to a pin of the board with `pull = "up"`, and its `GND` to ground. [A thumb joystick](analog.md#a-thumb-joystick) has the
wiring, and a program that reads the stick and its switch.

## Which boards

| Board | Pins a program can read |
|---|---|
| KB2040 | each pad of its edge, and its own button `BOOT` |
| Raspberry Pi Pico and Pico W | each contact of its edge that is a pin of the chip |
| Feather RP2040 DVI | each pad of its edge but `13`, which the red LED pulls down, and its own button `BOOT` |
| nRF54L15-PDK | the contacts of the headers that nothing else uses, `P1.11` and `P1.12` among them, and its four buttons, `BUTTON0` to `BUTTON3` |
| Alif Ensemble DevKit | the contacts of the headers that nothing else uses, `P0_0` and `P0_1` among them |
| LilyGO T-Deck | its [trackball](../t-deck.md#4-read-the-trackball) alone: `TRACKBALL_UP`, `TRACKBALL_DOWN`, `TRACKBALL_LEFT`, `TRACKBALL_RIGHT` and `TRACKBALL_PRESS` |

On two of them a few pins need care:

* **nRF54L15-PDK: `P2.06`, `P2.07`, `P2.08`, `P2.09` and `P2.10` cannot tell that they
  changed.** `Pin.read` works, but `Process.watch` sends its first message and never
  another. For a button take a `P1` pin. If it has to be one of these, read it at the
  ticks of a timer.
* **Some pins admit only some pulls**, because the board itself holds them. On the
  Alif, a button works on the contacts named `P13_n` and `P14_n`, `n` any number, and on `P0_0` to
  `P0_2`, `P0_4`, `P0_5`, `P1_0` to `P1_3`, `P1_7`, `P3_6`, `P6_3`, `P6_5` and `P8_2`. The
  contacts named `C` and `CK` pass through a part that keeps the last level, so most
  of them take `"none"` alone. On the PDK, `P2.07` admits no `"up"`.
* The pins of these two boards work at 1.8 V as the boards are delivered, not at 3.3 V.
* On the PDK, firmware built with Zephyr has no inputs on `P1.10` and `P1.14`, which are its
  dimmable LEDs there.

The Alif's joystick cannot be read: the chip needs too long to look at its pins.

## A button without wiring

The KB2040's own button, printed `BOOT`, is one that your program can read, with
`button = { at = "BOOT", pull = "up" }`. The boards allow their buttons no other pull. If you
hold `BOOT` down while the board starts, the board waits for new firmware instead of running
your program. [`examples/button`](../../examples/button/button.sml) is written for this
board and needs no wire: each press lights its own color LED or puts it out.

The Nordic board prints `BUTTON 0` to `BUTTON 3` beside its four. In the project file they
have no space, and the pull is `"up"` here too:

```toml
[devices]
button = { at = "BUTTON0", pull = "up" }
led = "LED0"
```

Each button's pin is on the header as well: `P1.13`, `P1.09`, `P1.08` and `P0.04`, in the
order of the buttons. Under those names a pin takes any pull, for a part of your own; a
press still joins it to ground, so the board lets no program drive one.

## When the board says no

* `button states no pull` when you build: add `pull = "up"` to the line, or one of the
  other two words.
* `button has D5 already, on line 2. Give each its own.` when you load: one pin is named
  twice, as an output and as an input. A pin has one use at a time.
* `the value of parameter 1 is not one that C6_2 admits`: the board holds this pin itself
  and the pull does nothing there. Take another pin.
* `this board has no input pin D77`: the message lists the names that the board has.
