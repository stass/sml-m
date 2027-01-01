# 1. The first blink

At the end of this page a light on your desk goes on and off, twice in every second. You need the
Pico, its cable, the breadboard, an LED, a resistor and two wires.

## 1. Get SML/M

**There is no download yet.** Until there is one, somebody who has built programs before
[makes the file](../download.md#make-the-file-yourself) for you. The steps stay the same.

SML/M is one file for your computer. Unpacked, it is a directory: programs that you type in the
terminal, a file for each board, and examples. Nothing is installed. To be rid of it, delete the
directory.

Open the terminal: hold Command, press the space bar, type `Terminal`, and press Return.

**Which file?** There is one for each of the two kinds of Mac. Type `uname -m` in the terminal: it answers `arm64`
or `x86_64`, and the name of your file has the same word before `.tar.gz`.

Then type each line of this box, and press Return after each. In the place of `ADDRESS` put the address of the file, and
in the place of `FILE` its name, which the address ends in:

```sh
cd ~
curl -fLO ADDRESS
shasum -a 256 FILE
```

**Do not fetch the file with a browser.** macOS then refuses to start the programs in it.
[Why, and what to do then](../download.md#what-macos-says-of-the-programs).

The last line prints 64 digits and letters. They must be those that stand beside the address. If they
are not, the file was damaged or changed on the way: delete it and fetch it again.

Now unpack it and go into the directory, which is called as the file without `.tar.gz`:

```sh
tar -xzf FILE
cd DIRECTORY
export PATH="$PWD/bin:$PATH"
```

The last line tells the terminal where the programs are. **A new terminal window does not know it.** In
each one, go to this directory with `cd` and type that line again.

## 2. Put SML/M on the Pico, once

1. Unplug the Pico. Hold its button BOOTSEL down, plug the cable in, and let go. The Pico now waits for
   a file.
2. In the terminal, still in SML/M's directory, type:

```sh
picotool load -v -x firmware/smlmicro-0.1-dev-pico.uf2
```

It ends by saying that the board was restarted. If the cable came out before that, do both steps again.

## 3. Join the light

**Unplug the Pico first**, now and each time you change a wire.

A breadboard joins its holes in short rows of five. Whatever stands in one row is joined. The gap in the
middle parts the rows of one side from those of the other. The long lines of holes at the edges are not used here.
Push the Pico in across the gap, with its USB
socket at the end of the board, so that the pins of its two sides are apart.

Then make this chain:

```
 GP15 ---- resistor ---- long leg [LED] short leg ---- GND
```

| Join | To |
|---|---|
| `GP15`, pin 20: left side, the last one at the bottom | one leg of the resistor |
| the other leg of the resistor | the LED's long leg |
| the LED's short leg | `GND`, pin 18: left side, third from the bottom |

"Top" is the end with the USB socket, and "left" is as you see it from above with that end up. Count the pins:
their names are printed on the back of the Pico, which you do not see now. [The picture of all 40](../pico.md)
shows them from above.

- Give each place where two parts meet a row of its own, and join the pins to these rows with the wires.
- Never leave the resistor out. It protects the LED and the Pico.

Plug the Pico in again, this time without holding the button.

## 4. Make it blink

```sh
cd ~
smlm new blink
```

`smlm new` makes a directory with two files, and says so:

```text
Made blink/blink.sml, the program, and blink/blink.toml, which names the LED's pin.
To put it on your board: cd blink && smlm run
```

Before you do that, one thing has to be changed. The second file names the pin `D7`, which another board has
and yours has not:

```sh
cd blink
nano blink.toml
```

`nano` is a small editor inside the terminal. Go with the arrow keys to this line,

```toml from
led = "D7"
```

and make it

```toml to
led = "GP15"
```

Leave what follows the `#` as it is: it is a note for people. Hold Control and press O, then press Return:
the file is saved. Hold Control and press X: you are back. Any other editor for programs will do. Do not
take TextEdit: it can turn the straight quotes `"` into curly ones, which are refused.

Now put the program on the board:

```sh
smlm run
```

```text
Built blink, 976 bytes.
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Running. led is GP15. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
```

The light blinks. (A Pico W or WH says "Raspberry Pi Pico W" in the second line.)

Hold Control and press C. The terminal is yours again, and the light goes on blinking: the program is
on the Pico now. Plug the Pico into a phone charger, and it blinks there too.

To take the program off the board:

```sh
smlm stop
```

```text
Stopped. The board has no program and starts none at power on.
```

Type `smlm run` to have it back.

## When it does not work

| What you see | What to do |
|---|---|
| The light stays dark, and the terminal says `Running.` | Unplug the Pico and turn the LED around: it works one way only. Then look whether each wire stands in the row that you meant |
| It still stays dark, on a Pico without a W in its name | Write `led = "LED"` in `blink.toml` and run it again. That is the small light on the Pico itself. If it blinks, the fault is in the wires or the LED. Write `GP15` again then |
| "command not found: smlm" | This is a new window. Go to SML/M's directory and type the line with `PATH` again |
| `this board has no` ... `D7` | `blink.toml` still says `D7`, or was not saved |
| `No board found.` or anything else about the board | [When it does not work](when-it-does-not-work.md) |

Next: [What the words mean](2-what-the-words-mean.md)
