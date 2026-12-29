# Get SMLMicro

SMLMicro is one file for your computer. Unpacked, it is a directory with the programs
that you type in the terminal, the file for each board, examples and these pages. Nothing
is installed, and to be rid of it you delete the directory.

**There is no download yet.** Until there is one, somebody who has built programs before
[makes the file](#make-the-file-yourself). From step 2 on, everything is the same.

## 1. Is there one for your computer?

| Your computer | |
|---|---|
| A Mac with macOS 26 or later | Yes. Type `uname -m` in the terminal: a file whose name ends in `arm64` is for a Mac that answers `arm64`, and one that ends in `x86_64` for a Mac that answers that |
| A Mac with an earlier macOS | Not yet |
| Linux, FreeBSD | Not yet. The programs can be [built from source](#on-linux) |
| Windows | No |

## 2. Fetch it and unpack it

Do this in the terminal and not with a browser, for a reason that is
[below](#what-macos-says-of-the-programs). Put the address of the file in the place of
`ADDRESS`, and the file's own name, which the address ends in, in the place of `FILE`:

```sh
cd ~
curl -fLO ADDRESS
shasum -a 256 FILE
```

The last line prints 64 digits and letters. Compare them with those that stand beside the address:
if they differ, the file is not the one that we made, so delete it. Then unpack it and go into the
directory, which has the file's name without `.tar.gz`:

```sh
tar -xzf FILE
cd DIRECTORY
export PATH="$PWD/bin:$PATH"
```

The last line tells the terminal where the programs are. Type it again, in the same
directory, in every new window. Then try one:

```sh
smlm new hello
```

It says `Made hello/hello.sml`, and you are ready for a board. If the terminal says
`command not found: smlm`, type the line with `PATH` again, in SMLMicro's directory.

## 3. Take the file for your board

A board gets SMLMicro once, by a file from the directory `firmware`. Your own programs come
after that with `smlm run`. Each page takes you from the board in its box to a light that
your program switches.

| Board | File in `firmware/` | Go on at |
|---|---|---|
| Adafruit KB2040 | `smlmicro-0.1-dev-kb2040.uf2` | [Blink an LED](first-blink.md) |
| Raspberry Pi Pico or Pico W | `smlmicro-0.1-dev-pico.uf2` | [Blink an LED](first-blink.md) |
| Adafruit Feather RP2040 DVI | `smlmicro-0.1-dev-feather-rp2040-dvi.uf2` | [Blink an LED](first-blink.md) |
| BBC micro:bit V2 | `smlmicro-0.1-dev-microbit.hex` | [The micro:bit](microbit.md) |
| BBC micro:bit V2, for programs with Bluetooth | `smlmicro-0.1-dev-microbit-bluetooth.hex` | [The micro:bit](microbit.md) |
| Nordic nRF52840 Dongle | `smlmicro-0.1-dev-nrf52840-dongle.hex` | [The Dongle](dongle.md) |
| Nordic nRF54L15-PDK | `smlmicro-0.1-dev-nrf54l15-pdk.hex` | [The nRF54L15-PDK](nrf54l15.md) |
| Raspberry Pi Pico 2 | `smlmicro-0.1-dev-pico2.uf2` | [The Pico 2 and the Interstate 75 W](rp2350.md) |
| Pimoroni Interstate 75 W with an RP2350 | `smlmicro-0.1-dev-interstate75w.uf2` | [The Pico 2 and the Interstate 75 W](rp2350.md) |

**The Interstate 75 W is not yet tried with its file, and the Pico 2 with a blinking program
only.** They have a second file each, whose name ends in `-riscv`: their page says what it is for. With no board at hand take a
KB2040: the most was tried on that one. How much was tried on yours, its page says.

Take the file of your own board and no other. Boards that look alike have their pins in
other places, and a file for another board may drive a pin that is joined to something
else on yours.

To see that the files are whole, type this in SMLMicro's directory. It says `OK` for each:

```sh
(cd firmware && shasum -a 256 -c SHA256SUMS)
```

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

The program that you had on the board is gone then, and `smlm run` puts it back. The files
on your computer are not touched.

## What macOS says of the programs

SMLMicro's programs are not signed with an Apple developer's account. macOS does not
know them, and says so when they came through a browser: a browser marks each file that it
fetches, the programs that come out of the file have the mark too, and macOS refuses to
start a program that is marked and not signed. That message is about the missing
signature. It does not say that something was found in the program.

A file that `curl` fetched has no mark, and its programs start.

If you used the browser, delete the file and the directory, and do step 2 in the terminal. The other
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
make fetch fetch-zephyr fetch-riscv32 fetch-archive BUILD="$HOME/smlmicro-build"
make archive BUILD="$HOME/smlmicro-build" CC="$(brew --prefix llvm)/bin/clang" \
    ARM_TOOLCHAIN="$HOME/toolchains/ATfE-23.1.0"
```

The last line that this prints has the 64 digits and letters of step 2 and the file's name,
`smlmicro-...tar.gz`. Copy the file to the home directory, and go on at step 2 without its line `curl`.
