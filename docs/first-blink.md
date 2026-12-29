# Blink an LED

This page takes you from a board in its box to a blinking LED. You need to know
nothing about the language. It was tried on one computer, a Mac, with one board, an
Adafruit KB2040, and there as far as the messages go: the board said that it ran, but had no
LED wired to it.

## What you need

- An Adafruit KB2040 with its rows of pins soldered on, and a USB cable that carries
  data. Some cables only charge.
- An LED, a resistor between 220 and 1000 ohms, a breadboard and two wires.
- A terminal, and an editor for plain text.
- SMLMicro's directory for your computer, which so far has to be a Mac with macOS 26 or
  later: [Get SMLMicro](download.md) has it. In it are the program `smlm`, the program `picotool`, which `smlm` uses to reach
  the board, and the file `firmware/smlmicro-0.1-dev-kb2040.uf2` for the board.

For a board with another chip, such as a micro:bit or a Pico 2, there is
[a page of its own](download.md#3-take-the-file-for-your-board). Two other files are for
other boards with the same chip:

| Board | File | A pin for the LED |
|---|---|---|
| Raspberry Pi Pico or Pico W | `smlmicro-0.1-dev-pico.uf2` | `GP7` |
| Adafruit Feather RP2040 DVI | `smlmicro-0.1-dev-feather-rp2040-dvi.uf2` | `9` |

With one of them, take its file in step 1, and its pin wherever this page says `D7`:
wire the LED there, and before the first `smlm run` open `blink.toml`, which step 3
makes, and write that pin for `"D7"`. The Pico's button is printed BOOTSEL.

On a Pico and on the Feather the name `LED` is the board's own LED, for which nothing
has to be wired. A Pico W has an LED too, but the chip for its radio holds it, so a
program cannot light it: `smlm run` then says that the board has no such pin.

**If you read this in SMLMicro's directory**, you have everything. Open a terminal in
that directory, the one with `bin` and `firmware` in it. So that the terminal finds `smlm`
and `picotool`, type this there, in every new window; without it you get `command not
found: smlm`:

```sh
export PATH="$PWD/bin:$PATH"
```

**If you do not have the directory**, [Get SMLMicro](download.md) says how you come by it.

## 1. Put SMLMicro on the board, once

1. Unplug the board. Hold its button BOOT down, plug the board in, and let go. The board
   now waits for a file.
2. In the terminal, in SMLMicro's directory, type:

```sh
picotool load -v -x firmware/smlmicro-0.1-dev-kb2040.uf2
```

It ends by saying that the board was restarted.

If the cable came out on the way, do both steps again, the unplugging too: half a file on the
board is no harm, but a second half behind it does not make it whole.

**Without picotool:** while the board waits, it also shows itself as a drive named `RPI-RP2`,
and dragging `smlmicro-0.1-dev-kb2040.uf2` onto that drive is meant to do the same. We have not
seen that work yet. On our Mac the drive was refused and went away at once, with nothing
copied, so a drive that is gone does not yet mean success.

## 2. Wire the LED

Unplug the board first. Then make this chain, each part joined to the next:

```
 board, pin 7 ---- resistor ---- long leg [LED] short leg ---- board, ground (G or GND)
```

- An LED has a long leg and a short one. The long leg goes to the resistor.
- Never leave the resistor out: it protects the LED and the board.
- Push the board into the breadboard across the gap in its middle. The five holes in a
  row on one side of the gap are joined, and the gap parts them from the other side. So
  whatever is to be joined goes into one such row: a wire in the row of pin 7 is joined to
  pin 7.

```
 the row of pin 7     wire 1, one end
 a free row           wire 1, other end     resistor, one leg
 a second free row    resistor, other leg   LED, long leg
 a third free row     LED, short leg        wire 2, one end
 the row of ground    wire 2, other end
```

Plug the board in again, this time without holding a button.

## 3. Make it blink

In the terminal:

```sh
cd ~
smlm new blink
cd blink
smlm run
```

`smlm new` makes a directory with two files. `blink.sml` is the program, and
`blink.toml` says which pin the LED is on. `smlm run` puts the program on the board, and
says:

```
Built blink, 976 bytes.
Found: KB2040 running SMLMicro 0.1-dev.
Running. led is D7. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
```

The LED goes on and off again twice in every second. If it stays dark, turn the LED around: it works one way
only. Then check that the wire is in the row of pin 7.

Press Ctrl-C, that is, hold Control and press C. The LED goes on blinking. The
program stays on the board: it starts again whenever the board has power, from a phone
charger too. To take the program off the board, type
`smlm stop`.

## 4. Change the speed

Open `blink.sml` in your editor. This line is there twice:

```sml
   Process.sleep (Time.fromMilliseconds 250);
```

It waits for 250 thousandths of a second: once while the LED is on, and once while it is
off. Change both `250` to `100`, save the file, and type `smlm run` again, still in
the directory `blink`. The new program takes the place of the old one.

To keep the LED off for longer than it is on, write a larger number in the second line, the
one under `Pin.set (led, false);`.

For an exact rhythm, as of a clock, a pause is not enough: the time of the work between the
pauses is added to them. For that there are ticks, which `Process.sendEvery` asks for; see
[Waiting for messages](language/waiting.md).

## 5. Change the pin

Unplug the board, move the wire from the row of pin 7 to that of pin 5, and plug the board
in. Then open `blink.toml` and write `"D5"` for `"D7"`:

```toml
led = "D5"
```

Save the file and type `smlm run`. The names are those beside the pins: for pin 5 both
`"5"` and `"D5"` will do, and for A0 it is `"A0"`. The program itself does not change.

## What the messages mean

A message that begins with a file's name and a number, such as `blink.toml:2:`, is about that
line of that file. `smlmc`, which some begin with, is the part of SMLMicro that reads your
program; `smlm run` starts it.

**You wrote a pin that is not there:**

```
blink.toml:2: led = "D77": this board has no output pin D77. It has: ...
The board runs no program until this is put right.
```

Take one of the pins that it lists, and type `smlm run`.

**You wrote something that the language does not take.** The program that was on the board
before stays there and runs on. The text says the line, the place in the line and what is
wrong, and shows you the line with a mark under the place:

```
smlmc build: blink.sml:8:4: `Process` has no `slep`: did you mean `Process.sleep`?
8 |    Process.slep (Time.fromMilliseconds 250);
       ^^^^^^^^^^^^
```

Some of them need a word more:

- ``blink.sml:7:4: `Pin` has no `Set`: did you mean `Pin.set`?``: a name is written as it is
  spelled, capitals included.
- ``blink.sml:8:41: type mismatch in the argument of `Time.fromMilliseconds`: expected int,
  found real; an int is a whole number, written without a point; `Real.ceil`, `Real.floor`,
  `Real.round` or `Real.trunc` makes an int of a real``: write 250, not 2.5. The functions are for a number
  that your program calculates.
- ``blink.sml:8:4: what stands here is no function but a value of type unit, and what follows
  it at 9:4 is read as its argument: a `;` is probably missing after it, or, between `let` and
  `in`, `val _ =` before what follows``: put a `;` at the end of line 8. The rest is for
  programs with `let` in them.
- ``blink.sml:14:1: syntax error: `fun` is not expected here: a `)` is missing, for the `(` at
  7:3 is still open``: the `)` belongs somewhere between these two places. Here it is the last
  one of line 11.
- Another `type mismatch`, or a `cyclic type`, that is long and makes no sense: look for a
  missing `;` at the end of that line or of one above it.

**`smlm` does not reach the board:**

- `No board found. Plug one in with a cable that carries data. If it does not run SMLMicro
  yet, hold BOOTSEL while you plug it in.` Try another cable. BOOTSEL is the button that the
  KB2040 calls BOOT.
- `This board does not run SMLMicro yet.` Do step 1.
- `2 boards found:` and a list. See [Several boards](#several-boards).
- `No board fits "...".` None of the boards in the list has what you wrote after `--board` in
  its name, nor is it a port or a USB place. A board that you plugged in with its button held
  has no name there: write its USB place.
- `Another command is using the board, such as an smlm run in another window:` and the board.
  Press Ctrl-C there. For another board than that one, see
  [Two boards at once](#two-boards-at-once).
- `picotool is missing. Get it with: brew install picotool` Type what it says.

## Several boards

You need not unplug any. With more than one board attached, `smlm run` and `smlm stop` show
them and ask which one you mean:

```
2 boards found:
  1. /dev/cu.usbmodem1101: KB2040 running SMLMicro 0.1-dev
  2. USB place 20-2.3: RP2040 in its loader
Which one? Type its number, or only Return to change none:
```

Type the number and Return. The other boards are left as they are. To say it at once, write a
part of the board's name, which may be in small letters, or its port:

```sh
smlm run --board kb2040
smlm stop --board cu.usbmodem1101
```

Two boards with one name you tell apart by the port. A board that you plugged in with its
button held shows no name and no port. It is `RP2040 in its loader`, and what differs
between two of them is the USB place, the number of the socket: `--board 20-2.3`. If you
unplug a board while `smlm` asks, it ends and you run it again with a new list. To see
which is which, run `smlm run`, press Return, plug one of them into another socket with its
button held, and run it again: the place that changed is that board's.

A script is never asked. Without `--board` it gets the list and an error.

Leave the board in its socket until `smlm run` says `Running.` The board starts again on the
way, and `smlm` knows it by the socket.

### Two boards at once

`smlm run` stays with its board and shows what the program says. Meanwhile you can use another
board from another window:

```sh
smlm run --board cu.usbmodem2101
```

Each `smlm` has one board, and leaves alone the one that another `smlm` has. Without `--board`
it shows you which one that is, and asks before it takes the other. (While a board restarts
during a load, `smlm` cannot see it: name your board then.) It looks so:

```
1 board found:
  1. /dev/cu.usbmodem2101: KB2040 running SMLMicro 0.1-dev
Another command is using this board, which is left alone:
  /dev/cu.usbmodem1101: an RP2040
To reach it, end the command that is using it with Ctrl-C, and run this again.
Which one? Type its number, or only Return to change none:
```

While `smlm` looks for boards, or asks you, it has all that are free for that time. If you start
two at the same moment, give each its board's port or USB place with `--board`: then neither
looks at the other's.

## A board that does not answer

No program that you write can damage SMLMicro on the board. If yours fails or never ends,
correct it and type `smlm run`.

If `smlm run` still does not reach the board, try these in turn until one works:

1. Unplug the board, plug it in, and type `smlm run`.
2. Unplug it, hold BOOT while you plug it in, and type `smlm run`. This works whatever your
   program does.
3. Do step 1 of this page again. The board then has SMLMicro afresh and no program; your
   files on the computer are not touched, and `smlm run` puts the program back.

To use a pin for a relay or a motor, read first
[what a pin does when your app ends](language/devices.md).
