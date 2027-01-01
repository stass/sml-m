# A button and a light

A push button and an LED on a Raspberry Pi Pico, in three steps. Each step is a whole program of a few lines. On the
website each of them runs in this page, on a drawn board whose button you press. So you can begin with no board at all,
and wire a real one at the end.

You can program already, in Python, JavaScript or for an Arduino. If not, [First steps](../guide/README.md) explains
each word.

## 1. The light is on while you hold the button

![The button is held down, and the light is on](pictures/a-button-and-a-light-1.svg)

A program has two files. The project file, `light.toml`, says what is joined to which pin:

```toml light.toml
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }
lamp = "GP15"
```

The button joins its pin to ground. `pull = "up"` keeps the pin high for as long as nobody presses, so a pressed button
reads low. The library `button` turns that around: `Button.down button` is `true` while it is held.

The program, `light.sml`:

```sml light.sml
fun follow (button, lamp) =
  (Pin.set (lamp, Button.down button);
   Process.sleep (Time.fromMilliseconds 10);
   follow (button, lamp))

fun main {button : Pin.input, lamp : Pin.output} = follow (button, lamp)
```

- It begins at `main`, which is handed the two pins by the names that the project file gives them.
- This program needs no `while`. `follow` does its work and then calls itself, and that is the loop. It costs no memory, however
  long it runs.
- Steps that follow one another stand in parentheses, with a `;` between them.

**Try it:** put `not (Button.down button)` in the place of `Button.down button`, with its parentheses. Now the light is
on until you press.

## 2. Each press switches the light

![Nobody holds the button any more, and the light is still on](pictures/a-button-and-a-light-2.svg)

Now a press switches the light on, and the next one off. So the program has to remember two things: whether the light is
on, and whether the button was down a moment ago. The wires stay, and so does `light.toml`.

```sml light.sml
fun switch (button, lamp, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    switch (button, lamp, state, lit)
  end

fun main {button : Pin.input, lamp : Pin.output} =
  switch (button, lamp, Button.released, false)
```

- **Nothing here is changed in its place.** `val` gives a name to a new value. What the next turn has to know it is
  handed, as `state` and `lit` are in the last line before `end`.
- The metal in a real button bounces: at one press it touches several times. `Button.step` looks through that, and
  `Button.pressed` is `true` once for each press. The drawn button does not bounce.

**Try it:** let the light be on at the start. One word in the last line does it.

## 3. Something else goes on meanwhile

![The light is on, and so is the small one on the Pico, beside its USB plug](pictures/a-button-and-a-light-3.svg)

The Pico has a small light of its own, called `LED` here. It is to blink, while the button goes on working. In one loop the
two would be in each other's way: while the program waits for the next blink, it would miss a press. So each gets a
process, a small program of its own inside the program. The project file names them both:

```toml light.toml
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }
lamp = "GP15"
led = "LED"

[[process]]
entry = "main"

[[process]]
entry = "blinker"
```

```sml light.sml
fun switch (button, lamp, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    switch (button, lamp, state, lit)
  end

fun main {button : Pin.input, lamp : Pin.output} =
  switch (button, lamp, Button.released, false)

fun blink (led, lit) =
  (Pin.set (led, lit);
   Process.sleep (Time.fromMilliseconds 400);
   blink (led, not lit))

fun blinker {led : Pin.output} = blink (led, true)
```

- The first half is the program of step 2, unchanged. Neither process knows of the other, and neither waits for it.
- Each is handed the pins that it names, and can touch no others.

**Try it:** put `40` in the place of `400`. The small light flickers, and the button answers as before.

## On a real Pico

[A button](../guide/4-a-button.md), of the first steps, has the wiring with the number of each pin, and
[the first page](../guide/1-first-blink.md) says how a program gets onto the board. Nobody has yet tried these three
programs with a real button and a real light.

## What next

- [Reading a button](../language/buttons.md) has other ways to wire one, and how to be told of a press in the place of
  asking.
- [Processes, messages and time](../language/processes.md) says how two processes talk with each other.
- [Two things at once](../guide/5-two-things-at-once.md) counts the presses and says them on your computer.
