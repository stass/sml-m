# The download, and the file for each board

How to fetch SML/M and unpack it is told on [the first page of the guide](guide/1-first-blink.md#1-get-smlm).
This page has the rest: which computers it runs on, which file is for which board, what to do when the way to the
board was cut, and what macOS says of the programs.

## Is there one for your computer?

| Your computer | |
|---|---|
| A Mac with macOS 14 or later | Yes, though we have [tried it only on macOS 26](#on-macos-14-and-15). Type `uname -m` in the terminal: a file whose name ends in `arm64` is for a Mac that answers `arm64`, and one that ends in `x86_64` for a Mac that answers that |
| A Mac with an earlier macOS | Not yet |
| Linux, FreeBSD | Not yet. The programs can be [built from source](#on-linux) |
| Windows | No |

### On macOS 14 and 15

The programs are built for macOS 14 and later, and each part of them is checked for that. We had no Mac with macOS 14 or
15 to start them on: everything was tried on macOS 26. If a program does not start on yours, or stops with words about a
symbol or a library that is not found, please tell us which macOS you have and what it said.

## Which file is for your board

A board gets SML/M once, by a file from the directory `firmware`. Your own programs come
after that with `smlm run`. Each page takes you from the board in its box to a first
program that runs on it.

| Board | File in `firmware/` | Go on at | Tried on a board |
|---|---|---|---|
| Raspberry Pi Pico or Pico W | `smlmicro-0.1-dev-pico.uf2` | [The guide](guide/README.md) | Programs run on a Pico W, and a kit's small screen, distance sensor, motion sensor, DHT11, knob, joystick, servo and ring of color LEDs work with it. A plain Pico was not tried |
| Adafruit KB2040, experimental | `smlmicro-0.1-dev-kb2040.uf2` | [The guide](guide/README.md), with the changes [below](#the-guide-with-a-kb2040-or-a-feather) | Programs that switch four of its pins run, with a firmware made for measuring |
| Adafruit Feather RP2040 DVI, experimental | `smlmicro-0.1-dev-feather-rp2040-dvi.uf2` | the same | Its color LED burns as a candle, shows colored sparks and goes through the rainbow, by eye. A program for its red LED runs; what that LED showed was not written down |
| BBC micro:bit V2 | `smlmicro-0.1-dev-microbit.hex` | [The micro:bit](microbit.md) | Programs run, and its motion sensor works. Over Bluetooth a laptop read `battery`, and another board connected to `thermometer`. Nobody has watched its lights yet, heard its speaker, nor tried its microphone |
| BBC micro:bit V2, for programs with Bluetooth | `smlmicro-0.1-dev-microbit-bluetooth.hex` | [The micro:bit](microbit.md) | Programs run, and its motion sensor works. Over Bluetooth a laptop read `battery`, and another board connected to `thermometer`. Nobody has watched its lights yet, heard its speaker, nor tried its microphone |
| Nordic nRF52840 Dongle | `smlmicro-0.1-dev-nrf52840-dongle.hex` | [The Dongle](dongle.md) | `blink` runs. Over Bluetooth a laptop read `battery` and set the color of `rgb_lamp`, whose light nobody has watched yet |
| Nordic nRF54L15-PDK | `smlmicro-0.1-dev-nrf54l15-pdk.hex` | [The nRF54L15-PDK](nrf54l15.md) | Programs run. `lamp` says that it sends over Bluetooth, but no other device has received it yet |
| Raspberry Pi Pico 2 | `smlmicro-0.1-dev-pico2.uf2` | [The Pico 2](pico2.md) | `blink` runs with either of the board's two files. With nothing wired, tests measured its waves, its analog inputs and the signal for a strip of LEDs. Nobody has watched a light on it yet |
| Pimoroni Interstate 75 W with an RP2350 | `smlmicro-0.1-dev-interstate75w.uf2` | [The Interstate 75 W](interstate75w.md) | `flames` burns on a panel of 64 by 32 LEDs, and an earlier form of the tutorial's Asteroids-style game ran on it, so far with a test firmware and not with a file of the download |
| LilyGO T-Deck or T-Deck Plus, not the T-Deck Pro | `smlmicro-0.1-dev-t-deck.bin` | [The T-Deck](t-deck.md) | `smlm install` works on a T-Deck Plus, its keyboard, trackball and screen work, and the game `wall` was played on it |

**What the last column leaves out is not tried.** [The whole list](tried.md) has every example, library and
part too. The Pico 2 and the Interstate 75 W have a second file each, `smlmicro-0.1-dev-pico2-riscv.uf2` and
`smlmicro-0.1-dev-interstate75w-riscv.uf2`: [the Pico 2's page](pico2.md#what-the-chip-has-and-smlm-does-not-use) says what it is for.

Take the file of your own board and no other. Boards that look alike have their pins in
other places, and a file for another board may drive a pin that is joined to something
else on yours.

To see that the files are whole, type this in SML/M's directory. It says `OK` for each:

```sh
(cd firmware && shasum -a 256 -c SHA256SUMS)
```

### The guide with a KB2040 or a Feather

The steps are those of the guide, with this board's file in the place of the Pico's. The pins have other names and
places: take those that are printed beside them, on the KB2040 `D7` and `D5` for the light and the button, on the
Feather `9` and `5`. On the KB2040 the button to hold is printed BOOT. A screen goes to the pads `SDA` and `SCL`, and
its power is `3V`. For the sensor of page 6 take another pad that is free, such as `D6` on the KB2040 and `6` on the
Feather, and write its name for `GP17`; for the buzzer of page 8 one more, for `GP16`.

## When the copy to the board was cut

The cable came out, or the computer went to sleep, while the file was on its way to the
board. The board is not broken. It may do nothing, or run what it had before. Do not drag
the file a second time as things are: start again from the beginning. These steps follow from
how the boards take a file; we have not pulled the cable on each of them.

- **KB2040, Pico, Feather, Pico 2, Interstate 75 W:** unplug the board, hold its button BOOT
  or BOOTSEL down, plug it in, let go, and give it the file again.
- **micro:bit:** unplug it, plug it in without holding its button, and drag the file onto
  the drive MICROBIT again.
- **nRF52840 Dongle:** unplug it and plug it in. If the light does not pulse red, press RESET.
  Then write the file again with Nordic's program.
- **nRF54L15-PDK:** unplug it, plug it in, and write the file again with the tool that you used.
- **T-Deck:** if the cable is out, plug it in. Do not press RST or use the board. Type `smlm install` again as before,
  until it says that SML/M is installed. [Its page](t-deck.md#2-install) says what else to do.

The program that you had on the board is gone then, and `smlm run` puts it back. The files
on your computer are not touched.

## What macOS says of the programs

SML/M's programs are not signed with an Apple developer's account. macOS does not
know them, and says so when they came through a browser: a browser marks each file that it
fetches, the programs that come out of the file have the mark too, and macOS refuses to
start a program that is marked and not signed. That message is about the missing
signature. It does not say that something was found in the program.

A file that `curl` fetched has no mark, and its programs start.

If you used the browser, delete the file and the directory, and [fetch it in the terminal](guide/1-first-blink.md#1-get-smlm). The other
way is through macOS's settings: start the program, let macOS refuse it, open System Settings, then
Privacy & Security, press Open Anyway, and give your password. You may have to do it for each
of the four programs and once more for a library. We have not tried that way. Apple
[warns against it](https://support.apple.com/guide/mac-help/mh40616), and rightly: do it only for a
file whose origin you know.

## On Linux

There is no file for Linux yet, and no board has been tried on it. For whoever builds the
programs from source: Linux keeps USB devices and serial ports from a person's programs until
a rule allows them. `make linux-device-rule` writes the rule, a file named `60-smlmicro.rules`,
and says where. In the directory with that file:

```sh
sudo cp 60-smlmicro.rules /etc/udev/rules.d/
sudo udevadm control --reload
```

Then unplug the board and plug it in. The rule is for whoever sits at the computer, and for
the devices alone that `smlm` looks for. It also keeps ModemManager, which many a Linux has,
from asking your board whether it is a modem.

## Make the file yourself

This is for somebody who has built programs from source before. If you have not, ask such a
person to do it for you, on a Mac with the same kind of processor as yours. It takes the tools
under "Building and checking" in the repository's README, Python 3.13 or 3.14, and the
[Arm Toolchain for Embedded](https://github.com/arm/arm-toolchain/releases) (here in
`~/toolchains/ATfE-23.1.0`). In a copy of the repository:

```sh
brew install picotool
eval $(opam env)
make fetch fetch-zephyr fetch-esp32s3 fetch-riscv32 fetch-archive BUILD="$HOME/smlmicro-build"
make archive-ocaml BUILD="$HOME/smlmicro-build"
make archive BUILD="$HOME/smlmicro-build" CC="$(brew --prefix llvm)/bin/clang" \
    ARM_TOOLCHAIN="$HOME/toolchains/ATfE-23.1.0"
```

`make archive-ocaml` fetches OCaml's source and builds it for macOS 14, which takes some minutes; once is enough.

The last line that `make archive` prints has 64 digits and letters and the file's name, `smlmicro-...tar.gz`. Copy the file to
the home directory, and go on [in the guide](guide/1-first-blink.md#1-get-smlm) behind its line `curl`.
