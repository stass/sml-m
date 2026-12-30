# 2. What the words mean

At the end of this page you can read the program that blinks, and the light flashes as you want it.

Open the program. In a new terminal window, first do what [page 1](1-first-blink.md#1-get-smlmicro) says of
new windows.

```sh
cd ~/blink
nano blink.sml
```

## Notes

What stands between `(*` and `*)` is a note for people. The board never sees it.

## One step after another

```sml
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
```

These are four steps. They are done from the top to the bottom, with a `;` between each and the next.

| Step | What it does |
|---|---|
| `Pin.set (led, true)` | Puts power on the pin of `led`: the light is on |
| `Process.sleep (Time.fromMilliseconds 250)` | Waits 250 milliseconds. A second has 1000 of them |
| `Pin.set (led, false)` | Takes the power away: the light is off |

`Pin.set` and `Process.sleep` are things that SMLMicro can do already. What stands behind such a name is
what it works on: `Pin.set` needs to know which pin, and whether on or off. `true` means yes, and `false`
means no.

## A name for the steps

```sml
fun blink led =
```

`fun` gives steps a name of your own. From here on, `blink` means the steps between the big parentheses.
`led` is what `blink` works on, as `250` is what the waiting works on.

## Again and again

```sml
   blink led)
```

The last step of `blink` is `blink`. So when the light has gone on and off once, it all begins again, and
it never ends.

## Where it begins

```sml
fun main {led : Pin.output} = blink led
```

The board starts with `main`, and `main` does `blink`. Every program has a `main`.

The words in the braces say what the program needs from the board: one pin, called `led`, that the program
switches. That is a `Pin.output`. Which pin it is stands in the other file, `blink.toml`:

```toml
[devices]
led = "GP15"
```

`led` is the same name in both files. If you join the LED to another pin, change this line, and the
program stays as it is.

## Now you

The light should give a short flash and then stay dark for longer. Which of the two numbers is the time
in the light, and which is the time in the dark?

The first is behind `Pin.set (led, true)`, so it is the light. Change the two lines:

```sml from
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
```

```sml to
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 50);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 950);
```

Save the file, leave the editor, and put the program on the board:

```sh
smlm run
```

The new program takes the place of the old one. The light flashes once a second. Try other numbers.

## When it does not work

| What you see | What to do |
|---|---|
| The light does what it did before | The file was not saved. In `nano`, Control and O, then Return |
| A message that begins with `smlmc build:` | A letter or a sign was lost. The next page explains such messages |

Next: [A change, and a mistake](3-a-change-and-a-mistake.md)
