# When it does not work

First look at the end of the page that you are on. This page is about the way between the computer and the
board, and about more than one board.

No program that you write can damage SMLMicro on the board. If yours does the wrong thing or never ends,
correct it and type `smlm run`.

## `smlm` does not reach the board

| What you see | What to do |
|---|---|
| `No board found.` | Try another cable: some only charge. Then plug the board in again |
| `This board does not run SMLMicro yet.` | Do [step 2 of page 1](1-first-blink.md#2-put-smlmicro-on-the-pico-once) |
| `Another command is using the board` | An `smlm run` in another window. Press Control and C there |
| `picotool is missing.` | Go to SMLMicro's directory and type the line with `PATH` again |
| `No board fits` | What you wrote behind `--board` is in none of the names, ports and USB places of the list |
| A list of boards and a question | See [below](#more-than-one-board) |

If that does not help, try these in turn until one works:

1. Unplug the board, plug it in, and type `smlm run`.
2. Unplug it, hold BOOTSEL while you plug it in, let go, and type `smlm run`. This works whatever your program
   does.
3. Do [step 2 of page 1](1-first-blink.md#2-put-smlmicro-on-the-pico-once) again. The board then has SMLMicro
   afresh and no program. The files on your computer are not touched, and `smlm run` puts the program back.

Leave the board in its socket until `smlm run` says `Running.` The board starts again on the way, and `smlm`
knows it by the socket.

## The board shows a drive, and picotool does not work

While a Pico waits for a file, it also shows itself as a drive named `RPI-RP2`. Dragging the `.uf2` file onto
that drive is meant to do the same as `picotool`. We have not seen that work yet: on our Mac the drive went away
at once, with nothing copied. So a drive that is gone does not yet mean success.

## A program with a mistake

A message that begins with a file's name and a number, such as `blink.toml:2:`, is about that line of that file.
[Page 3](3-a-change-and-a-mistake.md) explains one word for word. Two more that need a word:

- A `type mismatch` that is long and makes no sense: look for a missing `;` or `,` at the end of that line or
  in a line above it.
- `not TOML: unexpected character`: an editor made the straight quotes `"` in the project file curly. Type them
  again in `nano`.

## More than one board

You need not unplug any. With more than one board attached, `smlm run` and `smlm stop` show a list with a number
for each and ask which one you mean. Type the number and Return. Only Return changes none.

To say it at once, write a part of the board's name, or the name of its port as the list shows it:

```sh
smlm run --board pico
smlm stop --board pico
```

Two boards with one name you tell apart by the port. A board that you plugged in with its button held shows no
name and no port. It is in its loader, and the list shows its USB place, the number of the socket:
write that behind `--board`. If you unplug a board while `smlm` asks, run it again.

A script is never asked. Without `--board` it gets the list and an error.

`smlm run` stays with its board and shows what the program says. Meanwhile you can use another board from another
window. Each `smlm` has one board and leaves alone the one that another `smlm` has. If you start two at the same
moment, give each its board with `--board`, by its port or USB place.
