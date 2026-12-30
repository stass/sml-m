# 4. A button

At the end of this page each press of a button switches the light on or off.

## Join the button

Unplug the Pico. The LED stays where it is. Push the button into the breadboard below the Pico, across the gap in the
middle, so that its legs stand in different rows, and join it:

| Join | To |
|---|---|
| `GP14`, pin 19: left side, the second from the bottom | one leg of the button |
| the button's leg diagonally across | `GND`, pin 13: left side, the eighth from the bottom |

A button of this kind has four legs, joined in pairs. Two legs that are diagonal to each other are never
one pair, so those two are always right. No resistor is needed. Plug the Pico in again.

## A new program

```sh
cd ~
smlm new switch
cd switch
```

`smlm new` writes the blinking program into every new directory. Replace all of it. First what is wired,
in `switch.toml`:

```toml switch.toml
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }
lamp = "GP15"
```

- `libraries` names a collection of ready-made steps that this program uses. This one knows about buttons.
  The line stands above `[devices]`.
- `pull = "up"` keeps the pin at "on" as long as nobody presses. The button joins the pin to `GND`, which
  is "off". So a pressed button is "off", and the library turns that around for you.

Then the program, in `switch.sml`:

```sml switch.sml
fun run (button, lamp) =
  (Pin.set (lamp, Button.down button);
   Process.sleep (Time.fromMilliseconds 10);
   run (button, lamp))

fun main {button : Pin.input, lamp : Pin.output} = run (button, lamp)
```

```sh
smlm run
```

The light is on while you hold the button.

`Button.down button` is a question: is the button down? The answer is `true` or `false`, and that is just
what `Pin.set` wants to know. So the light does what the button does. Then the program waits for a hundredth of
a second, and asks again. A pin that is asked is a `Pin.input`.

## One press, one change

Now a press should switch the light on, and the next press should switch it off. For that the program has
to remember something: whether the light is on. Replace the program in `switch.sml`:

```sml switch.sml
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

```sh
smlm run
```

What is new:

- **`val` gives a name to a value**, as `fun` gives one to steps. The names between `let` and `in` can be
  used in the steps between `in` and `end`.
- **`if ... then ... else ...` chooses.** If the button was pressed, `lit` is now `not lit`, the opposite of
  what it was. If not, it stays as it was.
- **To remember is to hand on.** `run` works on `lit`. At its end it begins again with the new `lit`, so the
  next turn knows it. The first turn gets `false` from `main`: at the start the light is off.
- `state` is what the library remembers of the button, at first `Button.released`: nobody holds it. The metal in a button bounces: at one press it
  touches several times. `Button.step` looks through that, and `Button.pressed` is `true` once for each press.

## When it does not work

| What you see | What to do |
|---|---|
| The light is on all the time, and a press changes nothing | The two wires of the button are on legs of one pair. Take two that are diagonal |
| The light stays dark at a press | A wire is in the wrong row. Count the pins again from the bottom |
| A message with `above every table` in it | The line `libraries = ["button"]` is missing in `switch.toml`, or it is not at the top |

Next: [Two things at once](5-two-things-at-once.md)
