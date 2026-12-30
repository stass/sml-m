# 5. Two things at once

At the end of this page the light blinks, and at the same time the program counts how often you press the
button. The wires stay as they are.

## Why one is not enough

While the blinking program waits, it does nothing else. If it also had to watch the button, it would miss a
press during each wait. So we make two processes. **A process is a program of its own inside your program.**
Each does its steps in its own time, and while one waits, the other goes on.

## The program

```sh
cd ~
smlm new together
cd together
```

The project file, `together.toml`, names the two processes at its end:

```toml together.toml
libraries = ["button"]

[devices]
button = { at = "GP14", pull = "up" }
led = "GP15"

[[process]]
entry = "main"

[[process]]
entry = "listener"
```

`entry` is the name with which a process begins. Until now there was one, `main`, and nothing had to be said.
Each process has a `[[process]]` of its own, with two brackets on each side.

The program, `together.sml`:

```sml together.sml
(* The first process blinks. *)
fun blink led =
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
   blink led)

fun main {led : Pin.output} = blink led

(* The second counts the presses.  n is the number of the next one. *)
fun count (button, state, n) =
  let
    val state = Button.step (state, Button.down button)
  in
    Process.sleep (Time.fromMilliseconds 10);
    if Button.pressed state then
      (Log.line ("press " ^ Int.toString n);
       count (button, state, n + 1))
    else
      count (button, state, n)
  end

fun listener {button : Pin.input} = count (button, Button.released, 1)
```

```sh
smlm run
```

The light blinks. Press the button twice, and the terminal shows a line for each press:

```text
listener: press 1
listener: press 2
```

Press as often as you like. The light does not lose its beat.

What is new:

- `Log.line` shows a line of text in the terminal, behind the name of the process that says it. It is the best
  way to find out what a program is doing.
- A text stands between `"` and `"`. `^` joins two texts.
- `Int.toString n` makes a text of the number `n`. After a press `count` begins again with `n + 1`, one more.
- Each process names what it needs from the board: `main` the light, and `listener` the button. A device
  belongs to one process.

`smlm run` shows these lines until you press Control and C. The program goes on without anybody who reads
them.

## When it does not work

| What you see | What to do |
|---|---|
| The light blinks, and no line comes | The button: see the end of [page 4](4-a-button.md#when-it-does-not-work) |
| A message with `names no value` in it | The name behind `entry` is not that of a `fun` in the program |

Next: [A sensor](6-a-sensor.md)
