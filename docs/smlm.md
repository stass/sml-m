# `smlm`, command by command

You have followed [the guide](guide/README.md) and know `smlm new`, `smlm run` and `smlm stop`. This page has the rest
of what `smlm` does, what `smlmc build` is for, and what their messages mean. Read what you need:

| You want to | |
|---|---|
| Begin a program | [`smlm new`](#begin-a-project) |
| Put it on a board, or on one of several | [`smlm run`](#put-a-program-on-a-board) |
| Take it off | [`smlm stop`](#take-the-program-off) |
| Put SML/M itself on a T-Deck | [`smlm install`](#put-smlm-on-a-t-deck) |
| Look for mistakes without a board, or make a file to give away | [`smlmc build`](#build-without-a-board) |
| Run a program on your computer | [`smlm` and a file](#run-a-program-on-this-computer) |
| Repeat a run of a test of SML/M itself | [`smlm --schedule`](#repeat-a-recorded-run) |
| Know what a message means | [Messages](#what-a-message-means) |
| Look up a command | [All commands](#all-commands) |
| Use `smlm` in a script | [Exit statuses](#exit-statuses) |

Under each command stands all that it prints. Where nothing stands, it prints nothing, and that means that all is well.
`Exit status` is a number for scripts, which the terminal does not show by itself. Where none is given, it is 0.

## Begin a project

```sh
smlm new lamp
```

```text
Made lamp/lamp.sml, the program, and lamp/lamp.toml, which names the LED's pin.
To put it on your board: cd lamp && smlm run
```

A project is a directory with two files of one name: `lamp.toml`, the project file, and `lamp.sml`, the program. Keep
one project in a directory. A name has at most 64 letters, digits, `-` and `_`, and begins with a letter.

`smlm new` never writes over anything:

```sh
smlm new lamp
```

```text
There is already something named lamp here, and it was left as it is. Take another name.
```

Exit status: 118

## Put a program on a board

On a Pico the LED of the guide is on `GP15`, so `lamp.toml` becomes:

```sh
cd lamp
```

```toml lamp.toml
[devices]
led = "GP15"
```

```sh
smlm run
```

```text
Built lamp, 976 bytes.
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Running. led is GP15. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.

The program runs on. To stop it: smlm stop
```

Exit status: 130

`smlm run` builds the project of the directory that you are in, looks for the board, writes the program into its memory
and starts it. Then it stays and shows [what the program says](language/log.md#what-smlm-run-shows) until the program
ends, the board is unplugged, or you press Ctrl-C, which is what happened above. The last line comes then, and the exit
status tells of the Ctrl-C.

If the program has a mistake, `smlm run` shows what `smlmc` says of it, and the board keeps what it had.

**One of several boards.** Behind `--board` write a part of the board's name, or its port or USB place as the list of
boards shows it. [More on that](guide/when-it-does-not-work.md#more-than-one-board).

```sh
smlm run --board pico
```

```text
Built lamp, 976 bytes.
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Running. led is GP15. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.

The program runs on. To stop it: smlm stop
```

Exit status: 130

If no board has that name, `smlm` lists those that are there. The name of your port is another one:

```sh
smlm run --board kb2040
```

```text
Built lamp, 976 bytes.
No board fits "kb2040". These are attached:
  /dev/cu.port0: Raspberry Pi Pico running SML/M 0.1-dev
Nothing was written.
```

Exit status: 118

**No board at all.** The program is built first, so this also tells you that it has no mistake:

```sh without a board
smlm run
```

```text
Built lamp, 976 bytes.
No board found. Plug one in with a cable that carries data. If it does not run SML/M yet, hold BOOTSEL while you plug it in. An nRF52840 Dongle whose light pulses red is in its own loader: unplug it and plug it in.
```

Exit status: 118

## Take the program off

```sh
smlm stop
```

```text
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Stopped. The board has no program and starts none at power on.
```

SML/M itself stays on the board. With several boards say which one:

```sh
smlm stop --board pico
```

```text
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Stopped. The board has no program and starts none at power on.
```

As you see, a board that has no program answers the same.

## Put SML/M on a T-Deck

A board needs SML/M itself once, before its first program. How it gets there is on the page of each board. `smlm
install` does it for boards with an ESP32-S3, and the only one that it knows so far is the LilyGO T-Deck.

It was tried on one T-Deck Plus, from a Mac. First copy what is on the board, which [the T-Deck's
page](t-deck.md#1-copy-what-is-on-the-board-before-anything-else) says how to do: `smlm` keeps no copy.

**Not for a T-Deck Pro.** It is another board, and this firmware would drive it wrongly. [How to tell them
apart](t-deck.md#which-t-deck). Take a memory card out of the T-Deck and leave it out.

**The command is `smlm install t-deck`.** It takes the firmware's file from the directory `firmware` of SML/M.

A file that lies elsewhere is named behind the board, and needs its list `SHA256SUMS` in the same directory. Here both
lie in the directory `t-deck`, and no board is plugged in:

```sh without a board
cd ~/t-deck
smlm install t-deck smlmicro-0.1-dev-t-deck.bin
```

```text
SML/M 0.1-dev for the T-Deck, from smlmicro-0.1-dev-t-deck.bin.
Installing it erases the first 1,052,672 bytes of the board's flash. The software and the program that are on it now start no more, and smlm keeps no copy of them. The rest of the flash stays as it is.
Nothing tells smlm that the board is a T-Deck. On another one this firmware drives the wrong pins.
It takes some ten seconds, and a slow board minutes. Leave the cable in until smlm says that SML/M is installed.
No ESP32-S3 found. Plug the board in with a cable that carries data, and switch it on. If that is done, enter its loader by hand and run this again: hold BOOT while you press RESET, or, on a T-Deck, hold the trackball while you switch it on. Nothing was erased.
```

Exit status: 118

With the board plugged in, `smlm` lists each ESP32-S3 that it finds and asks which one you mean, even if there is only
one. Look at the port and be sure, for `smlm` cannot tell a T-Deck from another board. Type the number, or only Return to
change nothing.

Then wait. From a Mac it took about 8 seconds, in which it says nothing. It never takes longer than about six minutes: if the
board is that slow, `smlm` ends and says that SML/M is not installed.

It has worked when `smlm` says `SML/M is installed`. If it also says that the board was not seen to start, press the
board's RST once. Go on with [a program for the T-Deck](t-deck.md#3-put-a-program-on-it):
it has no LED for the one that `smlm new` makes.

**If it was cut,** by the cable, by Ctrl-C or by a fault, do not use the board, and do not press RST or switch it off.
Type the same command again: it begins from the start and repairs what is there. Let it run, and do that until
it says that SML/M is installed. If the computer no longer finds the board, [enter its loader by
hand](t-deck.md#if-the-computer-does-not-reach-the-board) and type the command again. A pulled cable was not tried.

**With `--board` it does not ask.** It takes the board at that port or USB place, not by a name, and erases at once. Use it
only if you are sure of the port, which you write in the place of `PORT`. The file is looked at first. This name is
wrong, so nothing happens:

```sh
smlm install --board PORT t-deck firmware.bin
```

```text
smlm: firmware.bin: No such file or directory
```

Exit status: 118

It refuses every board that it does not know:

```sh
smlm install pico
```

```text
smlm install has no board "pico". It has: t-deck. Another board's page says how SML/M gets on it.
```

Exit status: 118

## Build without a board

`smlmc` is the part of SML/M that reads your program. `smlm run` calls it for you. You can call it yourself, with the
project file, the program, and the name of a file to make:

```sh
cd ~/lamp
smlmc build lamp.toml lamp.sml lamp.img
```

It printed nothing, so the program has no mistake. The new file `lamp.img` is the **image**: the program as a board
takes it. You can give it to somebody who has the same board, the same parts and the same release of SML/M:

```sh
smlm run lamp.img
```

```text
Found: Raspberry Pi Pico running SML/M 0.1-dev.
Running. It starts by itself whenever the board has power.
```

With an image `smlm run` does not stay to show what the program says.

A program that needs no device needs no project file, and you leave it out. This one needs it:

```sh
smlmc build lamp.sml lamp.img
```

```text
smlmc build: the entry of the class main takes a device led, and the build has no project file: write a project file with [devices] and under it led = "NAME", where NAME is the name that the board prints beside it, such as D7 or I2C0
```

Exit status: 1

For each recorded sound that the project file names, `smlmc build` prints a line with its length. It prints nothing else
when all is well.

If there is a mistake, no image is made, and an older one of that name stays as it was.
[How to read a message about a mistake](guide/3-a-change-and-a-mistake.md#a-mistake).

### More that it can write

These go anywhere behind `smlmc build`, also several at once.

**`--debug`** puts the line numbers of your program into the image. If the program stops at a mistake, the message then
names the line. `smlm run` does this for a project by itself.
[An example is below](#run-a-program-on-this-computer).

```sh
smlmc build --debug lamp.toml lamp.sml lamp.img
```

**`--listing FILE`** writes a text for the curious: first the project file with each setting that you left out and what
holds in its place, then the program in the small steps that `smlmc` makes of it.

```sh
smlmc build --listing lamp.txt lamp.toml lamp.sml lamp.img
head -3 lamp.txt
```

```text
project file
[app]
max_message_bytes = 64           # default
```

**`--places FILE`** writes for programs, not for people, on which line of the project file each device and each size
stands. `smlm run` asks for it, to name the right line when a board refuses the program.

```sh
smlmc build --places lamp.places lamp.toml lamp.sml lamp.img
grep led lamp.places
```

```text
need 2 Pin.output led GP15
```

**`--kinds FILE`** is for whoever builds firmware of their own, with a kind of device that SML/M does not have. FILE
describes it, and may be given several times. The ready-made firmware of the boards has no such kinds, so with it you
never need this.

```toml bell.kinds
structure = "Bell"

[kind.device]
ends = ["off"]
default_end = "off"

[kind.device.operations]
ring = { form = "call", price = 1 }
```

```sh
smlmc build --kinds bell.kinds lamp.toml lamp.sml lamp.img
```

`smlmc` has more commands, for people who build firmware or work on SML/M. Alone it lists them:

```sh
smlmc
```

```text
smlmc: missing command
usage: smlmc COMMAND [ARGUMENT...]
commands:
  build  compile a program into an image
  kinds  write the C of a firmware's kinds of device
  asm    assemble instruction text into a code section
  dis    print a code section as instruction text
  plan   print the planning report of a firmware build
```

Exit status: 2

## Run a program on this computer

`smlm` with the name of an image runs it here, without a board. That is for programs that need no device: a computer
has no pins. A program for a board is refused:

```sh
smlm lamp.img
```

```text
smlm: lamp.img: refused: need_kind_unknown, need 0
```

Exit status: 118

`need_kind_unknown` says that the program needs a device. `smlm run lamp.img` puts it on a board, which has them.
`magic_not_smlm` says that the file is no image at all, but for example the program itself:

```sh
smlm lamp.sml
```

```text
smlm: lamp.sml: refused: magic_not_smlm
```

Exit status: 118

`version_unsupported` says that the image was made by another release of SML/M. After any other word behind `refused:`,
build the image again with the `smlmc` that lies beside your `smlm`.

This one only calculates:

```sml sweets.sml
fun share (sweets, children) = sweets div children

fun main () = Log.line (Int.toString (share (20, 4)))
```

```sh
smlmc build --debug sweets.sml sweets.img
smlm sweets.img
```

It ran and came to its end. **What a program says with `Log.line` is not shown here yet**, only with `smlm run` on a
board. What you do see is whether it stops at a mistake. Now with no children:

```sml sweets.sml
fun share (sweets, children) = sweets div children

fun main () = Log.line (Int.toString (share (20, 0)))
```

```sh
smlmc build --debug sweets.sml sweets.img
smlm sweets.img
```

```text
sweets.sml:1: the process 0 stopped: it divided by zero (DivideByZero).
```

Exit status: 123

`sweets.sml:1` is the line. Built without `--debug`, the image does not know it:

```sh
smlmc build sweets.sml sweets.img
smlm sweets.img
```

```text
smlm: sweets.img: the process 0 stopped: it divided by zero (DivideByZero), at code offset 8.
The image was built without the lines of its source. smlmc build --debug keeps them.
```

Exit status: 123

A program that never ends runs until you press Ctrl-C. If it can only wait for ever, `smlm` tells you so:

```sml waits.sml
datatype msg = Go

fun main ({}, inbox) = case Process.receive inbox of Go => ()
```

```sh
smlmc build --debug waits.sml waits.img
smlm waits.img
```

```text
waits.sml:3: the process 0 waits here, and nobody can send it a message any more.
The program goes on until you stop it, for example with Ctrl-C.
```

Exit status: 130

Write several images behind `smlm`, and they run side by side, each as if it were alone:

```sh
smlm waits.img sweets.img
```

```text
smlm: sweets.img: the process 0 stopped: it divided by zero (DivideByZero), at code offset 8.
The image was built without the lines of its source. smlmc build --debug keeps them.
waits.sml:3: the process 0 waits here, and nobody can send it a message any more.
The program goes on until you stop it, for example with Ctrl-C.
```

Exit status: 130

A file named `run`, `stop` or `new` would be taken for the command. Write `smlm ./run` for the file.

## Repeat a recorded run

This is for people who work on SML/M itself. A **schedule** is a text that says when the clock showed what and when
which message came. `smlm --schedule` runs by it in place of the real clock, so a test goes the same way each time.
It takes no image yet.

The schedules of this section are in the source of SML/M and not in the download. To try them, copy the directory
`runtime/ports/scripted/schedules` into your home directory.

```sh
cd ~/schedules
smlm --schedule follow.sched --trace follow.trace
```

`--trace FILE` writes down all that happened. It never writes over a file:

```sh
smlm --schedule follow.sched --trace follow.trace
```

```text
smlm: follow.trace: cannot create the trace: File exists
```

Exit status: 118

If the run does something else than the schedule says, `smlm` names the record, counted from 0, and stops:

```sh
smlm --schedule diverge.sched
```

```text
smlm: diverge.sched: the run departed from the schedule at record 4
```

Exit status: 120

Six limits keep a damaged schedule from taking all of the computer's memory or time. Without them `smlm` has its own,
which a test does not reach. A schedule that passes one is refused, with the limit's name:

```sh
smlm --schedule follow.sched --limit-loads 0
smlm --schedule follow.sched --limit-bytes 100
smlm --schedule follow.sched --limit-line 100
smlm --schedule follow.sched --limit-memory 1000
smlm --schedule follow.sched --limit-records 2
smlm --schedule follow.sched --limit-fuel 100
```

```text
smlm: follow.sched: refused at record 0: limit_bytes
smlm: follow.sched: refused at record 0: line_too_long
smlm: follow.sched: refused at record 0: limit_memory
smlm: follow.sched: refused at record 2: limit_records
smlm: follow.sched: refused at record 6: limit_fuel
```

Exit status: 118

The first command prints nothing: `--limit-loads` counts the images that a schedule loads, and this one loads none.

## What a message means

The common ones are [in the guide](guide/when-it-does-not-work.md). These are some others. Where a board's page says
more, follow that page.

**About your project**

| What you see | What it means, and what to do |
|---|---|
| `There is no project file` | You are in another directory. Go to the project's with `cd` |
| `Keep one project in a directory.` | There are two files that end in `.toml`. Move one of them away |
| `needs its program` | The two files of a project have one name: beside `lamp.toml` belongs `lamp.sml` |
| `this directory has a file named run` | `smlm run` could mean that file. Give it another name |
| `cannot be a project's name` | Take letters, digits, `-` and `_`, with a letter first |
| `smlmc is missing` | The programs of SML/M belong in one directory. Unpack the download again and move none of them |
| `smlmc is not of this smlm's release` | You have two downloads, and parts of both are in use. Use the programs of one |
| `smlmc build: warning:` | Advice. The program is built all the same |
| `not in the image: nothing that runs on the board reads it` | A recorded sound of the project file that the program never plays. It takes no room on the board |

**About the board before anything is written**

| What you see | What it means, and what to do |
|---|---|
| `Which one? Type its number` | Several boards are attached. Type the number of one, or only Return for none |
| `No board was chosen.` | You pressed Return. All boards are as they were |
| `Name the one you mean` | A script cannot be asked which board you mean. Write `--board` |
| `boards fit` | What you wrote behind `--board` is in more than one name. Write more of it, or the port |
| `is in use by another program` | Another program, such as a serial terminal, has the port. Close it |
| `alone, and your account is not in it` | On Linux: your account may not use the port. Add it to the group that is named, and log in again |
| `could not be opened:` | The computer did not let `smlm` use the port. Unplug the board and plug it in |
| `The board does not answer.` | Unplug it, plug it in, and run the command again |
| `The board did not go into its loader.` | Hold BOOTSEL while you plug it in, and run the command again |
| `and this smlm builds for` | The board has another release of SML/M than your computer. Install the one that the message names |
| `and this board holds at most` | The program is too large for this board |
| `the image is larger than a board holds` | The program is too large for any board |

**About the board after a write**

| What you see | What it means, and what to do |
|---|---|
| `The write did not finish.` | The cable was pulled or was loose. Run the command again |
| `console could not be opened.` | The program is written. Another program may hold the port, or your account may not use it. Then run the command again |
| `has not reported.` | The program is written, and the board has said nothing since. Run the command again |
| `The board was unplugged.` | `smlm run` was showing what the program says. The program starts again when the board has power |
| `The program came to its end.` | It did all that it had to do. This is no mistake |
| `The program stopped.` | It stopped at a mistake, which the lines above name. Correct it and run it again |
| `The board refused the program` | The board cannot give the program what it asks for. The lines around it say what |
| `the program needs more memory than` | The program or a size in the project file is too large for this board |
| `please report it` | SML/M itself failed, not your program. Tell us, with all that `smlm` printed |

**About `smlm install`**

| What you see | What it means, and what to do |
|---|---|
| `The list of digests belongs beside` | Put `SHA256SUMS` into the directory of the firmware's file |
| `is not in the list` | The list goes by the file's name. Was it renamed, for example to one with `(1)`? Give it its own name back. Or the list is another file's |
| `is damaged: its digest is not the one in` | The file changed on its way. Get it again |
| `is not a whole firmware for the board` | A part of the file is missing, or it is another file |
| `is the firmware of another board` | Take the file for your board |
| `whose programs this smlm cannot load` | The file is of another release than your `smlm`. Use the two of one release |
| `This installation of SML/M has no firmware for that board.` | Write the file's name behind the board |
| `An installation takes a board by its port or its USB place` | What you wrote behind `--board` is no port or USB place of the list. Write one of those |
| `The board's loader does not answer.` | Hold the trackball while you switch the T-Deck on, and run the command again |
| `is no ESP32-S3` | The port is another board's. Nothing was erased |
| `signed or encrypted firmware alone` | Whoever had this board locked it. SML/M cannot get on it |
| `SML/M is not installed: the board may hold only a part of it.` | It was cut. Run the same command again until it says that SML/M is installed |
| `What is on it may be a part of SML/M.` | An installation of the board was cut, or it never had one. Run `smlm install`, and leave RST and the switch alone until it says that SML/M is installed |
| `The board's flash does not hold what was written to it.` | Run it again. If it says the same each time, the board's memory may be worn out |
| `SML/M is installed. The board was not seen to start it` | Press RST once, or switch the board off and on |

## All commands

What stands in square brackets you may leave out. In the place of a word in capitals write your own.

```sh
smlm
```

```text
usage: smlm IMAGE...
       smlm new NAME
       smlm run [--board WHICH] [IMAGE]
       smlm stop [--board WHICH]
       smlm install [--board WHICH] BOARD [FILE]
       smlm --schedule FILE [--trace FILE]
            [--limit-bytes N] [--limit-records N] [--limit-line N]
            [--limit-memory N] [--limit-fuel N] [--limit-loads N]
```

Exit status: 118

```sh
smlmc build
```

```text
usage: smlmc build [--kinds KINDS]... [--listing LISTING] [--places PLACES] [--debug] [MANIFEST] SOURCE IMAGE
```

Exit status: 2

MANIFEST is the project file, SOURCE the program, IMAGE the file to make.

| You type | What it does |
|---|---|
| `smlm new NAME` | Makes the directory NAME with a program that blinks an LED |
| `smlm install BOARD FILE` | Writes the firmware in FILE on a board of the kind BOARD, which can be `t-deck` |
| `smlm install --board WHICH BOARD FILE` | The same, on the board at the port or USB place WHICH |
| `smlm run` | Builds the project here, puts it on the board, and shows what it says |
| `smlm run IMAGE` | Puts an image on the board, and ends |
| `smlm run --board WHICH` | The same, on the board that fits WHICH |
| `smlm stop` | Takes the program off the board |
| `smlm stop --board WHICH` | The same, on the board that fits WHICH |
| `smlm IMAGE...` | Runs images on this computer |
| `smlm --schedule FILE` | Repeats a run by a schedule |
| `smlm --schedule FILE --trace FILE` | Writes down what happened, into a new file |
| `smlm --schedule FILE --limit-bytes N` | Refuses a schedule of more than N bytes |
| `smlm --schedule FILE --limit-records N` | Of more than N records |
| `smlm --schedule FILE --limit-line N` | With a line of more than N bytes |
| `smlm --schedule FILE --limit-memory N` | Whose run needs more than N bytes of memory |
| `smlm --schedule FILE --limit-fuel N` | That may spend more than N of fuel, which counts a program's steps |
| `smlm --schedule FILE --limit-loads N` | That loads images more than N times |
| `smlmc build MANIFEST SOURCE IMAGE` | Makes an image of a project |
| `smlmc build SOURCE IMAGE` | Makes an image of a program that needs no device |
| `smlmc build --debug MANIFEST SOURCE IMAGE` | Puts the line numbers of the program into the image |
| `smlmc build --listing LISTING MANIFEST SOURCE IMAGE` | Also writes the settings and the steps of the program |
| `smlmc build --places PLACES MANIFEST SOURCE IMAGE` | Also writes where the project file names each device |
| `smlmc build --kinds KINDS MANIFEST SOURCE IMAGE` | Knows the kinds of device of your own firmware too |

## Exit statuses

Every command leaves a number behind when it ends. 0 means that all went well. To see it, type `echo $?` right behind
the command:

```sh
smlm sweet.img
echo $?
```

```text
smlm: sweet.img: No such file or directory
118
```

In a script, `smlm run lamp.img && echo "it runs"` prints the words only after a 0.

| Exit status | What it means |
|---|---|
| 0 | All went well: SML/M is installed, the project is made, the image is built, the program runs on the board or is off it, or it came to its end |
| 1 | `smlmc` refuses the program or the project file, or cannot read or write a file. `smlm run` ends with the same number |
| 2 | `smlmc` does not understand what you typed, or cannot do it. `smlm run` ends with the same number |
| 3 | A defect of `smlmc`: please report it. `smlm run` ends with the same number |
| 118 | `smlm` did not do it: it does not understand what you typed, finds no file or no board, or refuses the image. On a board nothing was written or erased |
| 119 | The program ran until the computer's count of time was full, which takes centuries |
| 120 | With `--schedule`: the run did something else than the schedule says |
| 121 | With `--trace`: more happened than there was room for, and the trace is not whole |
| 123 | The program stopped at a mistake, or something went wrong after `smlm` had begun to write the board. After `smlm install`, run it again |
| 130 | You pressed Ctrl-C. A program that `smlm run` had started runs on. `smlm install` may have left a part: run it again |

`smlm` has its own numbers near 120 so that they are not taken for those of other programs.
