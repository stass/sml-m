# The nRF52840 Dongle, and a lamp that a phone sets

This page takes you from a new Dongle to a light whose color you set from your phone,
with nothing to wire. You need to know nothing about the language. The board gets
SML/M's firmware once. After that `smlm run` loads a program over the Dongle's own USB
plug, `smlm stop` removes it, and the program starts whenever the board gets power.

**Tried on the Nordic nRF52840 Dongle:** Programs loaded by `smlm run`: `blink`; `restart` and `rgb_lamp`, at whose lights nobody looked; a laptop heard `beacon`, read `battery` and set the color of `rgb_lamp`; and with an earlier firmware one that started again after the board was unplugged.

`rgb_lamp` is the lamp of this page. A laptop has connected to it, set colors and read them back. Not tried,
or tried with no record of it: a phone, the colors by eye, and any step on Linux. [The list](tried.md) has the rest.

## What you need

- A Nordic nRF52840 Dongle (PCA10059) and a USB port that it fits.
- Nordic's program [nRF Connect for Desktop](https://www.nordicsemi.com/Products/Development-tools/nRF-Connect-for-Desktop)
  on the computer, once, for the firmware.
- Nordic's app [nRF Connect for Mobile](https://www.nordicsemi.com/Products/Development-tools/nRF-Connect-for-mobile)
  on a phone.
- SML/M's directory for your computer: [Get SML/M](guide/1-first-blink.md#1-get-smlm). In it is the file for the
  board, `firmware/smlmicro-0.1-dev-nrf52840-dongle.hex`. Open a terminal in the directory, and
  type this in every new window:

```sh
export PATH="$PWD/bin:$PATH"
```

## 1. Install the firmware, once

1. Plug the Dongle in and press its RESET button, not the button SW1. The colored light
   pulses red: the board is in the loader that Nordic put on it.
2. In nRF Connect for Desktop open the Programmer, select the device, add the file
   `smlmicro-0.1-dev-nrf52840-dongle.hex` and press Write.
3. The board starts by itself. The computer now has a serial port of a device named
   "SML-M nrf52840dongle". No light of the board is on.

Installing the firmware, the same one again included, removes the program that was on
the board. So does a visit of Nordic's program to the board's loader that ends without a
new firmware. If you pull the plug while Nordic's program still writes, install again, and
run `smlm stop` once if you want to be sure that nothing old starts.

## 2. Put the lamp on the board

The lamp is a directory of two files, [`examples/rgb_lamp`](../examples/rgb_lamp): the
program and the project file, which names the three parts of the board's colored light and
the name that a phone shows. Copy it, and run it from inside the copy:

```sh
cp -R examples/rgb_lamp my_lamp
cd my_lamp
smlm run
```

A few seconds later it has said this:

```
Built rgb_lamp, 1,884 bytes.
Found: nRF52840-Dongle running SML/M 0.1-dev.
Running. blue is LD2B, green is LD2G, red is LD2R. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
A phone finds the board as "Color lamp".
```

The last line comes about a second after the others, once the radio has started. The light
stays dark until a phone writes a color. To give the board a name of your own, change
`name = "Color lamp"` in `rgb_lamp.toml` and run `smlm run` again.

In place of the last line there can be another:

- `A phone is connected to the board, whose name is "Color lamp".` Somebody's phone was
  faster. While it stays connected no other phone finds the board.
- `The board's radio did not start, so no phone finds the board.` or `The board's radio
  started, but the board does not advertise, so no phone finds it.` The program runs all the
  same. Do as the message says.
- `The board has not said what became of its radio.` The board stopped answering, as when it
  was unplugged. Plug it in and run `smlm run` again.

If the command says instead that `this board has no device of the kind
Bluetooth.characteristic`, its firmware is an earlier one: install the newer one.

## 3. Set the color from a phone

A color is three bytes, for red, green and blue, each from `00`, which is off, to `ff`. Written
one behind the other as hexadecimal digits, `ff0000` is red, `00ff00` green, `0000ff` blue,
`ff5000` orange and `000000` dark.

1. Turn Bluetooth on and start nRF Connect. On an Android phone, from Android 6 on, the
   app needs the permission for the location to find anything, and the phone's location
   service has to be on.
2. If the list of devices stays empty, tap the Play icon in the upper right corner. Look for
   `Color lamp`; the filter above the list finds it by its name.
3. Connect to it. On an iPhone choose the tab **Client** then.
4. The app shows the board's services. The lamp's has no name that the app could know, only
   a number: `321630de-24e1-5ba1-918f-d611654781c7`. Open it. The one value in it is the
   color, `a8678006-ffa2-5d1a-8ead-4d95cb616e23`, which can be read and written.
5. Tap the arrow that points up, beside the value. The app asks what to write.
6. Give it the three bytes of a color, as bytes and not as text. On an iPhone the app asks
   for the type of what you type; its button is **Write**. On Android the button is
   **SEND**.

The light takes the color at once, and reading the value gives the three bytes back. Written
as text, `ff5000` is six bytes, and the board refuses more than three. The lamp passes over
fewer than three.

These steps follow Nordic's pages for the app
([Android](https://github.com/NordicSemiconductor/Android-nRF-Connect/tree/main/documentation),
[a sample for Android and iPhone](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/samples/bluetooth/peripheral_uart/README.html)).
Those pages show how text is written, and do not say how each app is told that the digits
are bytes: look for a type with "byte" or "hex" in its name.

The color is kept while the board has power and the program runs. Unplugged, the board forgets it:
the light stays dark at the next start until a phone writes a color again. **Anybody nearby can do the
same:** there is no password and no pairing.

## When the phone does not find the board

- Did `smlm run` say `A phone finds the board as`? If not, the last section has what to do.
- Is another phone or computer connected? The board shows itself again when that one has
  let go. In nRF Connect, disconnect.
- Is the phone allowed to look? See step 1 above.
- Did you press RESET since? Then the light pulses red and no program runs: unplug the
  board and plug it in.
- Does the phone show an earlier program's name or values? Disconnect and connect again. The
  board tells every phone that its values can change from one program to the next. Nordic's
  pages do not say how the app is made to read them again, and it was not tried.

## Write your own program

```sh
smlm new blink
cd blink
```

Change the pin in `blink.toml` from `"D7"` to `"LD1"`, the green light, and run it:

```sh
smlm run
```

`smlm` finds the board, loads the program in the place of the one before, and says that it
runs. Ctrl-C ends `smlm` and not the program. `smlm stop` removes the program. With several
boards attached it asks which one you mean: see [More than one board](guide/when-it-does-not-work.md#more-than-one-board).

`examples/` has more programs with Bluetooth: `lamp` sets the brightness of one light, and
runs here with `led = "LD2B"` in the place of `"LED1"`; `beacon` and `thermometer` tell a
phone the temperature of the chip. Every pin at the edge can be an end of
[a serial line](language/serial.md). Of a program without Bluetooth `smlm run` says nothing
about a phone.

## A newer firmware, without the button

Once SML/M's firmware is on the board, the computer can open Nordic's loader itself:
set the speed of the board's serial port to 1200 baud. On macOS:

```sh
stty -f /dev/cu.usbmodem1101 1200
```

On Linux, where it was not tried:

```sh
stty -F /dev/ttyACM0 1200
```

Put the name of your board's port there: `ls /dev/cu.usbmodem*` lists the ports on
macOS, `ls -l /dev/serial/by-id/` on Linux with the names of their devices. Close any
serial terminal that has the port open first, and end an `smlm run` with Ctrl-C. If Linux
says "Permission denied", your user may not open serial ports: see its group with
`ls -l /dev/ttyACM0`, and join it. The port then goes away and the light pulses red; go on
with step 2 of the installation. Any other speed does nothing.

Your program stops at once. If you change your mind, unplug the board and plug it in
before you open Nordic's program, and yours starts again. An installation removes it,
and so does a visit of Nordic's program that ends without one.

## RESET does not start the program

On this board the RESET button opens Nordic's loader, which knows nothing of your
program: the light pulses red and `smlm` finds no board. To start the program again,
unplug the board and plug it in. `smlm run` and `smlm stop` need no button.

## If it does not work

- **No board found.** If the light pulses red, unplug the board and plug it in. If a
  serial terminal has the port open, close it. A terminal that is set to 1200 baud opens
  Nordic's loader: choose another speed.
- **The board does not answer.** Unplug it, plug it in and try again. If that does not
  help, install the firmware again.
- **`SML/M itself failed`.** Please report it. The board started again by itself
  and did not start your program. Type the same `smlm run` again.
- **The radio did not start.** Unplug the board, plug it in and run `smlm run` again. The
  board gives no reason; if it stays so, please report it.

Whoever can reach the Dongle's USB can replace its program, as with any board of a
hobbyist's. So can any program on your computer that may open the serial port, and it
can replace the firmware too, without a hand on the board. The serial port has the
vendor and product numbers of Zephyr's samples, 0x2FE3 and 0x0004, until SML/M has
numbers of its own, so `smlm` also opens the port of another board that runs such a
sample. It writes nothing to a port that does not say SML/M.
