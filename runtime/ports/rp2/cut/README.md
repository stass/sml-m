# The rig that cuts a Pico's power

A Pico 2 switches a Pico's 3.3 V off in the midst of writes and erases of the Pico's flash,
some thousand times an hour, and a program on the computer says whether the flash then held
what a memory for kept values has to: [the store's design](../../../../docs/design/42-store.md),
"The memory that the promise needs".

A reset is no power cut: the flash has a supply of its own and no reset line. What turns the
flash off is the Pico's voltage regulator, and its contact `3V3_EN`, held low, turns that off.

## Parts

- the Pico whose flash is asked (a Pico, a Pico H, W or WH), with nothing else wired to it;
- a Pico 2 that cuts;
- five resistors of 1 kOhm;
- six wires, and a breadboard or two;
- a USB cable for the Pico 2, and one for the Pico while it gets its firmware;
- a multimeter, for the look before power.

## Wiring

Unplug both USB cables first. A contact's number is the one in the board's pinout, 1 beside
the USB socket on the left and 40 beside it on the right.

| The Pico | | The Pico 2 |
|---|---|---|
| 38, GND | a wire | 38, GND |
| 39, VSYS | a wire | 39, VSYS |
| 1, GP0 | 1 kOhm | 2, GP1 |
| 2, GP1 | 1 kOhm | 1, GP0 |
| 37, 3V3_EN | 1 kOhm | 21, GP16 |
| 36, 3V3 | 1 kOhm | 31, GP26 |
| 36, 3V3, to 38, GND, of the Pico itself | 1 kOhm | |

Each resistor is in the wire's way. Leave contact 40, VBUS, free on both boards.

**Before you plug in**, measure between 38 and 39: the meter must not beep. Crossed, those two
short the supply. Then count once more that the resistor to GP26 begins at 36 and not at 37 or
39 beside it.

- **VSYS** gives both boards one supply, about 4.7 V, from whichever USB cable is in.
- **3V3_EN** is held up to VSYS on the Pico by 100 kOhm. The Pico 2 pulls it low or lets it go
  and never drives it high.
- **3V3** is what the Pico 2 measures, so every cut is seen and its fall timed. The resistor to
  GND takes the last volt out of the Pico's capacitors, which nothing else on a board without
  power does.
- **GP0 and GP1** are a serial line at 1,000,000 baud. The computer speaks with the Pico
  through the Pico 2, so the Pico needs no USB during the run and does not come and go on the
  bus thousands of times.

## What the Pico's own cable feeds during a cut

If it stays in, it goes on feeding VSYS: the regulator's input with its capacitor and the
resistor at `3V3_EN`, in front of the regulator. Behind VBUS are two resistors to ground, from
between which the chip's GPIO24 senses the cable: the one way by which the cable reaches the
chip without power. Its data wires carry nothing, since this firmware never turns USB on. The
run needs no cable at the Pico: with its firmware loaded, pull it and use `CUT_FLAGS=--loaded`.

## What could be damaged, and why it is not

| What | Why not |
|---|---|
| The Pico 2's GP16, at VSYS's 4.7 V | The RP2350's sheet allows 5.5 V there while the chip has its own 3.3 V (14.9.1), and 3.63 V without. With the wire between both VSYS neither board has a supply without the other. The pad sees it through 101 kOhm, its input is off and it is never driven high |
| GP16, if the wire goes to a wrong contact | 1 kOhm holds the current to 5 mA |
| GP26, if its wire goes to 37 or 39 | It is not one of the pads that bear 5 V. Its 1 kOhm holds what VSYS drives into it to about 1 mA: pull the cable and mend the wire |
| GP0 and GP1, both driven | Before the rig's firmwares are loaded, and after the Pico 2 was without power, another program runs on a board and may drive either pad against the other's. 1 kOhm holds that to 3.3 mA |
| A USB port, fed by the other | Each board's VBUS has a diode toward VSYS. A wire between the two contacts 40 would go around it, so there is none |
| The Pico without power, fed through its signals | The serial line's pads draw nearly nothing below 3.63 V by the RP2040's sheet (5.5.2.1), and the Pico 2 lets its sending pad go when it sends nothing. GP26 only measures |
| The Pico's flash, worn | 3,000 cuts erase each of the sixteen units some hundred times, and all of them alike, of 100,000 that its sheet states |
| The Pico's firmware, by a cut that spoils more than it should | That would be the finding. The loader in the chip's boot ROM cannot be lost: hold BOOTSEL, plug the Pico in, and load a firmware |

Do not wire the Pico 2 to `3V3_EN` without the wire between both VSYS: a Pico 2 without power
would have 4.7 V at a pad that then may have 3.63 V. A rig that cannot share VSYS needs a
transistor there.

## The run

Each board needs a file for the runner with the path of `picotool` and the board's USB place
(docs/howto.md). Then

```
make cut-pico RP2040_CONFIG=pico.conf CUTTER_CONFIG=pico2.conf CUTS=3000 BOARD_LOGS=DIR
```

builds and loads both firmwares and cuts. The Pico's goes into its flash, over the one that it
had. The Pico 2's goes into its memory alone: it is gone with the Pico 2's power, and what was
in its flash is back. `CUT_FLAGS=--loaded` leaves out the loading.

After a run without a breach the Pico waits in its loader for a firmware. After any other it
runs the rig's, which shows no USB: hold BOOTSEL as you plug it in, and the next load finds it.

Before the long run, see that the rig finds a fault: `CUT_FLAGS=--planted` gives the Pico a
firmware that writes a byte more than it is asked to, and the run has to end within a few cuts
with `BREACH confined`.

## What a cut is

1. Power on. The Pico says that its last reset was its supply's, or the run stops.
2. It reads the range three times, past its cache, and a CRC-32 of each page goes to the
   computer, which holds it against its account. It asks for the bytes of what it cannot name.
3. The computer chooses an operation, an erase or a write of 1, 4 or 16 pages, and writes it
   down with what stood there before.
4. The Pico marks the operation on the serial line 50 ms before it begins it, as it begins and
   as it ends. The Pico 2 pulls `3V3_EN` low at a chosen time behind the first mark, and
   measures when the supply passes 2.7, 2.0, 1.0 and 0.1 V.
5. Those times and the Pico's answer, if it still gave one, are written down. Whatever it
   answered, the operation counts as one that was cut: a flash that has lost its state can read
   as one that is ready.

Every command, and every line of the Pico's, carries a CRC-32. A byte that the wire lost or
changed in them is a trouble with the rig and no breach: most end the run, a damaged greeting is
asked for again, and a damaged answer behind a cut counts for none. The marks carry none.
Writes that nothing cuts stand between the cuts, in the same units, so that there is something
for a cut to spoil. A unit whose erase was cut may read as anything, so once it has been read it
is erased again before the next cut.

**When the flash stops** is not when `3V3_EN` goes low: two capacitors of 47 uF hold the supply
for some milliseconds, and the sheet puts the voltage below which the flash takes no write
between 2.0 and 1.0 V. So the cuts are spread over all times at which that stretch of the fall
can meet the operation. Every other cut of a write, whose pages are short, instead
seeks the time that leaves pages half written. A supply that takes longer than the 50 ms to
fall to 1.0 V ends the run: no order could go out early enough.

**What the computer does not learn** is at which voltage a cell was written last. A cut by
`3V3_EN` is the fall that an unplugged Pico has too, behind a regulator that holds on for a
little longer.

## What a number of cuts means

What asks something of the flash is a cut that left a page half done: it reads as neither the
old nor the new. The program counts those for each kind of operation, and no other cut: not one
between two pages of a write either. Of the erases it counts those apart that left so a page
whose own write had been cut before, since only they can bring that write back. With N of them
and no breach, fewer than 3 in N such cuts break a rule, with 95 in 100 certainty: 600 such
erases say fewer than 1 in 200. It says so for each kind, since an erase proves nothing of a
write.

That takes each cut for a fair draw of all such cuts. They are not quite: half of a write's seek
one place in it, where most is to be found. And it is for this one board, at its temperature
and age, and proves nothing of another.

If fewer than ten cuts of some kind left a page half done, the run proves nothing and ends with exit 2,
however clean it was.

Each cut takes half a second to a second as calculated, so an hour has some thousands.

## What a breach is

| Word | What was seen |
|---|---|
| `confined` | A page, a unit beside the range or another part of the flash changed that no operation was on |
| `settled` | A page read two ways with no operation on its unit in between |
| `forged` | A page reads whole, by its own CRC-32, and is neither what stood there nor what was being written |
| `revived` | A cut erase made a page whole again as a write that had been cut before was to leave it, and no start had read it so since that cut. Kept values do not stand that: the last save that ended would be erased for the one that came back |
| `failed` | An operation that ended did not do what it said, on pages that no cut had touched since their erase |

The run ends at the first, with every page's bytes in its log, and exit 1. Exit 2 is a rig that
does not work, or too few cuts that met an operation, and says nothing of the flash. One trouble
may be more: a Pico that does not start any more may have lost its firmware to a cut, the worst
breach of all. Hold BOOTSEL as you plug it in, and save its flash with `picotool save -a` before
any firmware is loaded again.
