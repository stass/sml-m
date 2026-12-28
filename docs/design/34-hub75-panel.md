# 34 A HUB75 panel on the ESP32-S3

## Decisions every reader needs

- **The panel is a `ColorLed.strip`, with no new word for programs** (section 29, "A panel that keeps no picture"). Its driver is the one driver that the port of section 33 adds.
- **The chip's LCD block sends the frame through a list of DMA transfers that ends in itself**, with no work of the processor between two frames.
- **A frame is given back to the program only when nothing that the DMA can reach leads to it.** A `show` closes the new frame's list on itself and then points the shown list at it, and the old frame is the program's when the DMA has named a transfer of the new one.
- **The panel is dark whenever no program holds it, on one supply for the board and the panel, within two stated limits**: a pulse while power comes up, and a list that stops by itself, which the firmware finds within two looks of its loop. A panel that keeps a supply of its own when the board has lost its power is outside the promise.

## Context and requirements

**The part.** A HUB75 panel keeps no picture [H66]: it shows what is sent to it, two rows at a time, and when the sending stops with its LEDs enabled, the pair of rows that was sent last stays lit, at full current.

**The board** [H65] has the panel's socket behind two level shifters, and terminals that pass the USB connector's 5 V to the panel. The line that enables the LEDs lights them when it is low, and the board pulls it up on the chip's side of its level shifter. The first panel has 64 by 32 LEDs and four address lines, so the pad of the fifth is driven low.

**Requirements.** A picture on the panel is one that a program completed and showed (section 29). No row stays lit while nothing sends to the panel, beyond limits that are stated and shown on the board. A refresh needs no work of the processor, so that neither the engine nor an interrupt that is kept out makes the picture flicker.

Left out: other panels, a kind with rows and columns, and the end `hold`.

## The generator

The chip's LCD block puts 16 bits on 16 pads at each clock, from memory, by DMA [H60, 29]. A frame is those words, one bit plane after the other, and a list of transfers names the planes, the higher ones more often, and ends in its own beginning. The two lowest planes are sent once in a refresh and light their rows for a half and a quarter of the time that every other plane does, so that a refresh stays short; how long that time is, and how long the LEDs are off around a change of rows, are stated values that the board settles (tracker `hub75_row_timing`). Once started, the picture is sent again and again by the hardware alone. The block's clock keeps to the dividers that its erratum allows [H61, LCD-239]. With 8 bits a color a frame is 16,896 bytes in 65 transfers, sent 145 times a second at 10 MHz, by computation; the board may change the depth and the clock.

The driver is ours, written to Zephyr's driver model over the register helpers of Espressif's module: Zephyr has none for such a panel, and its DMA driver ends every list [H62, `drivers/dma/dma_esp32_gdma.c:654-668`]. The firmware's devicetree gives it the LCD block, one DMA channel and the pads, which are then its alone (section 30).

**What the chip's block gives.** The driver's own part is written once, for every chip whose block puts a word on its pads at each clock from a list of DMA transfers: the frame in planes, the two frames, the stores of a `show`, the proof, the copy and the look. Section 35 has a second such chip. A port also says where the panel's lines lie in a word and what a transfer of its DMA looks like. The driver asks eight things of a block, none of which waits for the panel or for an interrupt: the setting of a transfer, with the link that ends a list; a start, which takes the pads and sends from a list on, with the enable line high whatever the words say; the handing of that line to the words; the raising of it, in any state; a stop, which returns once the block and its DMA rest, within a count that the port states, leaves the pads as the board needs them, and after which the DMA reads no memory and reports nothing of before; whether an end of a list interrupts; the report of an end, with whether the DMA is then in a list that the driver names; and the report of an error, which the loop's look asks for where a chip's DMA interrupts for none. What this section says of the LCD block, its one DMA channel and its transfers of three words is this chip's way of giving them.

## Behind `ColorLed.strip`

A program for a strip panel runs on this one with `at = "HUB75"` and 2,048 pixels in its line of the project file; pixel *i* is column *i* mod 64 of row *i* div 64, from the top left. The driver has two frames, each with a list of its own: the one that the DMA reads and the one that the program writes. What it does for section 29's functions:

- *Store a pixel* sets or clears one bit of each of the three color lines in each plane. The bytes come in the order that the line of the project file states, the first for the line that the socket names red, then green and blue. Constant work.
- *Start a frame* makes two stores, in this order, as the library that this follows does [H66, `src/platforms/esp32s3/gdma_lcd_parallel16.cpp:485-490`]: the end of the program's frame's list is pointed at that list's own beginning, and then the end of the shown list is pointed at it. The first store is what the handover rests on: that list still ends in the other frame's, from the `show` that replaced it, and left so the DMA would come back to the frame that the program writes. The change falls at the end of a refresh, so no refresh mixes two pictures. Where no list runs, the new one is started, with the enable line still high: until the first rows are sent the panel holds a pair of an earlier holder's, so the block has the line only from the proof on.
- *Report an end* waits for proof that the DMA has left the old frame. The DMA reads a link before it needs it, so the first end of a list after a `show` may still be the old frame's, and proves nothing. The proof is the DMA's report of an ended list that names a transfer of the new frame [H60, 3.4.7]. The DMA is then in a list that leads to itself alone, so nothing that it can reach leads to the old frame. Then the driver copies the new picture into the old frame, which is the program's from then on. Until then `set` and `show` answer `Busy`: at most three refreshes, one more where the loop's look ("Dark without a holder") takes the report that would have been the proof, and the copy. The copy is 16,896 bytes in the handler, for which every handler of its priority waits: 11,174 to 11,770 cycles, 74 to 78 µs, on the RP2350's Arm cores and 26,945, 180 µs, on its RISC-V cores, measured on an Interstate 75 W at 150 MHz (tracker `pulse_unmeasured`).
- *Turn the frame off* clears the colors of the program's frame.
- *Go dark* raises the enable line and stops the list, so no report follows ("Dark without a holder").

A frame has one writer or one reader as section 29 requires. The DMA's report interrupts only between a `show` and its proof; nothing interrupts for a refresh.

## Dark without a holder

While no unit holds the panel, the list does not run, the enable line is high and the pads are released; the board's pull-up holds the line [H65]. The entry admits the end `off` alone. The enable line is raised before the list stops, in every path of the driver that stops it.

| When | The panel |
|---|---|
| Before a program's first `show` | Dark, and for the refresh that follows it. Nothing is sent at the start of the apps |
| A program runs | The last frame that it showed |
| Its process ends or faults | Dark, once a change of frames that was under way has ended: the driver raises the enable line, then stops the list, and releases the pads |
| `smlm run`, `smlm stop`, any reset with the power on | Dark from the reset on: the reset stops the block and releases the pads |
| The firmware meets a fatal error | Dark: section 30's hook calls the driver's one function for that, which needs neither the kernel nor an interrupt |
| The firmware hangs | The last frame stands until the watchdog's reset |
| The power comes up | **A limit.** The chip itself drives the enable line's pad low for about 60 µs, a typical figure of its datasheet [H10, table 2-2], and the pull-up cannot hold against it. A panel that has power then lights whatever pair of rows its latch holds, for that long, once each time the power comes up |
| The list stops by itself | **A limit.** A pair of rows stands lit until the firmware sees it, as below |
| The board loses its power and the panel keeps a supply of its own | **Not promised**, as below |

**One supply.** The supported wiring is the maker's: the board's terminals feed the panel, so the panel has power only while the board has [H65]. A panel on a supply of its own can outlive the board's power. The pull-up and the level shifter then have no supply, and nothing of the board's holds the panel's enable input [H65, the schematic's nets `OE_3V` and `OE`], so what the panel shows is not promised, and the board's page says so in a sentence. How large a supply a panel that is all white needs is the page's to state as well.

**A list that stops by itself.** No hardware of the chip turns the panel dark when the list stands still, so the firmware looks, in two ways. An error that the DMA finds in the list halts it and interrupts [H60, 3.4.6], and the handler turns the panel dark at once. And once in each quarter of the watchdog's limit, which is far longer than a refresh, the loop asks the driver whether a list has ended since it last asked; the driver answers from the DMA's own status, and the loop feeds the watchdog only on an answer that is no failure. A failure is a list that ran through the whole time between two questions and ended in none of it, so a list that was started since the last question has until the next one, and one whose holder ended after the error is forgotten, the panel being dark. It is the firmware's failure: section 30's fatal error, whose hook turns the panel dark.

The bound is counted from the moment the list stopped, and includes the age of what a feed accepted: one end since the last question passes, and that end may lie a whole quarter back. So a row stands lit for at most two quarters of the watchdog's limit while the loop runs, and for the limit and a quarter more where the loop hangs just after such a feed. With section 30's limit of 8 seconds these are 4 and 10 seconds.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A refresh shows one picture, and when a frame is given back to the program nothing that the DMA can reach leads to it | The new list is closed on itself before the shown list points at it; the frame is given back only after the DMA has named a transfer of the new one | The second store made alone; the first end after a `show` taken for the proof | The driver on a host, against a stand-in that follows the links as they stand, reads a link ahead and reports an end late, with shows in a row both ways: each refresh decodes to a frame that was shown, and no copy falls into a frame that the stand-in reads or can still reach. Seeds: the first store left out; the proof taken from the first end |
| No row stays lit while the list stands still, beyond the stated bound | The driver raises the enable line before every stop that it makes; a list that stops by itself is seen by its error or by the loop's look, and a feed needs the look's answer | A stop that leaves the line to the block; the look removed; a list judged before it had a whole time between two questions | The stand-in refuses a stopped list with the line low, on every end and the fatal hook. A list that it halts after one end that followed a question fails at the second question after and not at the first; a first `show` just before a question is no failure there, and a list that never ends after it is one at the next. Seeds: the two steps of a stop exchanged; the look removed; a new list judged at once |
| Once the port is quiet, nothing reads the panel's place or leads to it | The quiesce stops the list before the port reads quiet, and quiet asks the DMA itself; the stop clears the address of the place; the frames are built in each place, which comes cleared | A quiet that does not ask the DMA; an address that outlives the stop; frames that are built once in a firmware | The driver and the port's quiesce over a model of the DMA, which refuses a read of a place that was handed on, with an end at many steps of a show; on a host, other words in the place of an engine that was given up, which stay, and the next engine's picture from another place. Seeds: each of the three breaks |

## Concurrency and failure

The driver's handler runs on the engine's core and posts as section 30 says, for the DMA's error and for the ends of a list between a `show` and its proof. The loop's look reads the DMA's status and waits for nothing. The table of "Dark without a holder" is the failure table.

**The end of an engine.** The DMA walks the shown frame's list by itself, with no operation under way, so no report ends it, and a port that has turned its interrupts off has stopped nothing. The port's quiesce stops the block (section 14, "Quiescence"): the stop raises the enable line, so the panel is dark, and returns once both channels rest, which also ends a reset that waited for a show's proof. The port reads the machine quiet only with both channels at rest.

**The frames are the panel's place.** The two frames with their lists lie in the storage that the load reserves, cleared, with the program that names the panel (section 13, "A place's storage"), so their memory is another engine's after this one. The DMA does more than read them: it takes from a list where to write. So no arena is handed on and no start writes SRAM while a list can still be read. The first is the port's quiet, as above; for the second, a start that may find the DMA at work puts it into reset before it writes what the DMA could read (section 23). Beside the place the firmware keeps the address of the place whose list is sent, by which the handler, the look and the quiesce find it. A start sets it, and the holder's end or the quiesce clears it once the DMA rests, so behind the port's quiet nothing leads to an engine's memory. A list that an error or the fatal hook stopped keeps it until then, for the look that finds it stopped.

## Security

Through the panel a program can show any picture and ask for a frame at every refresh, which the refresh paces. It cannot write outside its frame, name a transfer or a pad, or leave the panel lit behind it. The lists, which say where the DMA writes, lie in the arena beside the heaps of programs, so that they stay as the driver wrote them rests on the runtime's own memory safety, as every record of the engine does. The entry refuses another length or end, and an order with white. A full white panel draws more than a USB port gives, and a program can show one at every start. That is the supply's, and `Color.dim` holds no hostile program to less (section 29); what the chip does when its supply falls is section 33's.

## Verification

The rows of "Invariants" name their cases and seeds. Beside them:

- **On a host**: section 29's cases through the driver, and a panel wired in each of the six orders, whose light is the picture's under that order and under no other, and under no stated order for the common one; and a counting test that holds a `set` to eight words and a `show` to one copy of a frame. Seeds: a `show` that copies twice; two color lines exchanged.
- **On the board alone**: the picture and its refresh rate; the enable line's waveform while power comes up, on the one supply; a dark panel after `off`, a reset and a fatal error; a list halted by a test build, dark within the bound; thirty frames a second of the flames. The enable line at the panel's input is also measured with the board unpowered and the panel on a supply of its own. That record is for the page's sentence, and nothing is required of it.

## Costs

| Path | Work | Least possible | Counting test |
|---|---|---|---|
| `ColorLed.set` on the panel | One step, and one word changed in each bit plane: 8 words | The same, for a frame in planes | The host case above |
| `ColorLed.show` | One step and two words of the lists; later a handler at each end of a list until the proof, the last of which copies a frame of 16,896 bytes | No copy, were every frame drawn whole | The host case holds the one copy; the handler's time on the board |
| An end during a change of frames | The same copy, and the colors of a frame cleared, in one handler | No copy, for a frame that is cleared next | The handler's time on the board |
| A refresh | No work of the processor; one read of the DMA's status in each quarter of the watchdog's limit | The same without the read, with hardware that turns a stalled panel dark | The handler's count over a second without a `show` is zero |
| RAM | Two frames, 33,792 bytes, and their lists, in the panel's place, for a program that names it; the generator's state for every other | One frame, were a torn refresh accepted | The planning report; a list of what each driver keeps in a ready-made firmware |

## Alternatives considered

- **A look from a timer of the kernel's**, more often than a quarter of the watchdog's limit, would cut the time that a row stands lit after a stall to that timer's period. It is a second periodic path, for a stall that no board has shown, and it returns if a row lit for seconds harms a panel (tracker `esp32_s3_panel_stall_bound`).
- **A part beside the board that holds the panel dark without the chip** would close both the pulse at power-up and the panel on a supply of its own. The board has none, and the design asks for no hardware.

## Risks and open questions

- **The pulse while power comes up** is a typical figure of the datasheet. The board's waveform decides whether the panel's entry is offered (tracker `esp32_s3_panel_pulse_at_power_up`).
- **How long a pair of rows may stand lit at full current** is not known for this panel, and the bound here is seconds (tracker `esp32_s3_panel_stall_bound`).
- **Computed and not measured**: the refresh rate, what the DMA's reads cost the interpreter, and the copy of a frame in a handler (tracker `esp32_s3`; plan rows E1.11 and E1.12).
