# Programs on the nRF52840 Dongle

The Dongle gets SMLMicro's firmware once. After that `smlm run` loads a program over
the Dongle's own USB plug, `smlm stop` removes it, and the program starts whenever the
board gets power.

## Install the firmware, once

1. Plug the Dongle in and press its RESET button. The colored light pulses red: the
   board is in the loader that Nordic put on it.
2. In Nordic's nRF Connect for Desktop open the Programmer, select the device, add the
   file `dongle_ready.hex` and press Write.
3. The board starts by itself. The computer now has a serial port of a device named
   "SMLMicro nrf52840dongle". No light of the board is on.

Installing the firmware, the same one again included, removes the program that was on
the board. So does a visit of Nordic's program to the board's loader that ends without a
new firmware. If you pull the plug while Nordic's program still writes, install again, and
run `smlm stop` once if you want to be sure that nothing old starts.

`make zephyr-dongle` builds the file ([how to build](howto.md)).

### The next firmware, without the button

Once SMLMicro's firmware is on the board, the computer can open Nordic's loader itself:
set the speed of the board's serial port to 1200 baud. On macOS:

```sh
stty -f /dev/cu.usbmodem1101 1200
```

On Linux:

```sh
stty -F /dev/ttyACM0 1200
```

Put the name of your board's port there: `ls /dev/cu.usbmodem*` lists the ports on
macOS, `ls -l /dev/serial/by-id/` on Linux with the names of their devices. Close any
serial terminal that has the port open first. If Linux says "Permission denied", your
user may not open serial ports: see its group with `ls -l /dev/ttyACM0`, and join it.
The port then goes away and the light pulses red; go on with step 2 above. Any other
speed does nothing.

Your program stops at once. If you change your mind, unplug the board and plug it in
before you open Nordic's program, and yours starts again. An installation removes it,
and so does a visit of Nordic's program that ends without one.

## Run a program

```sh
smlm new blink
cd blink
```

Change the pin in `blink.toml` from `"D7"` to `"LD1"`, the green light, and run it:

```sh
smlm run
```

`smlm` finds the board, loads the program, and says that it runs. Ctrl-C ends `smlm`
and not the program. `smlm stop` removes the program.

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

Whoever can reach the Dongle's USB can replace its program, as with any board of a
hobbyist's. So can any program on your computer that may open the serial port, and it
can replace the firmware too, without a hand on the board. The serial port has the
vendor and product numbers of Zephyr's samples, 0x2FE3 and 0x0004, until SMLMicro has
numbers of its own, so `smlm` also opens the port of another board that runs such a
sample. It writes nothing to a port that does not say SMLMicro.
