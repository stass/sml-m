# 49 Recorded sound: a file beside the program, and a speaker

## Decisions every reader needs

- **A sound file lies beside the program, and a line of the project file gives it a name.** `doorbell = "doorbell.wav"` under `[sounds]` makes the value `Sounds.doorbell`. The build reads the file, converts it and puts it into the image. The person converts nothing, states no rate and opens no file.
- **A sound is a value, as a picture is.** It is a recording, or an effect that is described: `Sound.tone`, `Sound.sweep`, `Sound.row`. It says nothing of a pin.
- **Two functions play.** `Sound.play (speaker, sound)` returns when the sound is over. `Sound.start (speaker, sound)` begins it and returns once the whole sound is in the device's hands, which for one of up to a quarter of a second is at once.
- **A speaker plays one sound at a time, and the newest wins.** Nothing is mixed.
- **Every sound has one form: 16,000 samples a second, one byte each, by the telephone's law (G.711 µ-law).** So a second is 16,000 bytes of flash, and no program, driver or person compares two rates.
- **The samples stay in flash.** They are copied once, from the image into the device's room, and never to the heap.
- **One new kind of device serves a PWM pin and I2S:** `Samples.output`, a writer of samples with a room of a quarter of a second. The driver plays from the room by DMA. The program, or its library, only has to come by before the room is empty.
- **Silence is what a late program sounds like.** The driver never repeats a block, and it goes to silence and from it by a short fade. When a holder that played ends, the pads are held low.

The names, the two functions that play and the one sound at a time are the owner's decisions. How much flash a sound may have is open (tracker `sound_room_in_flash`). Tones, sweeps and rows on the T-Deck are in 0.1, and so are this kind's port for the micro:bit and the recordings that the board makes of a voice by itself (section 53); the rest follows it (section 20, "Decisions recorded", 30 December 2026 and 1 January 2027).

## Context and requirements

Four programs judge the design: a doorbell that plays a recording, a game whose ball beeps, a device that says a sentence, and a tune that goes on while an LED blinks. The outputs are a PWM pin with a small amplifier on any board, the speaker of a micro:bit V2, which is a pad as well, and the T-Deck's amplifier, a MAX98357A by the maker's schematic [H96], on I2S [Q9] [Q8].

`tone` plays pitches by `Pwm.output` (section 29) and stays: a tune on a piezo needs no samples. It cannot play a recording, since `Pwm.set` is no call for each sample.

**What others give** (read, not run; sources in Appendix C):

| System | How a sound gets in and out | What it leaves to the person |
|---|---|---|
| CircuitPython [Q1] to [Q3] | A WAV file on the board's drive, `WaveFile`, `play` on a `PWMAudioOut` or an `I2SOut`; `play` returns at once | The file must be PCM of 8 or 16 bits, and its guide has five steps in an audio editor for that. The program waits in a loop on `playing`. Samples "should start and end with" the resting value "to prevent audible popping" |
| MicroPython [Q4] | `machine.I2S`, a stream that a program writes, blocking, with a callback, or by `asyncio`; the program states the bits, the format, the rate and the length of the buffer | The WAV's header, the rate, the size of the buffer, the loop |
| micro:bit [Q5] | Built-in sounds, `SoundEffect` with two pitches and a length, frames of 32 bytes; `play` waits unless told not to | A recording has no form of its own |
| Talkie [Q6] | Words as arrays in the source, fractions of a kilobyte each | Only the words that someone encoded |
| Mozzi [Q7] | A function called for each sample | The whole synthesizer, and a loop that must never wait |

**What people get stuck on**, from the same guides [Q3]: a file of the wrong rate, width or number of channels; the length of a sound against the memory; a program that ends or goes on too early; a volume that surprises; clicks at the beginning and the end. The first is the most work and helps nobody, so it is the build's here.

One trap is in the parts themselves. The common advice is a WAV of 22 kHz [Q3], and the MAX98357A takes 8, 16, 32, 44.1, 48, 88.2 and 96 kHz and states that 11.025, 12, 22.05 and 24 kHz are not supported [Q8]. 16 kHz is the lowest rate above a telephone's that it takes.

## Overview

### The first program

```toml
libraries = ["sound"]

[devices]
speaker = "GP15"

[sounds]
doorbell = "doorbell.wav"
```

```sml
fun main {speaker : Sound.speaker} = Sound.play (speaker, Sounds.doorbell)
```

On the T-Deck the line is `speaker = "SPEAKER"`, and nothing else differs. `Sound.speaker` is the library's name for the kind, as `Dht11.sensor` is (section 45).

### Effects, and a sound beside other work

A game's effects need no file. This beeps at each fifth turn of a loop that never waits for the sound:

```sml
val hit = Sound.tone (880, 40)            (* hertz, thousandths of a second *)
val lost = Sound.sweep (600, 150, 200)    (* from, to, thousandths of a second *)
val won = Sound.row [Sound.tone (523, 100), Sound.tone (659, 100), Sound.tone (784, 200)]
```

```sml
if n mod 5 = 0 then Sound.start (speaker, hit) else ()
```

A long sound beside other work has a process of its own, as a tune has in the guide:

```sml
fun music {speaker : Sound.speaker} = (Sound.play (speaker, Sounds.tune); music {speaker = speaker})
```

with a `[[process]]` table for `main` and one for `music`. A sound that another process asks for is a message to such a process, which the program writes as any service.

### The library

| Function | What it promises |
|---|---|
| `Sound.play : speaker * sound -> unit` | Stops what sounds, plays this and returns when its last sample has left the chip and the output is at rest |
| `Sound.start : speaker * sound -> unit` | Stops what sounds and begins this. It returns once the device has accepted the whole sound. The device has room for a quarter of a second of tones and of about as much speech, so a sound no longer than that is not waited for, but for what an earlier process of the same slot left to finish; a longer one is waited for until its last part finds room, in rests of 32 ms for each block that it still needs and 128 at the most |
| `Sound.stop : speaker -> unit` | Stops what sounds. The output goes to rest behind what its hardware has already |
| `Sound.tone : int * int -> sound` | A pitch in hertz for so many thousandths of a second. 0 is a rest |
| `Sound.sweep : int * int * int -> sound` | From one pitch to another in that time |
| `Sound.row : sound list -> sound` | One after the other, with no gap. Of none it is over at once |
| `Sound.ofBlocks : bytes list -> sound` | For other libraries: recorded speech, of blocks as `Samples.take` lends them. What is no block is silent and takes no time |
| `Sound.blocks : sound -> bytes list` | For other libraries: the recorded blocks of a sound in their order, without what else is in it, and with a block of no bytes between two recordings |
| `Sound.samplesOf : bytes -> int` | For other libraries: how many samples a recorded block is played as, 8,000 to a second, by its length and in either form; 0 for what is no block. Nothing is decoded for it |

`play` waits by sleeping, so an entry with no mailbox can call it, and a message that comes meanwhile stays in the mailbox. None of the three answers anything: a device of this kind has no failure that it can tell. An unplugged speaker is silence.

A pitch is held to 20 to 4,000 hertz, a length to 0 at the least and a day at the most. An effect is a square wave whose edges fall on samples, so a high pitch is a little rough; `tone` on a PWM pin is bound to no such grid. What rounding takes from one half wave the next ones get back, so a tone keeps its pitch over its whole length. A sweep takes its next pitch at the end of each half wave.

### How a file becomes a sound

**The table `[sounds]`.** A key is a name that a program can write, and its value the path of a file at or below the project file's directory. The build makes the structure `Sounds`, with one value of the type `Sound.sound` for each line, as it makes `Services` of the processes; what the library hides for that is in section 8 ("Sound files"). The table without the library `sound` is refused with the line to add, or, by a compiler that has no such library, with the words that it has none, and beside one that plays effects alone it is refused too: no program is built whose sounds nothing plays. A program that declares a `Sounds` of its own beside the table is refused, as one name declared twice.

**What is read.** WAV: whole numbers of 8, 16, 24 or 32 bits and floats of 32, one channel or two, 8,000 to 48,000 samples a second. That is what a computer's recorder and the audio editors write without being asked. Two channels become their mean. The rate becomes 16,000 behind a low-pass filter, in whole-number arithmetic, so an image is the same on every host. Nothing makes the file louder or quieter by itself; two channels that are each other's opposite cancel, as in any mean. A float that is no number, or lies outside the full scale, is refused with its place. Anything else is refused with what the file is and one command that makes a WAV of it: an MP3 is named as one. The command names no file, since a path that a stranger wrote is nothing to paste into a shell. Section 8 has how the compiler reads and converts ("Sound files").

**The whole table has a bound.** A build converts at most as many samples as the largest slot of any board has bytes, over all lines of `[sounds]`, whether the program names them or not. The length of each result is computed from the file's head and held to that bound, and to the greatest length of a constant, before anything is converted. So no file and no list of files makes a build long or large.

**What the image holds** is a constant string of bytes for each sound that the program names, and nothing for one that it does not. There is no new section and no new form of value. The build prints the seconds and the bytes of each sound, and says of one that no code of the image reads that the image leaves it out. `smlm run` says the image's size below that, and what the image has over a board's slot is refused where every such image is.

The board decodes no music file and has no file system: a sound is loaded with its program or not at all ("Alternatives considered").

### The device

`Samples.output` is a kind whose four operations are:

| Operation | Form | What it does |
|---|---|---|
| `send` | fill | Lends the free room of a block of samples. `Busy` while no block is free |
| `sendRecorded` | fill | Lends the room for one block of recorded speech, in either form that a microphone makes them in, which the block's length tells (section 53). `Busy` as `send` |
| `cut` | call | Drops every accepted sample that the hardware does not have yet |
| `over` | call | `Ok` when all that was accepted has left the chip and the output is at rest, and `Busy` until then. `Ok` bears how many gaps the sound had since the last cut: how often the room was empty or the handler late, and more came behind it |

A recorded block takes one of the eight places, among the blocks of `send` and in the order of their sending, and becomes samples at its close, in that place and by the same law, so the handler has no more to do for it than for a block of samples. The law takes 0.3 dB from IMA ADPCM's distance of 20 between a voice and its error, and nothing from the denser form's. What is no block of either form is accepted as nothing, since a program may have it from a stranger. A block of the denser form is played on from the one that was accepted before it. It is the first of a recording behind anything else: a cut, a new holder, a block of `send` or of the other form, and bytes that are no block, none among them, which is what the library hands over between two recordings of a row. An output that came to rest because the program was late is none of these, as no block is missing there. Each operation answers `Busy` from the end of a holder until its end policy is carried out, so a new holder neither cuts nor counts what the last one left to finish. The device signals its watch then, and when a block becomes free or the output comes to rest after a `Busy`.

The room is eight blocks of 512 samples, 256 ms. The library fills each block but the last of a tone or a sweep, so one of a quarter of a second fits an empty room. A recorded block lasts as long as it does, 30 ms at the most, or 40 in the denser form. So of a recording the room holds as much only if all its blocks are full, and a row of many short sounds is waited for sooner. The kind has no parameter: the rate and the form of a sample are the kind's own, and a port that cannot make the rate within one part in a thousand has no entry of it.

**One kind for both outputs.** What differs is behind the room: a port takes a run of samples, writes it in the form its block sends, starts it and reports its end. That is the division of section 29's strips. A program cannot tell the two apart, and one project line moves it between them. Where the two outputs differ for the driver is the level of rest, zero on I2S and the lowest on a PWM pad, and that is the port's word.

**What a port gives the driver.** Six functions and three numbers: to open, to answer whether the hardware has stopped, to start a run, to stop, a lock and its release; the level at which its hardware rests; how many runs of that level it needs before a sound whenever it begins anew; and the share of its level at which recorded speech is played, all of it but where the board's own loudspeaker bears less ("How loud a sound is"). It reports each run once, when the hardware reads nothing of it any more. The driver asks whether the hardware has stopped before it makes a run, for a close as for a report, so a sound never begins on clocks that stand still without its silence. The stop is the last that the driver does with the place in a report, so a port that forgets the place there is quiet from then on. The driver hands over levels of 16 bits, and the port writes them in its hardware's form over themselves, in a run that is as long as an I2S frame for each level. So no second copy of a run exists.

**What the device does and what the program does.** The driver keeps two runs of 128 samples, 8 ms each, and hands each to the hardware as soon as it is made: one plays, and one is the hardware's next. Three things must be in time, and each has its own bound:

- **The hardware goes from one run to the next by itself**, since the next sample is due within 62 µs. A port arranges that with the means of its chip, as two DMA channels that start each other, and no handler stands between two runs.
- **The handler makes the run after that within 8 ms.**
- **The program commits more before the room is empty**, 256 ms after it was full. The library comes back when half the room is free, so it has about 128 ms to be given its turns and to fill. Section 11's rule shares the processor among processes and apps and promises no such time, so that no gap is heard beside other work is measured and not promised.

**When the program is late** the room runs empty. The driver cannot tell that from the end of a sound, and treats both alike: it goes to rest. What is accepted next, with no cut between, tells it that there was a gap, and it counts it. `Sound.play` says a count above 0 in the log, so that a gap is known and not guessed at from a sound that is hard to understand. Where the handler is late the port's hardware stops behind the runs that it has, falls to rest and never repeats a run as a buzz. The port says so when the driver asks, and the sound goes on from rest, behind the silence and the fade of any beginning. One moment is left: hardware that runs out while the driver makes that very run, some tens of microseconds after it answered, begins the run without that silence. In the middle of a sound that is a click, and it takes a handler that is late by a whole run but for that moment. A sound that comes as the last zeros end can meet it with no handler late: it has its fade, and an amplifier that wakes loses the first milliseconds of it.

**A cut** drops the committed blocks. What the hardware has plays out, two runs or what is left of them, so at most 16 ms, and the fade follows from the level where it ends. A block that is lent at that moment is no accepted sample: it stays the program's, and its close commits it behind the cut. No memory is written while the hardware may read it, and a run is free again only at its own report.

**Clicks.** A PWM output rests at low and plays around its middle, and a recording may begin and end at any level. So between rest and a sound, and after an empty room or a cut, the driver plays samples of its own, a **fade**, from the level where the output stands to the one that comes. No sample of the program is changed or lost for it. Its step is at most 1/128 of the full scale, whatever the sound, so the longest fade takes 8 ms to a rest in the middle, as I2S has it, and 16 ms to one at the lowest level, as of a pad; within a sound the steps are the sound's. On I2S rest is zero, and the driver sends a whole run of zeros before it stops the clocks, which also covers what a block still holds in its queue when it reports a run; the amplifier goes to standby when its bit clock stops, and wants its two clocks stopped together [Q8]. It takes up to 7.5 ms to turn on [Q8], so the zeros before a sound are at least that long, or a short beep loses its beginning. That is one run, which the T-Deck's port states, and it goes before every sound that finds the clocks still; a sound that comes while the last zeros play needs none.

**How loud a sound is, is decided in one place, the library.** The driver and the ports play each sample at its own level, so a sound is the same on every board and a fade's step is the same share of it. **Recorded speech is the exception**: it is near full scale already when it is made, three quarters of it at the most (section 53), which a loudspeaker that is held to less cannot have, and to cut it flat there would make it hard to understand. So the driver multiplies it, and nothing else, by the share that the port states: all of it on a pad, and on the T-Deck a third, with which the loudest of a recording is just what its loudspeaker may have. No word of a program knows of it, and what is sent to another board is the recording as it was made. A port whose loudspeaker is part of the board only holds a level to the most that this loudspeaker may have, where there is such a level, as on the T-Deck (section 41, "The speaker") and not on the micro:bit (section 36): that protects a part and sets no volume. A square wave at full scale is more than the T-Deck's amplifier can give without distortion, and far more than so small a loudspeaker should have (`records:research/2027-01-01-sound-on-the-t-deck.md@b18469e`), so the library makes an effect at an eighth of full scale. A recording has the level that its file has. Whether one needs a volume is asked when recordings are built, and the volume is then a word of the device's line ("Stages").

**The ports.**

| Port | Where the samples go | Facts it rests on |
|---|---|---|
| RP2040, RP2350, PWM | DMA to the slice's level, paced by a DMA timer whose fraction follows from the chip's clock: 2/15625 of 125 MHz and 1/9375 of 150 MHz are each 16,000 exactly. The carrier is 62.5 kHz, of 2,000 and 2,400 levels, above hearing | [H16, 2.5.5.1, 4.5]; for the RP2350 [H71, 12.5, 12.6]. The unit's pins are the pad, its slice, the DMA channels and the timer |
| nRF52833, nRF54L15, PWM | The PWM unit's own list in RAM, 16 MHz over 500 levels, each value for two periods: 16,000 as exactly as the chip's clock. EasyDMA cannot read flash, and it never has to. How the two runs follow each other and why none is repeated is section 36's ("Sounds, sample by sample") | [H87, 6.16]; [H26, 8.15], where a list's length is in bytes and not in values, and the output behind a list is another |
| ESP32-S3, I2S | The I2S block by DMA, 16 bits, the same sample on both channels (section 33, "The I2S transmitter"). An empty transmitter can be set to stop and not to repeat its last frame | [Q9], pads 7, 5 and 6 of the T-Deck; its clock [H60, 28.6] |

An outside I2S amplifier on a Pico is the same kind at an entry named by its three pads, over a state machine of the chip. It comes when somebody has the part.

### The end

A `Samples.output` has two end policies: `finish`, the default, plays what was accepted and then rests, and `cut` rests at once. So a program that calls `start` and returns is heard to the end, for the room and the two runs at the most, 272 ms, and the fade, 16 ms at most. Its end counts from the output and not from the DMA: the last sample has lasted its time and the output is at rest before the device is quiet. **After either the pads are held low**, one on PWM and three on I2S, whose clocks stand still. A holder that never played ends with the pads as they were, not driven. That departs from section 13's default, by which a pad is let go: an amplifier's input that nobody drives hums, and low is where the pad rests between two sounds. Until the first sound the pad is not driven, as any output's. What is wired to a speaker's line is a speaker by that line, so a load that is on while its pad is low has no place there, which the page says.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| Every sample accepted is played once and in order, or was cut | The room has one writer and one reader, and a run is made from it once | A DMA that wraps; a run started twice | A scripted port that records what it was handed, with the handler and the program late at each point |
| Between rest and a sound, and after a cut or an empty room, no step of the output is above the fade's bound | Every such way is the driver's one fade, of samples of its own | A `cut` that writes the middle at once; a first sample at full scale with no fade | The recorded levels of a start, an end, a cut of a sound that ends at each sample of a run, an empty room and a late report, for a constant full level and for a sound of one sample |
| The hardware and the program never have one piece of memory at a time | A lent block is not committed, a committed one is the driver's, and a run is free at its own report alone; room and runs lie in the binding's place, which stays until the unit is quiet (section 13) | A `cut` that gives a run back before its report; a late report that frees the run after | The scripted port, which compares each run that it has played with what it was handed: a cut and a reset inside a fill, an empty and a partial fill, a report that comes late, all of these in random order against a plain list of the samples, guards around the place |
| No sample is copied to the heap | `play` hands a slice of the image's constant to a builder that writes the room | A concatenation on the way | Counting: the bytes allocated by `play` of 16,000 samples and of 32,000 are the same but for the turns of its loop |
| The driver reads the program's memory never | It plays from its room, which the fill's close handed over | A driver that keeps the address of a constant | The form of the operation: a fill hands over no address |
| A program that names no speaker pays nothing | A place's storage is a binding's (section 13), and unreached code is not emitted | A room in the driver's own state | The images of the examples before and after; the arena's bytes with and without the line |

## Interfaces

One kind, `basis/kinds/samples.toml`, whose generated structure is `Samples`; one library, `sound`; one table of the project file, `[sounds]`, and one structure that the build makes of it. Nothing is added to the instruction set, the image's format or the runtime's interface. The rows that build this edit first: section 8, for the table and its reader; section 13, for the kind's end; section 28, for what the build prints; section 37, for the library; and each port's section, for its block and pads.

## Failure handling

- **A file that is missing, cut short, or no WAV**: the build stops at its line of the project file.
- **A program that computes for longer than the room lasts**: a gap of silence, then the sound goes on where it stopped. The guide's answer is a process of its own for the sound.
- **A flash that is being written** cannot be read on some chips, so neither the program nor a handler in flash runs. The driver's handler, and what it reads, lie where the port keeps what must run then. A save of section 42 falls between two runs of the engine, and one that masks interrupts for longer than a run is a gap.
- **A restart** cuts or finishes the old sound by the end policy, and every operation answers `Busy` until that is over, which `play` and `start` wait out.

## Security

The sound file is untrusted input of the build. Its reader checks every length against what is left of the file and every product before it is made, takes files of at most 16 MiB together, holds the work of the whole table to the bound above, and lands with a fuzz target. The words of a file's inner texts are never shown. A path is spelled without a parent directory and not from the root; a link inside the project's directory is trusted, as section 37 trusts it for the program's own files. On the board nothing parses: the samples are bytes of a constant, any byte is a sample, and admission judges the image as before. The driver gives no address to a program and takes none. A recording is part of the image, so whoever reads the flash can hear it.

## Verification

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| The reader | Each width, both numbers of channels, five rates and odd chunks give the samples that an independent converter gives, within the last step of the law; each cut of a file is refused | A chunk's length taken unchecked; a table of many small files above the bound; a filter left out, heard as a mirrored tone |
| The build | A sound that is not named adds no byte; the same file gives the same image on two hosts | A table of all sounds |
| The kind | The invariants above over the scripted port; the fake in the evaluator and compiled gives the same bytes for each function of the library | A run that is repeated; a fade that is left out; a cut that takes back a run before its report; a late stop that goes unnoticed |
| Meaning | The room's bytes of a `tone`, a `sweep` across a block's edge and a `row` are those of a function from a sample's number to its value | A phase that begins again at each block |
| `start` and `play` | `start` of 200 ms returns with no sleep; one of a second returns once its last block was accepted and before it is over; `play` returns with `over` at `Ok`; a `play` of a new holder waits out the last one's `finish` | A `play` that returns when the last block was accepted |
| Cost | The steps and the fuel for a second of recording and of a tone, waits included, no more than twice the figures of "Costs" | A copy sample by sample |
| By ear and by meter | On each board: a sentence is understood; a tone of 1,000 Hz is within one part in a thousand; no click at the start, the end and a cut; no gap in a minute beside a process that computes and one that draws; low after the end | None: a person listens |

## Costs

No figure of this table is in the records yet (tracker `sound_unmeasured`). *Measured* is by a probe of the library over `Stream.writer` with the compiler of commit `e7acbe2c1`, or on a Mac with a synthetic voice saying one sentence of 2.6 s. *Computed* is from this design.

| What | Cost | How known |
|---|---|---|
| A second of sound in flash | 16,000 bytes | Computed: the form |
| The library with the first program, without its samples | 1,064 bytes of image, of which a program that sends one byte to a writer has 360 | Measured, on the probe |
| A program that plays one tone, and one with a game's two effects | 1,356 and 1,408 bytes in all, of which 208 are those of a program that only names the speaker | Measured, on the library without recordings |
| A sound that the program does not name | 0 bytes | Measured, on the probe |
| Arena, for a program with a speaker | The room, 4,096 bytes, and two runs: 512 bytes for PWM, 1,024 for I2S. With its state 5,564 bytes on a 32-bit chip, of which 350 are the decoder of the denser form, and the row of its binding. The driver as built takes the 1,024 | Counted from the structure, which a test holds under 5,660 |
| Arena, for the samples in the image | 500 bytes for each second: the start map that admission keeps of every constant (section 16). About 7,900 for a full slot | Computed: a bit for each word |
| Arena, for any other program | 0 bytes | Section 13's rule |
| Steps for a second of recording | About 1,800: 31 blocks of some 40 steps and 16 bulk copies each. The waits are not in it. At the 2.7 million steps a second of one workload of section 46's model, under 0.1 % of an RP2040; bulk copies are dearer than that mean step | Computed |
| Steps for a second of a tone | 63 for each half wave: 110,700 at 880 Hz, some 4 % of the same. A half wave of a sweep is 77, and a second of silence 11,600 in all. Waits are in them | Counted, which a test holds to 66, 80 and 12,000 |
| The heap, for a block of an effect | Two objects, whatever its pitch, and one copy for each half wave, from the image into the room | Counted |
| The driver | 125 handlers a second of 128 samples each. On an M0+ a sample is 20 instructions, some 25 cycles: 0.3 % of an RP2040, and the port's own form of it beside. The step that begins a sound makes two runs, and its price is 4 | Counted in the compiled loop; the cycles are not measured |
| The driver's code | 1,048 bytes on an M0+ and 1,110 on an M33 built for size, in a firmware whose board has a speaker | Measured, without a port |
| From `start` to the first sample | The zeros that the hardware needs, 8 ms on the T-Deck, where its clocks stood still; the fade from rest, for an effect 1 ms on I2S and 8 ms on a pad, which rests at its lowest; and at most 16 ms more where another sound is cut | Computed |

**How many seconds fit,** beside a program of 10,000 bytes, in the slot as it stands (section 28):

| Board | Slot | Seconds |
|---|---|---|
| Pico, Pico 2, T-Deck | 262,144 bytes | 15.7 |
| micro:bit V2 | 135,168 bytes | 7.8 |

A Pico's flash is 2 MB and the T-Deck's 16. The slot's length is a figure of section 28 and not the chip's, and those boards have flash for more: on the Pico somewhat under a megabyte, since the slot begins in the middle, and there about a minute at the most (tracker `sound_room_in_flash`). One constant holds at most 262,136 bytes, 16.4 seconds, so a longer recording would be a `row` of several, which the build makes. The start map grows with it, by some 30,000 bytes for a minute.

**What the law buys.** The error of the voice, as a mean over stretches of 20 ms in which there is speech: 35 dB below the voice by µ-law, against 26 by plain bytes. Four times quieter, it is 34 against 16. A recording's quiet parts are where a byte hisses, and a law costs the driver a table of 512 bytes, or a few shifts.

## Stages

- **First**: `[sounds]`, the kind, the library, PWM on the RP2040. **Second**: the T-Deck. **Third**: the micro:bit, after its waves (tracker `microbit_waves_and_analog`).
- **When a program asks**: a volume on the device's line; noise, as a drum or an explosion has; I2S on a Pico; a sound that a program computes sample by sample; four bits a sample, for twice the seconds; a file of another sort.
- **Never in this library**: sounds that are mixed, an instrument, a decoder for music files, a microphone.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| How a sound gets into a program | A line of the project file for each file | *Text in the source*: 16,000 numbers a second. *Every file in a directory*: a sound that nobody named, and a typing error met at the use alone. *A file system on the board*: a second thing to load, which can be missing. *A general `[files]` that gives bytes*: the program then says what the bytes are, and what is wrong with a file is found on the board. The table's reader is written so that `[pictures]` can stand beside it (section 44, "Stages") |
| Who converts | The build | *The person*: five steps in an editor, and the commonest failure of all. *An outside converter that the build runs*: a tool to install for one filter |
| The form of a sample | 8 bits by µ-law | *Plain bytes*: the same size and up to 18 dB worse. *16 bits*: half the seconds. *Four bits (IMA ADPCM)*: twice the seconds, a decoder with a state in the driver, and a sound that can begin only at a block's start. It is the first thing to add if flash is short |
| The rate | One, 16,000 | *The file's own*: a rate in the value, in the operation and in the driver, two sounds of a row that differ, and an amplifier that refuses 22,050. *8,000*: a telephone, whose s and f are alike |
| The kind | A writer with a room | *A driver that plays a constant of the image by itself*: no process needed for a long recording, but a new form of operation that lends the image's bytes beyond a step, a check that they are the image's and not the heap's, which moves, and a second way in for effects. *`Stream.writer` itself*: a speed in baud and an end of bytes, and a pad cannot be a serial output and a speaker under one kind. *`Pwm.output` at each sample*: 16,000 calls a second |
| Two kinds, for PWM and I2S | One | *Two*: the program would say how the speaker is wired, which its project file says |
| Two sounds at once | No | A beep over music is the one wish behind it. *A mixer in the driver*: a second room, a rule for loudness and for what is cut, in every program with a speaker. *One in the library*: the bytes of a law cannot be added, so each sample is computed, some 20 steps for each: 320,000 a second, an eighth of an RP2040. A game whose effect cuts its music, as most small ones do, needs neither |
| One function or two | `play` and `start` | *`play` alone, returning at once*: the program that ends too early, and a loop to wait. *`play` alone, waiting*: a game that stands still for each beep |
| Who tells a gap | `over`, with a count for each holder and since its last cut, which `Sound.play` logs | *Nobody*: a sound that is hard to understand, and nobody knows whether it has holes. *An error of `send`*: an answer that every program would throw away |
| How a program learns the end | `over`, yes or not yet | *A count of what is left*: a promise about how many samples each chip's block still holds, for which no program has a use |

## Risks and open questions

1. **Nothing here was heard.** The fade's length, the carrier's noise through a cheap amplifier and what a small speaker leaves of a voice are for the first board to say (tracker `sound_unmeasured`).
2. **What to wire.** A loudspeaker on a bare pin draws too much. The page must name one amplifier, and a resistor and a capacitor before it if the amplifier needs them, after it was tried.
3. **The T-Deck's loudness.** No line sets it, and the amplifier's gain is wired. Its port holds every level to a quarter of the full scale (section 41). Speech that a microphone recorded is played at a share that fits below that. A sound file's samples are not, so its peaks are cut where they are louder: before files play there, either the build makes them quieter or a volume on the device's line does.
4. **From the micro:bit's speaker** no sound of samples was heard yet (section 36).
5. **The time to start.** A long image is read whole at each start for its digest (section 28). What 256 KB cost a Pico was not measured here.
