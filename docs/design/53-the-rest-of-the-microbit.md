# 53 The rest of the micro:bit: microphone, radio, touch, compass and light

## Decisions every reader needs

- **Six things of the board are still unused, and each becomes one or two words of a library**: the microphone as loudness, messages between boards, the logo and the rings that feel a finger, the compass, recorded speech, and the brightness of the room. In that order of worth. **Together they are one showpiece, a voice message from board to board** ("Voice messages"), by which the design is measured.
- **Messages between boards are Bluetooth's own advertisements**, in the longer form of Bluetooth 5. A text, a number or a voice goes to every board of a group, with no pairing and no connection, several times over in the place of an answer. The nRF52840 Dongle and the nRF54L15-PDK understand it as the micro:bit does. Boards with MakeCode or MicroPython do not: they speak a radio of their makers', which is out of 0.1 ("Later: the makers' own radio").
- **Speech can be recorded, and a recording is a sound like any other.** `Microphone.record` answers a `Sound.sound`, which `Sound.play` plays. It lies in the heap of the process as a row of small blocks, each copied once on its way in and once on its way out. About ten seconds fit, beside messages, in a program that does little else, at 8,000 samples a second and four bits a sample, and about 23 by the denser of two codecs.
- **Two codecs, both standards, in the blocks that a WAV file has: IMA ADPCM, and GSM 06.10 for twice the seconds.** A program that says nothing gets the first, and one word in the microphone's line of its project file asks for the second. A block says by its length which of them made it, so a program's text, a kept sound, a loudspeaker and a voice from the air need no word of it ("The denser codec, and how a program asks for it").
- **A touched pad is used as a button is.** `Touch.down logo` stands where `Button.down a` stands, and the library `button` tells a press of either.
- **The light beside the microphone is the board's own wiring.** It is fed by the pad that feeds the microphone, so no program can listen in the dark.
- **Whatever the air brings is a stranger's bytes**, held to one packet of 124 at a time, eight at once, and a length that the program states. A flood is answered by not listening for a while, so that it costs a bounded share of the processor, and no message of it is handed to a program that did not ask.

## Context and requirements

The owner, 1 January 2027: the microphone is for 0.1, everything of this popular board should be supported, and messages between boards are for 0.1. Then, of recorded sound: "let's build a microbit to microbit messaging app that sends audio messages"; and of the way: "I also think we should use BLE for messaging instead of non-standard radio, with voice messages sent over ble in small chunks". Section 36 has the board and its memory, and section 31 Bluetooth for a phone. The waves, the speaker for tones and the contacts that measure a voltage are section 36's too. Section 49 has recorded sound and its speaker.

The reader to serve has a board, a cable and a wish of one sentence. What the two common systems give for it (read, not run; sources in Appendix C):

| Part | MakeCode | MicroPython | What it leaves to the person |
|---|---|---|---|
| Loudness | `sound level`, 0 to 255; `on loud sound` | `sound_level()`, 0 to 255, and `sound_level_db()`; `was_event(LOUD)` [A7] | Which number is loud |
| Recording | An extension: 51,200 bytes at 11,000 samples a second and one byte each, 4.7 seconds; one recording at a time [A5] [A3] | None at the commit that was read [A7] | A second one overwrites the first |
| Messages | `radio send string`, `send number`, `on radio received` [A6] | `radio.send("heart")`, `radio.receive()` [A7] | Neither reads the other's text |
| Touch | `on logo pressed`, `pin P0 is pressed` | `pin_logo.is_touched()` | A pad is measured at the start and has to be free then [A4] |
| Compass | `compass heading` | `compass.heading()` | A game of tilting before the first answer, which begins by itself [A2] |
| Light | `light level`, 0 to 255 | `display.read_light_level()` | A rough number |

## The programs

Each is whole but for its project file, whose lines of `[devices]` stand in front of it. Those that draw also have the ten lines and the process of `grid`, as `examples/heart` has.

**A lamp that a clap lights.** `microphone = "MICROPHONE"`, `lamp = "P0"`:

```sml
fun run (microphone, lamp, lit) =
  ( Pin.set (lamp, lit)
  ; Process.sleep (Time.fromMilliseconds 300)     (* the clap's echo *)
  ; Microphone.waitFor (microphone, 80)           (* decibels *)
  ; run (microphone, lamp, not lit) )

fun main {microphone : Microphone.microphone, lamp : Pin.output} =
  run (microphone, lamp, false)
```

**Two boards that send each other a heart.** `radio = "RADIO"`, `a = { at = "A", pull = "up" }`; the same program is on both:

```sml
val heart = Grid.picture ["01010", "11111", "11111", "01110", "00100"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun run (radio, a, button) =
  let val button = Button.step (button, Button.down a) in
    if Button.pressed button then Radio.send (radio, "heart") else ();
    case Radio.heard radio of
      SOME (Radio.Text "heart") =>
        (show heart; Process.sleep (Time.fromSeconds 1); show dark)
    | _ => Process.sleep (Time.fromMilliseconds 10);
    run (radio, a, button)
  end

fun main {radio : Radio.radio, a : Pin.input} = run (radio, a, Button.released)
```

For the second in which a heart is shown the program does not look at its button.

**A touch on the logo.** `logo = "LOGO"`, `lamp = "P0"`:

```sml
fun run (logo, lamp, finger, lit) =
  let
    val finger = Button.step (finger, Touch.down logo)
    val lit = if Button.pressed finger then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (logo, lamp, finger, lit)
  end

fun main {logo : Touch.pad, lamp : Pin.output} = run (logo, lamp, Button.released, false)
```

**A compass needle.** `motion` and `magnet`, both at `INTERNAL`, with the addresses 0x19 and 0x1E. The ring asks the person to turn the board every way:

```sml
val ring = Grid.picture ["01110", "10001", "10001", "10001", "01110"]
val needles = Vector.fromList
  [ Grid.picture ["00100", "00100", "00100", "00000", "00000"]
  , Grid.picture ["00001", "00010", "00100", "00000", "00000"]
  , Grid.picture ["00000", "00000", "00111", "00000", "00000"]
  , Grid.picture ["00000", "00000", "00100", "00010", "00001"]
  , Grid.picture ["00000", "00000", "00100", "00100", "00100"]
  , Grid.picture ["00000", "00000", "00100", "01000", "10000"]
  , Grid.picture ["00000", "00000", "11100", "00000", "00000"]
  , Grid.picture ["10000", "01000", "00100", "00000", "00000"] ]

fun run compass =
  ( ignore (Grid.show (Services.screen,
      case Compass.heading compass of
        SOME degrees => Vector.sub (needles, (382 - degrees) mod 360 div 45)
      | NONE => ring))
  ; Process.sleep (Time.fromMilliseconds 100)
  ; run compass )

fun main {motion : I2c.device, magnet : I2c.device} = run (Compass.start (motion, magnet))
```

**Say something, press A, hear it again.** `microphone = "MICROPHONE"`, `speaker = "SPEAKER"`, and `a` and `b` with the pull up as above:

```sml
(* Listens for four seconds.  Then A says it again, and B listens anew. *)
fun run (given as {microphone, speaker, a, b}, said) =
  if Button.down b then run (given, Microphone.record (microphone, 4000))
  else
    ( if Button.down a then Sound.play (speaker, said) else Process.sleep (Time.fromMilliseconds 10)
    ; run (given, said) )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   a : Pin.input, b : Pin.input}) =
  run (given, Microphone.record (#microphone given, 4000))
```

**A night light.** The process of the LEDs is `Grid.scanWithLight` in the place of `Grid.scan`:

```sml
val lit = Grid.picture ["11111", "11111", "11111", "11111", "11111"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun run self =
  ( case Grid.light (Services.screen, self) of
      SOME light => ignore (Grid.show (Services.screen, if light < 40 then lit else dark))
    | NONE => ()
  ; Process.sleep (Time.fromSeconds 1)
  ; run self )

fun main ((), self : int Process.mailbox) = run self
```

These six were type-checked and built over stand-in libraries with these signatures. None has run on a board, and a stand-in does not say that a line of the project file is right.

## The microphone

**The part** is an analog microphone, Knowles' SPU0410LR5H, behind a capacitor on the pad 0.05, in the middle of a divider of 33 and 1 kilohms. The pad 0.20, `RUN_MIC`, feeds the microphone and the divider, and a red LED on the front with them: "D70 always lights when mic powered" [H80, both schematics, page 2]. The makers state its sensitivity as -38 dB, give or take 3, at 94 dB of sound, and 100 Hz to 80 kHz [A8].

**The entry is `MICROPHONE`, of the kind `Samples.input`**, the other half of section 49's `Samples.output`. The pad 0.20 has no entry and no name.

| Operation | Form | What it does |
|---|---|---|
| `listen` | call | Says what the device does from now on: rest or measure. At rest the microphone has no supply and the LED is dark |
| `record` | call | Records so many thousandths of a second, and rests behind them by itself |
| `loudness` | call | The loudest moment since the last such call, in decibels, or `Empty` while nothing was measured |
| `take` | take | Lends the oldest recorded block, or answers `Empty`, `Lost` with the number of samples that are missing there, or `Over` behind the last one |

A device rests until its holder asks, and again when its holder ends. Its one end policy is `drop` (section 13, "An input of samples").

**The library is `microphone`:**

| Function | What it promises |
|---|---|
| `Microphone.loudness : microphone -> int` | The loudest moment since the last call, in decibels. The first call waits until there is one |
| `Microphone.waitFor : microphone * int -> unit` | Returns once it was louder than so many decibels, after a look at which it was quieter. It knows levels and no claps: an echo that comes back loud is a second one, for which the lamp's program rests a moment |
| `Microphone.record : microphone * int -> sound` | Listens for so many thousandths of a second and answers what it heard. The microphone rests behind it |
| `Microphone.recordWhile : microphone * int * (unit -> bool) -> sound` | The same, ended sooner by a function that says no, as a button that is let go. It is asked some thirty times a second, and what was heard since the last whole block is left out, less than 30 ms. It may ask for the loudness |
| `Microphone.rest : microphone -> unit` | Takes the supply, and with it the LED's light |

**Loudness has a unit, decibels of sound pressure.** It is the strength of one run of 8 ms around the run's own middle, so the level at which the divider rests is no part of it, and the lowest notes weigh less. A number that means something on every board is worth more than the makers' 0 to 255: about 60 is a person who speaks beside the board, and a clap is above 80. MicroPython has such a figure too. The port knows its microphone's sensitivity and the converter's scale, and nothing else. The figure is good to a few decibels, by the part's own spread, and it is no instrument. What the quietest figure is, where the converter's own noise begins, the board has to say (tracker `microbit_microphone_unheard`). The loudest moment since the last call, and not the one now, is what lets a program look fifty times a second and miss no clap.

**How it is sampled.** The converter runs by itself at a rate of its own timer, which it can do for one channel [H87, 6.21.2.2], and writes runs of 8 ms by DMA. It goes from one run into the next without the processor, by a wire inside the chip from the end of a run to the start of the next, so no handler's delay leaves a gap. A handler that is late for longer than a run finds it out, since the run behind the one that it was called for is full too, and begins anew: what came meanwhile is lost, and no run is handed on that is half old and half new. It measures against a quarter of the supply, with its greatest gain, four. So full scale is a sixteenth of the supply, and the divider, which the same supply feeds, rests at 47 % of it on a cable and on a battery. The makers do the same [A1] [A2]. Three things follow for the port:

- *The microphone hears far above what 16,000 samples a second can hold*, and nothing filters before the converter. So it is sampled at eight times that rate and averaged, which the converter does itself before it writes a result [H87, 6.21.2.4]: a run takes the memory of its averages alone. Eight is the most that it can do by itself: it converts 200,000 times a second at the most, and averages by powers of two. Averaging weakens most of what would come back as a tone and does not take it away: what lies near 128,000 itself is heard as a low tone. Whether a room has such a source is for the board to say.
- *A voice is small there.* At 65 decibels it is some 0.45 mV of 200, by the stated sensitivity. So a recording is amplified, and nobody can say of a microphone that was never heard by how much. **The factor is the port's figure, its greatest, and less where a voice is loud**: with it the loudest level of the last moments stays at three quarters of the scale at the most, or somewhat higher where the pauses are cleaned. The driver holds each run back for the time of one more, 8 ms, so it falls before the run that needs it and no sample is ever cut off at the ends of the scale. Where the pauses are as they were heard it comes back slowly, in about a second, so that they do not swell; where they are cleaned ("How a recording is cleaned") it comes back by two thirds in an eighth of a second, so that each word is loud and a click is forgotten before the next one. Nothing bends the wave: each sample is multiplied, by a number that changes evenly. So a person who holds the board before the mouth is near full scale, where the small loudspeaker needs it, and one at half a meter is not far below, and a pause is never louder than the greatest factor makes it. What is below some 350 Hz is weakened before it is measured, as on a telephone: this loudspeaker cannot play it, and it would only keep the rest quiet. It is the driver's, for every port alike. On this board the greatest factor is 384. It was 128, and the owner said of a sentence from a hand's width: "volume is low and it's veiled by noise".
- *The level at which the divider rests is not the voice's*, and neither is a breath or a hand on the board. So the driver takes off what changes more slowly than some 80 times a second, before it amplifies. The loudspeaker gives nothing of that.
- *The first milliseconds* after the supply comes are the capacitor's, and are thrown away: four runs, until the board has said how many it takes.

**The converter is the microphone's alone while a program has it.** The contacts that measure a voltage (section 36) use the same one, and it cannot make a second kind of conversion while it runs by itself [H87, 6.21.2.2]. So the table states each of the converter's inputs as a pin, a thing that one unit at a time can have (section 13, "The board's side"): a contact that measures a voltage has its own input, so several go together, and the microphone has all eight. A program that names both is refused at its load, with both names. To read a voltage in the middle of a run was the first thought. It stops the run, its time beside a radio's interrupt has no figure yet, and a program may ask for voltages without a pause, so neither a recording nor a voltage could promise anything. A sound meter with a knob is what this costs; it comes when a board has shown what one reading takes from a run (tracker `microbit_microphone_unheard`).

**Elsewhere.** The T-Deck's microphones come over I2S through a converter of their own, as the same entry, `MICROPHONE` (section 41, "The microphones"), and a Pico's will be a module on I2S or an analog one on a contact. Each gives runs of samples at 16,000 a second, which is all that the driver asks of a port, and its sensitivity. The T-Deck has no light beside its microphones, so there the program has to say on the screen that it listens: nothing in the port does it, and the board's page and its example say so and do so.

### How a recording is cleaned

**This converter's own hiss is as loud as a soft voice.** In a quiet room a recording of this board had some 10 counts of it behind the driver's filters, where words from a hand's width had 23 to 38: 14 decibels between a word and a pause, which a person heard as a veil. Most of it is white, 9 parts in 100 come from the rows of the LEDs and 5 from what the firmware does every 8 ms. The chip's maker states 9 good bits of the converter at a gain of 1 [H87, 6.21.8.1], which is hiss of that order, so it is taken for the converter's and not for the microphone's or the room's; the same measurement with the microphone unfed would show it (tracker `microbit_recording_unheard`). Two things are done:

- *At the source*, eight conversions to a sample in the place of four, which should take 3 decibels off what is white, and costs nothing. A longer time for each to take hold of its input is for sources of more than 10 kilohms [H87, 6.21.1.2], and this one has about 1. Twelve conversions would take nearly 2 decibels more and a kilobyte of RAM, since the converter cannot average three itself. Of the chip's known errors none is about noise.
- *In the driver*, what sounds like hiss is taken out of every recording before its factor is found.

**The driver cleans by four bands, an octave each but for the lowest.** A band of a run that is no stronger than the hiss in it is turned down to a twentieth, one that is far stronger stays as it is, and one in between is weakened by twice the hiss's share of it. So a hiss is heard only under a sound that is louder than it in the same band, where it is hardly heard. A band closes over some runs, evenly over each, and opens within the first thousandth of a second of the run that is louder, so that nothing clicks and a word begins with what it has: a short sound in a pause, as a t, loses 3 decibels at the worst place in a run and 1 to 2 at the others, where a gain that opens over the whole run took 13 off it. The bands are differences between a level and the mean of its neighbors, near ones first and then ones twice as far apart. So they add up to the sound exactly as it was, whatever they are, and there is no table of a window and no transform. A recording is later by seven of its samples for it.

**How strong the hiss is, the port states at the most, and the driver learns below that.** The statement is one number, `most_hiss`, of white hiss in the hardware's samples. From it each recording starts, and goes down where a band is quieter for some tenths of a second, and slowly up again, by steps of the statement and not of what it has come down to, and never above it. So it is known again some seconds after a microphone that gave nothing at all. Each half has its reason:

- *A figure alone* is right for one board and one way of sampling, and would be measured again for every other. In computed mixtures more than half of the hiss stays where it is 5 decibels too low, and a voice from half a meter suffers where it is 6 too high.
- *Learning alone* takes what stays for hiss: a whistle that is held, or a soft voice that speaks on. Below the statement nothing but hiss can be learned away. A steady tone whose peaks are five times the stated hiss changes by less than 1.5 decibels, however long it lasts, and one of 25 times by a quarter of one.

**A port that states no hiss has its recordings as they were**, to the last bit, and the faster return of the factor belongs to cleaned pauses alone. The page in a browser is one. Any port whose converter can be heard states its figure and its factor and does nothing else.

*What comes of it.* Of the owner's sentence, given to the driver's own code once more, the words stand 34 decibels above the pause in the place of 14, and the whole is 4.6 decibels louder. The owner heard that beside a slower way with a transform of 128 samples and nine bands, which had 35: "A and B sounds the same to me". In the tests a voice of harmonics in a hiss of the measured kind stands 29 decibels or more above its pauses. What a board makes of it, and how much eight conversions give, is for the board to say (tracker `microbit_recording_unheard`).

*Where it runs* is the handler, before the codec: some 11,700 instructions for each run, by which the handler of a run is a quarter of a millisecond longer ("The denser codec, and how a program asks for it" has the whole).

## Recorded speech

### Where the bytes live

**A recording is a list of blocks in the heap of the process that made it**, behind the library's hidden type. The way of a sample is: the converter's run, by DMA; the driver's codec, which writes a block in the microphone's place; one copy of the block, whole, into the heap. Back it is one copy into the speaker's room, where the driver's codec makes levels of it at once, in the same room. So each block is copied once each way, and no sample is ever a value of the program.

**What keeps a collection from being heard** is the room, and what makes the collection short is the form:

- *The microphone's room is a quarter of a second*, and the converter and the codec fill it whatever the process does. The process takes blocks as they come, so the room is nearly empty when a collection begins, and a pause within what is free loses nothing. A longer one loses samples, which are counted.
- *The recording is some hundreds of objects and not thousands.* The bytes of a block are not looked at, and the cells of the list that holds them are short.
- *Old blocks seldom move.* The collector slides what lives downward and keeps the order (section 6), so a block moves only where something below it has died since.

That no sample is lost beside forced collections is measured and not derived ("Verification").

**One piece would be worse.** An array of the whole length has to be found before the first word is said, keeps its full size when the speaker stops early, and a shorter copy of it needs the room twice.

**The bytes in the microphone's own place** are the other way that was looked at: the project file states the seconds, the load reserves them, and the driver writes straight into them, with no copy and no heap. It lost because what was said is then no value. A program could not keep two sayings, put a tone in front of one, or give up the room when it is done, and `Sound.play` would need a second form for it.

### How long

The figures are for the one process that records, in a program that states no memory of it and has no other process but the LEDs', whose heap of 2,048 bytes its project file states as `examples/heart` does. A small program leaves about 54,000 bytes of that process's heap for speech, with the microphone's place and the speaker's beside it, and 52,000 beside the radio's place for voices, for which the table is. A second process that states no heap halves both. A block takes 20 bytes more in the heap than it has: 8 of its own, and 12 of the list that holds it. Computed, the last two rows for the blocks that are used, of 124 bytes and of 65, which take 68, and the others for blocks of 244 and 28 bytes more. The room that the second codec needs in the two drivers is not taken off: 530 bytes, whichever codec a program uses, which are 0.1 s of the one and 0.2 s of the other:

| Form | Bytes a second | How long | What it keeps of a voice |
|---|---|---|---|
| 8 bits at 8,000 | 8,000 | 5.8 s | A telephone's width: s and f are alike |
| 8 bits at 11,000, as MakeCode | 11,000 | 4.2 s | A little more |
| 8 bits at 16,000, as section 49 | 16,000 | 2.9 s | All that the loudspeaker can give, and more |
| 4 bits at 8,000 | 4,058 | 11.5 s | As the first, with a hiss behind loud words |
| 4 bits at 16,000 | 8,116 | 5.7 s | As the third, with that hiss |
| **4 bits at 8,000, in blocks of 30 ms** | 4,116 | **10.9 s** | As the first, with that hiss |
| **GSM 06.10 at 8,000, in blocks of 40 ms** | 1,625 | **23.6 s** | About as the one above; rougher where it is no voice |

**The rate is 8,000, half of every other sound's** (section 49). It is a telephone's, which carries speech, and it doubles the seconds: ten are twice what MakeCode gives. The rate is the codec's own figure and no word of a program. The ports keep to 16,000, so the driver goes between the two: on the way in it leaves out every second sample, and on the way out it puts one between each two, both through one short filter of 15 places, a half-band, which takes eight samples for each one that is made. That filter is there for the mirror. Each tone of a voice at 8,000 samples a second has an image as far below 8,000 Hz as the tone is above 0, and a loudspeaker that gives little below 1,000 Hz plays the image louder than the voice: with each sample sent twice, a sentence from this board was garbled to the ear, where the image of 2,000 Hz was 8 dB below the tone. The filter takes what is from 5,000 to 8,000 Hz down by 32 dB or more, which a level halfway between two does by 10; and on the way in it keeps the same hisses from coming back below 4,000. A tone between 4,000 and 5,000 Hz is weakened less, as a filter that divides there would be three times as long. A second rate beside it, for sound and not speech, would be a question in the program; it waits until somebody asks. How the form sounds from this loudspeaker, which its maker tunes to 2,700 Hz [A8], is for an ear.

**How a person is told how long.** Each codec states how long its block is and how many bytes it has. `smlm run` knows that, the codec that the microphone's line names, and the heap that a process was given on the board, so of a program that holds a microphone and a speaker it says, as it starts, about how many seconds that heap could hold if nothing else were in it. The build knows no board, and so no heap that a process does not state, and says nothing. That is an estimate. What a program has alive beside the recording is its own, an older recording above all, and no one can promise at the call that a length will fit: a recording grows block by block, and one that finds no room ends the process with the fault `HeapLimit`, as everything does that does.

### What a recording asks of a codec

A codec is a few functions behind the kinds `Samples.input` and `Samples.output`, in the driver, and nothing above them but the microphone's line knows its name: one that begins each way, one that makes a block of samples, one that makes samples of a block, and one that says of a block's bytes how many samples they are. What it must be:

- **It works by blocks.** A block is a fixed number of samples in at most a fixed number of bytes, and no longer than a few hundredths of a second, so that a button that is let go ends the recording soon.
- **Blocks follow each other, and a recording has a beginning.** It is played from its first block, in order. The codec may carry something from each block into the next. Its decoder then begins afresh where a recording begins and behind a gap, so that two recordings in a `Sound.row` do not run into each other.
- **The last block says how many of its samples count**, by its length or in itself, so that a recording is as long as it was asked for and no piece of silence or noise is put behind it.
- **Its state has a place**, the microphone's for the one way and the speaker's for the other, so a program that names neither pays nothing (section 13). What it needs to work in is counted with that: the seconds above shrink by it.
- **Its work for a block fits where it is done.** One that takes some tens of cycles a sample is done in the driver's own handler, and so is one that takes at most some 4 ms at a time, in pieces that the codec states. A longer one needs a stack and a turn of its own below the engine, which the firmware then pays for always, and the row that brings it says so.
- **A block fits one packet of the radio**, 124 bytes at the most ("Messages between boards"), and a decoder can begin afresh behind one that is missing.
- **Any bytes decode to samples.** A program can put any bytes into a block, so the decoder checks what it reads from them, ends, and stays within its memory for every input. It lands with a fuzz target.
- **Its license lets it into a firmware**, and its code fits beside what the firmware has left of its range (section 36, "Flash and installation").

**The first is IMA ADPCM, 4 bits a sample at 8,000 a second**, in the blocks of the WAV format's form 0x11 [A10], byte for byte. The owner, 1 January 2027: "i'd much prefer we add a standard codec people will use rather than our own invention". A recording is then something that others can read: a WAV file is a head, the blocks as they lie in the heap, and zeros behind the last one to its full size. libsndfile and ADPCM-XQ play such a file as it is. The player of macOS does not: of this form it takes only blocks of 256 bytes, or of a greater power of two, and a packet of this radio holds no such block. So a tool that writes a file for everybody writes the samples plain, or puts them into blocks of 256, which codes them once more. `spec/speech` has the form. What follows from it:

- *A block begins with its first sample and its step*, so each decodes by itself: behind one that was lost, at the start of a recording, and where two recordings meet, with no mark. Two blocks with different neighbors are the same sound.
- *A block is 124 bytes and 241 samples, 30 ms.* It could be a third longer and still fit a packet, which would give half a second more; but a block that is lost is a gap of its length, and a longer gap takes a sound out of a word where one of 30 ms leaves a part of it.
- *The last block tells its samples by its length*, which the form has in steps of eight samples. What is missing to the next step is the last sample said again, for less than a thousandth of a second.
- *Any bytes are samples.* A length that is no block's is none at all, and a step beyond the table is its last one.
- *A silence costs as much as a word.* A block that says only that it is quiet is not in the standard. If leaving out quiet blocks is worth its while, it is done beside the codec and not in it, as the radio leaves out what is lost.

**What was measured** is in `records:research/2027-01-01-speech-in-the-micro-bits-memory.md@f059ab3`: nine codecs and one of our own, for a Cortex-M4F, with sentences to hear. IMA ADPCM takes about 1 % of the processor and the least code of those that compress. Our own codec keeps about as much of a voice in 3 bits as this one in 4, and so gives a third more seconds. It lost because nobody else could read what it writes. SBC is for music, and for speech no better than this at the same size.

### The denser codec, and how a program asks for it

**GSM 06.10 is the second one**, the full rate of mobile phones [A16]. The owner, 1 January 2027, to "ADPCM and GSM in 0.1, then Opus": "I agree". It keeps nearly as much of a voice as IMA ADPCM in two fifths of the bytes, so about 23 seconds fit in the place of 11. It asks about an eighth of the processor while it records, by an estimate, where IMA ADPCM asks a hundredth, and a block of it is no use without the ones before. So IMA ADPCM is what a program gets that says nothing.

**A program says it once, in the microphone's line of its project file:**

```toml
microphone = { at = "MICROPHONE", codec = "gsm" }
```

`codec` is the one parameter of `Samples.input`, `"adpcm"` or `"gsm"`, and `"adpcm"` where a line states none. No word of a program's own text changes with it, and no other line: **a block says by its length which codec made it**. One of IMA ADPCM has a multiple of four bytes, and one of GSM 65, or 33 at the end of a recording or before a loss; `spec/speech` holds that no length is both's. So a loudspeaker plays either with no word of its own. A recording that was kept is played as it was made. A voice from another board is known by the packet that brings it, whatever the line of the board that hears it says. A third codec has to keep to that, or its blocks carry a mark.

**The seconds are the program's, as before**: `Microphone.record (microphone, 20000)`. What fits is said by `smlm run`, which reads the codec from the program's line.

**A block is two frames of 20 ms, 65 bytes, as the WAV form 0x31 has them** [A10], byte for byte. The values lie in the standard's own order of bits. A file is then a head and the blocks as they lie in the heap, which QuickTime, Safari and ffmpeg open, and Chrome and Firefox do not. A recording that ends in the first half of a block has that frame alone, in 33 bytes, and a file fills it with a quiet one. What is missing to the end of a frame is the last sample said again, for less than 20 ms. The other common form, each frame in 33 bytes of its own, would put three frames into a packet and give a tenth more seconds. It lost because little more than ffmpeg reads its files, so that each would have to be packed again, and because a packet that is lost would be 60 ms of a word.

**A frame is coded from the ones before it.** What follows:

- *The first frame of a recording* has none, and both ways begin from nothing, as the standard has it. It is coded from itself alone, a little less well.
- *A packet of the radio is one block*, two frames, since two blocks are 130 bytes and a packet has 124. Its first frame goes on from the last one of the packet before.
- *Behind a block that is missing* the decoder begins again from nothing. The 40 ms of the block are silence, and then the voice comes back: wrong for 20 ms at the median, for 90 at the most in nine of ten cases and for 180 in the worst, in which it can be a short rasp. To go on from what the decoder had is no better, 30 ms at the median. Both were measured with each block of the record's 14 sentences left out in turn, and nobody has listened.
- *Where two recordings meet* in a row it begins again too. The library puts a block of no bytes between them, and the driver begins anew behind a tone, a silence, bytes that are no block, a cut and the end of a holder (section 49). So no operation and no mark is added.
- *Where the program was late* and the speaker came to rest in the middle of a recording, no block is missing. What comes then is coded from what was played, so the decoder goes on, and the gap is all that is heard of it.

**The work is done by frames, and a frame's by parts.** The driver hands the codec 160 samples at a time, and a block is done with its second frame. Every frame that was coded is kept, since the ones behind it are coded from it. So where samples are lost in the middle of a block, it is kept with its first frame alone, in 33 bytes, and where the room is full a frame is lost before it is coded.

*Where it runs* is the handler of the converter, as the work of the other codec does: a turn of its own below the engine would wait for every program that computes, and one above it needs a stack that each firmware pays for. A frame is some 2.5 ms of work by an estimate, and in one piece that would keep a row of the LEDs lit for twice its 3 ms. So the codec states a frame's work in five parts, its filter and each of its quarters, and the driver does two of them behind each run of 8 ms, with which a frame is done before the next one is there. Two frames have room, one that is gathered and one at work. **The longest handler is 72,240 instructions, some 1.6 ms**, where it is 33,240 by IMA ADPCM, some 11,700 of each for the cleaning; the instructions are counted and the time is computed from them. A row that ends meanwhile is lit for as much longer, and whether a person sees that is for the board to say. The end of a recording is done at once, and so is what stands before a loss, behind which the converter begins anew: two frames at the most, 244,640 instructions or some 5.4 ms, once. The radio's handlers, which plan its next packet, the console's and the speaker's go before this one at any point. Only an edge at a contact waits for it, as a button's does, for 1.6 ms or at a recording's end for 5.4. It shares the rank of that handler, since one of its own below would let one more of them stand on the handlers' stack. Nothing in it is held under a lock.

*To play a block* is some 62,000 instructions, 1.4 ms, in the turn of the program that hands it over, and 76,600 for the one that begins a sound. That is more than the greatest price of an operation stands for (section 11), and it has that price: a program that plays recordings takes about three times as much of the processor for that as it is charged, some 4 % in all, and another process waits for that long (tracker `dense_block_over_its_price`).

**It costs a program that does not name it 530 bytes**, and the estimate before it was built was three times that. Its blocks are so small that the microphone's room has place for what its encoder keeps, and the speaker's places hold a recorded block as samples by the law of section 49, a byte each, as they hold every other sound. To say the codec in the speaker's line too would spare the 350 bytes of the decoder, and would be a second word for what each block says.

**It leaves out** the standard's homing, by which a network tests a phone, and it hides no lost frame.

**What may follow**, each behind the same seam:

| Codec | Its block | What it asks |
|---|---|---|
| Opus, after 0.1 | One packet of 20 ms or more, of any length | 23 KB of code and 8 KB of memory to record, most of it stack, so a turn of its own below the engine; a mark in its blocks. It is as clear as GSM in two thirds of the bytes, and it opens everywhere |
| LC3 | Three frames of 10 ms, 60 bytes at the least | 12 KB of code; its sound comes some milliseconds late, so a recording needs that much more put in before its last block. Nothing that people have opens a file of it |

Both were made small and measured in `records:research/2027-01-01-lc3-and-opus-made-small.md@d9b842f`, with GSM and six others.

**The same seam serves section 49.** A sound file could be put into the image in the codec's form, for twice the seconds or more in the same flash. That waits until flash is short.

### The speaker's side

`Samples.output` gets one operation more, a fill that takes one block of a recording. It waits in the same room, in the order of its sending, among the blocks of tones. `Sound.start` returns at once for what the room takes, which is eight blocks and not a length: each recording in a row ends with a block that is not full, so a row of many short ones is waited for sooner than section 49's quarter of a second says, and that section gets the exception. The PWM port of section 49 on this board is part of this work, as `SPEAKER`: the same entry name as a wave's, one pad and one holder (section 36). The library `sound` has three functions more, for other libraries: one makes a sound of recorded blocks, for `microphone` and `voice`; one gives the recorded blocks of a sound in their order, which `voice` sends; and one says how many samples a block is played as, by its length alone, with which `voice` holds a message to its bound and a missing block to the time that it had. A block may be short at any place, as where two recordings stand in a row, and between these stands one of no bytes, which `voice` sends as it is: without it the second of two recordings by GSM would begin wrong.

## Messages between boards

### What is sent

**A message is a Bluetooth advertisement, in the longer form that Bluetooth 5 added.** The board says on each of the three advertising channels, in a seventh of a thousandth of a second, where a longer packet is about to come, and then sends that packet, once, on another channel [R5, Vol 6, Part B, 2.3.4]. Whoever listens hears it. Nobody is paired, asked or answered. The owner, 1 January 2027: "I also think we should use BLE for messaging instead of non-standard radio".

**In it is one field of Bluetooth's own sort and no other**, data that belongs to a service [R6, Part A, 1.11], behind an identifier of 128 bits that is ours: 18 bytes. Then come eight bytes of ours and the content:

| | Bytes | |
|---|---|---|
| Form | 1 | A text, a number, a number with a name, or a block of a voice |
| Group | 1 | 0 to 255, from the project file |
| Number of the message | 4 | Drawn by chance for each message, and the same in each repeat |
| Which part, and of how many | 2 | For a voice. 0 of 1 for the others |
| Content | 0 to 124 | |

`spec/bluetooth` has the identifier, the forms with what the content of each is, and every number of this section. The identifier is drawn and no name derives it, and no program can advertise under it, as with those of a firmware's console (section 31). **It costs nothing and asks nobody.** A short identifier or a company's number would leave more room: the first is for members of the Bluetooth SIG against a payment, the second for members [A15] [R7].

**Why the longer form.** An advertisement of the older form has 31 bytes, of which the identifier leaves 13: behind our eight a text of five letters, and a voice would need some twenty-five packets for each block. With the longer one a text may have 124 bytes and a block of a voice is one packet. The pinned Zephyr sends up to 191 bytes so. More than that is a chain of packets, which it calls experimental [A11], and nothing here needs one.

**What the older form would have had** is more listeners: a Mac and a browser's page ("A phone"). Both forms side by side would be two messages for each, two lengths for a text, and a question that no beginner has.

### How it arrives

**A text is sent six times within a fifth of a second**, each time at another moment, drawn by chance. What is counted is the longer packet, since the text is in it: each of the six is a start of its own, because Zephyr lets several announcements point to one such packet [A11]. Nobody says that it heard one, so this is all that stands against a loss, and it is meant to be enough: where one packet in five is lost, and each by its own chance, one text in some sixteen thousand is. Ten boards that send at once do not fall together six times.

**A repeat is known by its number.** The driver keeps the numbers of the last sixteen messages that it handed on, and drops what has one of them. A message that found no room is not among them, so a later repeat of it is still heard. A number is forgotten behind sixteen others, and a text that comes again after that is a new one.

**A group is a number in the message**, and a board drops what is of another group before it takes any room. It is a house number and no lock.

**To listen is to have the receiver on all the time.** It stays on one advertising channel for some tenths of a second and then takes the next, and since each message is announced on all three, any one will do. It gives way to whatever else the radio has to do, and is on again behind it: a message of the board's own, its advertisement for a phone, a connection. So the time in which the receiver only waits is reserved for nobody. If it were kept for the receiver, a board that listens could send nothing. A longer packet that was announced is the exception: the radio keeps the time of that one. What a board misses is what is said while it sends itself, some thousandths of a second for each packet and with it the packet that was just coming in, and an instant at each change of the channel. A board on two batteries is emptied by this within days, and a program that names no radio pays nothing.

### The entry and the library

**The entry is `RADIO`**, on a unit beside the one that is `BLUETOOTH` (section 31), with one parameter:

```toml
radio = { at = "RADIO", group = 7 }
```

`radio = "RADIO"` is group 0. There is no channel to choose, since Bluetooth has its own, and no power: the boards send at 0 dBm and 1 Mbit a second, which every Bluetooth of this form hears and which reaches farthest without a slower one.

Its kind is `Packet.messages`, with a fill that sends and a take. Its place has room for eight messages in and two out. Its one end is `drain`, by section 13's rule: what was accepted is still sent, or given up where the radio refuses it for a second, so the end comes. What came and was not taken is dropped, with the numbers that were heard. The next holder finds an empty room, and its messages go out behind those of the last one. A message comes at the moment in which Zephyr tells the driver of it, so one that was on its way through Zephyr at an end is the next holder's first, and not the last one's.

**Listening is the unit's, and not the holder's.** The receiver is on while anybody holds messages or voices. So a program's process for texts that ends takes nothing from its process for voices, and its reset touches its own room and numbers alone.

**The sender takes one message at a time, whole.** Texts and voices have one sender between them, and where both wait they take turns. A text waits behind a voice that was begun for as long as this takes, which is under three seconds for one of four and five at the most, and a voice behind one text, a fifth of a second. Mixed, a voice would have gaps that its listeners take for its end. A voice is over for the sender when a block of another one comes, when none has come for a twentieth of a second, or behind 510 blocks, which is the longest message twice: so a program that ends in the middle of one holds up no text, nor does one that gives all its blocks one number, and nobody has to say that a voice is at its end. What the sender does for a voice under one address it does anew, with another, where a turn or the radio's host begins again.

**The library is `radio`:**

| Function | What it promises |
|---|---|
| `Radio.send : radio * string -> unit` | Sends a text: its first 124 bytes, which end with a whole character |
| `Radio.sendNumber : radio * int -> unit` | Sends a number |
| `Radio.sendNamed : radio * string * int -> unit` | A number with a name of up to 32 bytes |
| `Radio.heard : radio -> message option` | The oldest message that came and was not taken, or `NONE`. It never waits |

```sml
datatype message = Text of string | Number of int | Named of string * int
```

A send returns once the radio has accepted the message, which goes out behind those before it, a fifth of a second for each text. It waits only where two are on their way. What has our identifier and is none of these forms, or has not as many bytes as its form has, the driver drops before it takes any room. A text or a name that is not UTF-8 is dropped by the library and takes one turn of `heard`.

**A message from the radio is taken and not received.** `Process.receive` gives what another process of the program sent, whole and in order. The air promises neither, so its function has another name. A process that waits for several things waits for the radio as it does for every device, by its watch:

```sml
datatype event = Heard | Tick

fun serve (radio, self) =
  ( case Process.receive self of
      Heard => answer (radio, Radio.heard radio)     (* one message, or NONE *)
    | Tick => report radio
  ; serve (radio, self) )
```

behind `Process.watch (radio, self, Heard)`. It takes one message for each `Heard`, since what is left owes another (section 13, "A watch"). A loop that took all there is would not end while somebody floods it, and `Tick` would wait.

### Which boards

| Board | Its Bluetooth | Messages |
|---|---|---|
| micro:bit V2, nRF52840 Dongle, nRF54L15-PDK | Zephyr's own controller, which has both directions of the longer form for all three chips [A11] | In 0.1, by one driver. The three understand each other |
| T-Deck | Espressif's controller, a library without source (section 33, "The radio's controller"), which has both directions of the longer form as well | By the same driver, beside 0.1's boards. It understands the three and they it |
| Pico W, Pico 2 W | Another chip and another stack (section 35) | Later |
| micro:bit V1, and a V2 with MakeCode or MicroPython | The makers' own radio, which is no Bluetooth | **No.** Neither hears ours, nor we them ("Later: the makers' own radio") |

### A phone

The gain of a standard is that other things speak it. What was read of each [A12] [A13] [A14]:

| | Hears a message | Sends one |
|---|---|---|
| An app on Android | Yes, where the phone's chip has the longer form: the app has to ask for it | Yes, on the same condition |
| An app on an iPhone | Where the phone has the feature, which iOS lets an app ask for | No: an app there advertises a name and identifiers, and no data |
| A page in Chrome | Not without a switch for experiments | No |
| A page in Safari | No | No |
| A Mac | Not promised: Apple's interface states the feature as unavailable there | No |

So no page and no ready app takes part by listening. **A phone takes part through a board**, by what section 31 has already: the program states a characteristic that a phone may write, and sends on with `Radio.send` what it finds there, where that is text. A phone with one of the free apps, or a page with Web Bluetooth in Chrome, then writes up to 20 bytes to one micro:bit and the whole class hears them. Of writes that come faster than the program looks, the last one is sent. The board serves the phone and the messages with one radio at once. An app or a page of ours, with voice in it, follows 0.1: it needs longer values or a stream, which section 31 leaves out (tracker `messages_with_a_phone`).

### A flood

A receiver of Bluetooth hears everything near it that looks like an advertisement, of phones, earphones and lamps, and Zephyr's controller and host work on it in threads and handlers that stand above the engine. Our driver sees only what comes out whole. What is damaged, cut short or spread over several packets costs work too and is told to nobody [A11].

- **Listening takes at most a quarter of the processor, for anything that can be in the air.** That is the promise. It counts all the work that listening causes, what is thrown away and what still waits among it. So it cannot rest on a count of the reports that reach the driver: damaged packets reach nobody and cost as much. It rests on time.
- **The firmware knows how long the engine was kept from its work.** Zephyr tells it of each beginning and end of an interrupt and of each change of thread, and what runs in an interrupt or in a thread above the engine's is time kept. That time is a debt, which the time that passes pays off by a fifth of itself. A fifth and not the quarter, since what the processor spends on an interrupt or a change of thread before and behind Zephyr's word of it is in no sum: with a quarter paid off the engine lost up to 27.8 % of a second. The fifth has room for a quarter as much again as is counted, and the most that was seen is an eighth. When the debt has grown by a thousandth of a second the receiver is turned off, and on again once all is paid. To turn it on keeps the engine too, and is owed, but the growth counts from behind it: else a start that costs more than the thousandth would be the end of listening for good. So over any stretch of time no more is counted than its fifth, that thousandth, and what it takes to turn the receiver on and off once. The sum has no name for what kept the engine: a phone's questions, the board's own sending and a driver's interrupts are in it, and it is listening that gives way to them all.
- **A board without a flood owes nothing nearly always.** With some 65 advertisements a second around it, listening keeps 1.5 to 3 % (records, 2 January 2027), and a debt of a message's start is paid within some hundredths of a second.
- **A row of the LEDs loses more than a millisecond when something is sent.** To listen alone keeps some 0.4 thousandths in one piece. A start is two orders to Zephyr's controller and an event at its end. The driver keeps the orders of a message apart, and behind those that turn the receiver on or off: the address and the data go some thousandths of a second ahead of the first start, so that a start is one order, and no row of three thousandths has two of a message. To turn the receiver on is three in a row. A voice has no time for that, and its rows are longer. The longest row was 1.54 thousandths beside sending on a micro:bit. In a flood a row can lose the debt and the time in which the receiver is turned off or on, and the longest was 2.98, where the plan asks for no more than four. The radio's own start took 4.18 of one row, once.
- **A flood was measured on a micro:bit V2**, with a debt paid off by a quarter: six sorts of packets from a Dongle, each without a pause on one of the three channels (`records:measurements/2027-01-02-a-flood-of-packets-on-a-micro-bit.md@82d5b12` and the logs beside it). In 48 thousandths the engine lost at most 16.2, and damaged packets took some 5 % and never stopped the receiver. With a fifth the same run lost at most 22.1 % of a second and 12.4 thousandths in 48, and no row lasted over 2.8 (the same record at 5a76dbc) (tracker `bluetooth_report_cost`). One Dongle is not the worst that there can be.
- **A receiver that was stopped begins again on the first of the three channels**, as Zephyr's controller has it at every start [H53, `subsys/bluetooth/controller/ll_sw/ull_scan.c` line 405], and is there for a fifth of a second. Stopped some twenty times a second, it does not come to the other two. The Dongle was on the first, so this is likely why packets of 31 bytes took 27.5 % with the bound and 13.1 without, and came to twice as many. A bounded receiver then hears nothing of what others say on the other two, where one without a bound would. A shorter turn of each channel could change that (tracker `bluetooth_report_cost`).
- **A receiver that is off for a part of the time loses packets,** which the repeats are for.
- **A message of another group, a text that is a repeat, or one that finds no room** is dropped at once. It takes no room and wakes no process.
- **A program takes one message at a time**, in its own share of the turns, and signals merge into one message of the watch (section 13).

A flood does drown what others say, and somebody who jams the channels silences it. No design on this radio changes that.

### Beside a phone that is connected

Messages take nothing of section 31's from a program: it may state services and an advertisement and name `RADIO` too. The controller has one radio and puts the things in turn. What a connection or the board's own advertisement takes from listening is a packet here and there, which the repeats are for.

**No message needs a connection, so a program that states no service takes none, and nobody can hold it up by one.** A program that does state services lets a stranger in, and then:

- *A phone that takes nothing of what it is told* holds up nothing of the messages. The driver's thread has the telling of a phone as one of the things it looks at and never stands still for it, and goes on with messages and with listening in between.
- *A phone that asks and does not take the answer* can hold Zephyr's own thread for up to 30 seconds at a time, by which reports and the end of each sending come too (section 31, "What Zephyr reads by itself"). Nothing is heard then, and a voice on its way breaks off. It can do so again.
- *One that asks for a link that Bluetooth does not allow* has the radio start anew (section 31), and again each time.

So where messages matter more than a phone, the program states no service. A sending that finds the radio refused for a second is given up, and the next one is tried.

### How it is proven with one micro:bit

On the desk are one micro:bit, one Dongle, the nRF54L15-PDK and a Mac.

- **The Dongle is the other board.** Its test firmware uses the same driver: it answers what it hears and says it over USB. It also plays the stranger, with packets of committed bytes.
- **The nRF54L15-PDK is a third one**, with another chip: three in one group, and then one of them in another.
- **A Mac** is no listener to these messages. With `blew` it finds a board whose program states a service too, connects and writes a characteristic while messages run, which is the proof of "Beside a phone that is connected".
- **On a host,** the committed bytes through the library both ways, over a scripted air that loses, repeats, doubles and floods.

What stays unproven: two micro:bits that send to each other, a class of ten, and distance.

### Later: the makers' own radio

**It is not in 0.1, and a beginner loses something by that.** A micro:bit with MakeCode or MicroPython sends and hears a form of its own, which is the chip's plain packet and no Bluetooth. A board with SML/M and one with MakeCode cannot talk to each other, and a class that has both has two groups that do not meet. The page says so beside the first program.

It comes after 0.1 as a second entry, if somebody wants it, and the reasons are three. It is no standard, which is the owner's word for what messages should be. It cannot be in one firmware with Bluetooth: Zephyr's controller holds the chip's radio and its interrupt for good [A9], and the makers' own radio refuses to send while theirs runs [A2]. And it would thus put two firmware files beside each other and ask a person to choose between them before the first program. What was designed and begun of it is named in the tracker (`makers_radio_later`): who of the three understands whom, and a driver that was never compiled.

## Voice messages

Hold A and speak. Let go, and it is sent. Every other board of the group that is not itself recording, sending or playing says it. B says the last one that came again, and again for as long as it is held; before any came it is a short tone. Who holds A for longer sends four seconds at a time, with a gap of three while they go out.

**The program is `examples/voice_messages`**, the same on each board. It is one process that does one thing at a time, so what the board is busy with is one picture on its LEDs: an ear while it records, waves while it sends, a mouth while it says something, and nothing while it waits for a button or a voice. That a message is on its way to the board is not shown, since `Voice.heard` has no word for it before it is there.

**What it asks of the parts is that a recording is a value.** What was recorded, what came and what is kept for B are each a `Sound.sound`, and no step copies more than it has to: a block goes from the microphone's place to the heap, from there to the radio's, once for each time that it is sent; on the other board from the radio's place to the heap, and from there to the speaker's. It is never joined to its neighbors or taken apart.

**The library is `voice`**, with two functions:

| Function | What it promises |
|---|---|
| `Voice.send : radio * sound -> unit` | Sends the recordings of a sound, block by block, twice over, and returns when the radio has accepted the last: behind about two thirds of the time that was spoken. A tone in it is not sent, since it is no recording, and nothing behind its first 255 blocks, which are 7.7 seconds. It waits first for a text that is being sent |
| `Voice.heard : radio * int -> sound option` | `NONE` at once where no message is there. Where one is, it stays until the message is whole or has ended, for no longer than so many thousandths of a second, and answers it, or `NONE` if too much of it was lost |

### On the air

**One block is one advertisement** of "Messages between boards", with the same identifier and the same eight bytes in front. A voice has a kind of its own, `Packet.voice`, at the same entry `RADIO`, so a program that hears texts has no room for voices and is not woken by them. A program may have both: two lines of its project file, `radio = "RADIO"` and `voice = "RADIO"`, and two fields, of which one is a `Radio.radio` and the other a `Voice.radio`. The driver tells them apart by the form.

**Four seconds are 133 blocks, and one goes out every hundredth of a second.** Each is 0.4 ms on the advertising channels and 1.3 ms on another, which is a sixth of the air for as long as it lasts. The moment of each is drawn within the first half of its hundredth, so that two boards that began together do not fall together in every block, and two blocks are never asked for closer than the 6 ms that a full packet was measured to need. All blocks of a message go out under one address, drawn for it. All of them are out in 1.3 seconds, and then all of them once more, in 2.7. The room of eight gives the other board 80 ms to take its turns.

**The second time is what makes it understood.** One packet has one chance, and a room with Wi-Fi and phones takes some. Computed for a loss that is spread by chance, which a real one is not:

| Lost of the packets | Silent blocks of 133 if sent once | If sent twice | Heard on the average, behind the release of A |
|---|---|---|---|
| 1 % | 1 | none | 1.9 s |
| 5 % | 7 | none, or one | 2.6 s |
| 10 % | 13 | 1 | 2.9 s |
| 20 % | 26 | 5 | 3.0 s |

Where nothing is lost it is 1.3 s. The times are those of a sender with nothing else to send. Full packets went out one each 6 ms between two boards a meter apart that both listened, and 2 to 3 of a hundred were lost (`records:measurements/2027-01-02-messages-between-a-micro-bit-and-a-dongle.md@c195db0`), so the pace can be kept; whether a program that fills the sender keeps it is for the boards to say. Two boards that sent at once heard almost nothing of each other. The listener begins to play once it has every block, or once nothing more comes. So **"let go, and some two to three seconds later the others say it"** is how it feels, for one listener and for nine: all of them hear it at the same moment. What is lost on a desk, across a room and in a class is the first thing that the boards are asked (tracker `voice_messages_unheard`).

**The rules of the receiver, and they are all:**

- *A message begins with any of its blocks.* A board that was busy for the first half hears the second time whole. That it begins with the first block is not needed: each block says which it is.
- *A block is kept once, and only in its place*: one of the places that begin within the length that the program allows, at 30 ms for each, which no codec's full block is shorter than. It may be short at any place, and counts for the samples that it has (`Sound.samplesOf`).
- *No rule asks which codec made a block.* One of either kind is played by its length, as in any sound, and a gap is as long as the longest block that came. What is no block of either has no samples and is not heard. So a third codec changes nothing here.
- *While a message comes, another one's blocks are dropped*, by its number. So two who speak at once do not mix; one of them is not heard. How many blocks it has is what its first one said, and a block that says another count is dropped.
- *It ends* when every block of it is there, or after three tenths of a second without any of it, for which one that is there already counts as well, or once it has lasted as long on the way as it may sound, and never later.
- *Its number is then told to the driver*, which drops what still comes of it, and of the fifteen before it.
- *A message that lacks more than a quarter is none*: of the blocks that it says it has, or of those that the program allows if these are fewer.

- *It is no longer than the program allows*, in samples and with its silences, and what is above that is cut off its end. So what is kept for B is no longer either.

**A block that is missing is a gap of silence of 30 ms**, so the voice keeps its pace. Of GSM's it is 40 ms, behind which the voice is wrong for some hundredths of a second ("The denser codec, and how a program asks for it").

**A row of two recordings is sent as it is**, with the block of no bytes between them, so the denser codec begins anew on the other board where it does here.

**By the denser codec** four seconds are 100 blocks of 65 bytes, all of them out in one second and twice over in two, and they take 8,800 bytes of heap on each board in the place of 19,200. The 255 blocks that a message can have are 10.2 seconds, and two messages of that length fit beside each other.

**What a stranger can make a board do** is bounded by the one number in the program. Its length in places is the most that is kept, 134 for four seconds, whatever a packet says of its number, its count or its size: a place has one block or silence. That is the heap of a recording of that length, and it is played for no longer than that. The first block that no longer fits is left out with all behind it: a part of a block would be one more rule of each codec, for a hundredth of a second. A count in a packet only says when to stop sooner. Any bytes are samples to the decoder, and no louder than the port lets the loudspeaker be.

One call is held up for that length at the most. The program is not freed by that from a stranger who begins message after message: between two calls it looks at its buttons once, so a button that is held is seen within four seconds, or eight behind a message that it plays, and a short tap is missed. In the use that it is made for it is three seconds and the length of what is said. These are the sender's and the player's own times, and the turns of other processes come on top. A program that must do more than that puts the radio into a process of its own. Who copies the number of a message that is on its way can put sounds of their own into it, in the place of any block that has not come yet. Nobody can be kept from saying something rude to every board of a group: a voice has no sender's name here, as a text has none, and everybody in range can listen to it, record it and say it again later. The program plays what comes with no question, so a stranger can keep its loudspeaker busy; the page says this before the first voice is sent.

**The memory** holds two messages of four seconds beside the program, the one for B and the new one: 2 times 19,200 bytes of the 52,000 that there are for speech ("How long"). While a message comes it asks for an eighth more, since its blocks stand in their places and then in a list: counted on a host, a program that hears one of four seconds needs a heap of 22,600 bytes, and one that keeps the last and hears the next 42,800. So two of 4.8 seconds fit, with nothing beside them. One of the 255 blocks that a message can have, 7.7 seconds, asks for 43,000, so a program that keeps none can hear the longest there is, and one that records for the eleven seconds that fit can send only the first 7.7 of them. To send a recording copies nothing in the heap.

### Why no connection

A connection is Bluetooth's way for two: each packet is acknowledged and can be secret. It was weighed for the voice, and so was the periodic advertisement, which a listener follows by the clock. The memory is of small firmwares for this board, each with the same settings but for the one thing, over one that only advertises and serves a phone (tracker `messages_memory_by_way`). The times are computed, none was measured:

| | RAM | Flash | Four seconds of voice, 16.5 KB | In a class of ten |
|---|---|---|---|---|
| **Advertisements, twice over** | 8.2 KB | 28 KB | 2.7 s, 1.3 where nothing is lost | All nine at once |
| Periodic advertisements, beside the others | 9.7 KB | 43 KB | The same, behind the time to find the sender's clock | All nine at once. Zephyr does not tell when one was sent, so a block is skipped or doubled unseen |
| A connection with characteristics (GATT), two at a time | 8.5 KB | 23 KB | About a second: to find, connect and ask for the table is more of it than the 0.3 s of sending | One after the other: nine seconds, each at another moment |
| A connection with a channel (L2CAP), two at a time | 16.1 KB, the code for pairing among it, without which Zephyr does not build it | 60 KB | Somewhat less | The same |

**The connection is the second choice, and the better one for two people with a secret.** It lost on what a program then has to say: to whom, whether they are there, what to do when one leaves in the middle, and who of ten connects to whom. Each of these is a line of the program or a rule that a beginner meets. Somebody who connects and then does nothing also holds one of two places. It saves no memory.

### How it is heard with one board

The Dongle is a **parrot**: its test firmware takes a voice message into its own memory and sends it back a second after the other board is done with sending. A voice can be whole there when its second round has just begun, and who still sends hears nothing. So one person with one micro:bit speaks to it and hears the answer: through the microphone and the loudspeaker once, and the radio both ways. It leaves out blocks in one of three ways: every tenth in the first round, which the second makes good; every tenth in both, thirteen short silences in four seconds; and ten in a row in both, a hole of 0.3 seconds, of a voice that has at least forty. In a fourth way it is a stranger first, with packets that a program can send and no `Voice.send` does, among them five seconds of a message that never becomes whole, and then says the voice itself, with one packet in it that has its number and another count. Its white button goes from way to way for a person who listens, and a number from another board names one, so that a program can go through them all and count what comes back with nobody there. The pace stays the driver's. That two micro:bits do it stays untried until there are two.

### Later: to send while speaking

A voice needs 33 packets a second, a third of what is sent here, so a board could send each block as it is made, and the other could play it a quarter of a second behind. The length would have no bound and no memory, and B would have nothing to say again. What is new is a function that listens, sends and watches the button in one, and one that plays what is still coming, and what a pause in the air then sounds like. It is worth having, as a walkie-talkie, and it is another program. It waits until this one was heard.

### Later: a group with a key

A word that a group shares could lock others out of it. Bluetooth has a field for that, encrypted advertising data, for which the pinned Zephyr has the functions [A11]: a key of 16 bytes with 8 more that go with it, and eleven bytes more in each packet, for which there is room. The project file would gain a line and no program would change. It is left out of 0.1, for what it would and would not give: nobody without the word could hear or say anything; an old message could still be sent again by anybody, unless each board keeps a memory of what it heard; everybody who has the program's file has the word; and two boards with different words are silent, with nothing that says why, which is the worst thing for a first hour. For children's voices in a school it is worth having, and it is the first thing behind 0.1 (tracker `group_with_a_key`).

## Touch

**The logo and the three rings each have a resistor of 10 megohms to the supply** [H80]. Pulled low and let go, such a pad comes up within a fraction of a millisecond, and with a finger on it later, since a finger adds to what has to be filled. The makers measure that time [A4], and so does this.

**The entries are `LOGO`, `TOUCH0`, `TOUCH1` and `TOUCH2`, of the kind `Touch.pad`**, which has one operation: `Touch.down` answers whether a finger is there. Its watch tells of a change. It is no `Pin.input`: an input reads a level, drives nothing and interrupts once for each read (section 13), and this pad is pulled low by the board again and again, and what it answers is a judgment. A program loses nothing by that, since `Button.step` and `Button.pressed` take a yes or a no from whoever gives it.

`TOUCH0` and `P0` are two names of one pad, so a program has one of them, and a wave, a voltage and a serial line on a ring exclude its touch in the same way. A ring that is felt is for a finger, a wire or a fruit, and not for a part that drives it: the board pulls against such a part for two thousandths of a second at each look. At a holder's end the looks stop and the pad is let go.

- **The pads have their turns**, four in a round of 9 ms, one for each, also where fewer are felt. A pad is held low for the turn before its own, in which a finger on it is emptied too, and let go at the start of its own. So one pad at a time is timed. A pad that nobody asks for has no turn, and a program that names none pays nothing.
- **The chip times a look by itself**: a wire inside it stops a counter as the pad comes up, and a handler reads the counter when the turn is over. No timer is free for that, and none is needed. The slow clock has a third counter beside the kernel's and the radio's, with steps of 31 µs, and it goes on while the processor sleeps, as the processor's own count of cycles does not [H87, 4.1 and 6.20]. The makers take an untouched logo to be up within 219 µs, by a figure that is the same for every board [A4], so a pad's own time is some steps, and a finger has to add five at the least, or half of it and two where that is more.
- **An interrupt as the pad comes up would not do.** A handler of the radio's may hold it up for a thousandth of a second, which looks like a finger. Of three looks the shortest is then right only while such handlers are rare: in a flood that takes a quarter of the processor, three in a row are late once in some seconds.
- **The shortest of three looks is believed all the same**, against the hum of the supply, which a person brings to the pad: it can hold one down for a look, or lift one. So a finger is there once three looks in a row say so, and gone once three in a row say that. By that count a touch is known within 30 ms, which the board has to show. A handler that is late adds its lateness, and a look that the hum spoils a round.
- **What begins a touch is two steps more than what ends one.** Two looks at a steady pad differ by a step, so with one limit for both, a finger whose time lies at it would come and go by turns. As a touch ends, the pad's own time is no shorter than the looks that ended it, so a finger that stayed until it was taken for the pad is told once.
- **A pad that is not up by the end of its turn counts as touched** where it had a finger's time, and as unknown if it never was up: `down` answers `false` of it. In a turn that late handlers cut short it may have had less, and then it is not looked at: nothing is learned and nothing told. A person who holds `GND` and touches a ring keeps it low for as long as that.
- **The next pad waits a turn longer where the last one came up as its turn ended**, since the wire's stop takes effect up to a step and a half later, and would undo the start of the next one's time. That adds a turn to the round.
- **The pad's own time is learned and never asked for.** It is the shortest that three looks in a row did not pass, and grows by a step where the looks of 37 seconds were longer, as in air that grows damp, or behind a banana that was clipped on. A look that was not counts against 64 of them and no more, so that one which the hum lifts now and then does not keep the time too short for good. So a finger that is there at the start is seen once it has left and come again, and one that stays is taken for a part of the pad in the end, behind two minutes to half an hour, by how much it adds. A pad whose own time is above 1.5 ms feels nothing.

How much longer a finger makes it, through a banana plug or an orange too, and what the supply's hum does on a cable, is for the board to say (tracker `microbit_touch_unfelt`).

## The compass

The chip that senses motion senses the magnetic field too, at the address 0x1E of the bus `INTERNAL`, which the table admits [H85]. So this is a library with no C and no entry, **`compass`**. It is for the LSM303AGR, as `lsm303agr` is: a board with the other sensor that the makers may fit has no heading, and the log's line says so (section 36).

| Function | What it promises |
|---|---|
| `Compass.start : I2c.device * I2c.device -> compass` | Takes the sensor of motion and the one of the field |
| `Compass.heading : compass -> int option` | Where the top edge of the board points, in degrees from the magnetic north and to the right, 0 to 359. `NONE` while the board was not turned enough, while its top edge points so steeply up or down that it points nowhere on a map, while it is shaken, while a strong magnet is near, or while a sensor does not answer, which a line of the log says once |

**The board's own metal and magnets are a field of their own, often larger than the earth's.** It turns with the board, and the earth's does not. The earth's is as strong in one position of the board as in another, so any two readings are equally far from the board's own field: it lies on the plane that stands in the middle between them. Each reading that is a fifth of a gauss or more away from the last one that was used moves the library's guess to their plane, the shortest way. It answers once the last eight moves were small, and the readings since the last large one have spread, along each axis, over five quarters of the strength that the guess leaves the earth's field, of the twice that a whole turn gives. A large move says that the guess was wrong, or that a magnet came or went, so all that was spread before it counts no more: else a board that a magnet had passed would be trusted after some turns on a table, which do not tell of its third axis.

Every later turn improves it, and what is old is forgotten: a magnet that was near costs the person some turns, and the program no new start. While a strong magnet is near, the field that is left is too strong for the spread, so the answer is `NONE`. A weak one, below a fifth of a gauss, is not told from a turn: it bends the needle, as it does any compass's. In a computed model of a board turned over in the hand the first answer came after 5 to 20 seconds and was 3 degrees off in the middle and 10 in every tenth, and later ones 2 and 6. The makers have a game for learning, which begins at the first question and holds the program until it is won [A2]. Here it is an answer, and the program says what it likes meanwhile. A program that never had its board turned hears `NONE` for good.

The heading is that of the board as it is held, flat or not, by the direction down that the other sensor gives. Which way each axis counts is in section 36: the part's three are left-handed, and a formula that took them for the other kind would give a needle that is mirrored and right only in the north and the south. All of it is whole numbers: the one angle that is asked for is a curve of two products, which is less than a third of a degree beside the angle, where the sensors themselves are some degrees off. Values are kept for the next start by section 42's store in a later step: what is learned depends on what stands beside the board.

## The brightness of the room

**An LED that is not driven is a poor light cell.** The makers charge the LEDs of a row backwards, let go of the row, and measure how soon light has emptied it, for 11 ms in each picture [A2]. It takes the row's pad and all columns, in the dark. Ours has 16.6 ms, a picture is put off by little more, and nothing is put off until somebody asks.

**How long it waits follows from a room.** In a room in the morning, by daylight, the row of one board was up after 9.8 ms, and steadily so. With less time than that the room is as dark as a hand over the LEDs, and the makers' 11 ms leave it little. With 16.6 ms its number is 105 of 255, and where the time follows the light, a room with 0.6 of it is the darkest that is told from none. The time is two half-waves of a supply of 60 Hz. So near the darkest it is the same which part of its wave a lamp is in as the measurement begins. At 50 Hz it is one half-wave and two thirds of the next, and near the darkest a lamp's number may be 0 at one measurement and a little more at the next. A row that is up sooner has had less than two half-waves at either supply, and by how much its number moves under a lamp that follows the supply only the board tells.

**Only the process that lights the rows can do it**, since it holds these pins. `ROW1` is an entry of a second kind too, `Light.row`: an output as before, whose row can be asked how soon it empties. The kind reaches that one pad. The columns stay that process's own outputs, and it is the one that sets them before it asks. `Grid.scanWithLight` takes its first row as a `Light.row`, and is `Grid.scan` in everything else.

`Grid.light (screen, self)` asks that process and waits for its answer, by a reply target of section 12, so its caller has a mailbox of numbers. The process measures between two rounds of the rows and answers a number from 0, dark, to 255. A round is then 17 ms later, once for all who asked meanwhile. A process that runs `Grid.scan` cannot measure, and the answer is `NONE`, as it is where that process has ended or does not answer within a quarter of a second. Every other message that the caller's mailbox has or gets before the answer is lost, so the mailbox is best one for answers alone.

**What the eye gets.** Each row is lit for 3 ms of 15, so it is dark for 12. Around a measurement it is once dark for 29 ms, and a program that asks without a pause has 31 rounds in a second in the place of 66, which few eyes take for steady. The makers' own has 40 as soon as light was asked for once [A2]. Whether a single late round each second is seen, as a wink of a full picture, only the board tells.

**No late handler makes darkness of light.** The chip notes the moment at which the row is up (section 36), so an interrupt of the radio changes nothing in the number. What it can do is to make the process late, and then the round is later by that and the number is still right. The counter runs before the row is let go of: a row in the sun is up within one step of it, and an edge that met the start could be lost. Left over is what the air does to a bare row: the hum of a supply nearby, and a radio's wave, move a number by some steps. Dark for light comes of three things alone, and the page names them: a column that was not set high, something that shades the board, and a room that is darker than the 16.6 ms tell.

**A finger is felt some rounds later.** The logo and the rings have the same counter. A measurement takes it from the pad that is looked at and keeps it for 16.6 ms, in which each pad would have had its turn once or twice. So a finger that comes meanwhile is told up to two rounds of the pads later, 18.4 ms and at times a turn of 2.3 more, and one that came just before it, in the dark, up to three rounds, than section "Touch" says.

The number has no unit, and which one is a room in the evening has to be tried. It is the least certain and the least asked for of the six, so it is the last, and the one to leave out if something has to be.

## What goes with what

| Together | |
|---|---|
| The microphone and the LEDs, the speaker, messages, a phone, touch | Yes. Each has a block of its own, or a turn of the radio's. A recording of what the speaker plays is a recording of that |
| The microphone and a voltage on a contact | No, for now: one converter. Refused at the load, with both names |
| The speaker for sounds and a wave on `P2`, or the speaker for tones | No: one unit of the chip (section 36). Refused at the load, with both names |
| `RADIO` and `BLUETOOTH` | Yes: one radio, whose controller puts them in turn |
| Texts and voice messages in one program | Yes: two lines and two fields |
| A touch on a ring and anything else on it: a level, a wave, a voltage, a serial line, a part's select, pulses | No: one pad. Refused at the load, with both names |
| A touch on one ring and anything on the other two, or on `P2` and the speaker | Yes: a look takes nothing of the converter's, of the recorder's or of the units of waves |
| The logo and the rings | Yes, all four: each has its turn |
| Light and the LEDs | Only so: it is the LEDs' process that measures |
| Light and a touch | Yes: one counter, which light takes first. A finger is told up to three rounds of the pads later for each measurement |
| Light and the microphone, or a voltage on a contact | Yes: it takes nothing of the converter |

None of the six takes a timer of the chip, of which the console, the serial line and the radio's controller have all five (section 36).

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A later holder gets no sample, loudness or block from before its start | Each is the place's, and the reset empties them before the device answers again | A run that ends behind the reset | The scripted port: an end while a run is written, while a block is encoded and inside a take |
| The microphone has no supply without its light | The board's wiring | An entry for the pad 0.20 | A check of the table: no entry names the pad |
| At the end of a holder the microphone rests | The kind's one end is `drop` | A port that stops the converter and leaves the supply | The kind's conformance cases, a fault in the middle of a recording among them |
| Every sample between two moments is in a block or in one loss | One writer, one reader, a run encoded once | A room that wraps | The scripted port, late at each point, against a plain count |
| No more of a packet is kept or read than its kind has: 124 bytes behind our eight | The length of the field is judged once, before anything is copied | A length taken from the packet's own words | A scripted air with every length, and every first byte |
| One holder's end takes nothing from another | Listening is on while anybody holds a kind of it; rooms and numbers are each device's | A holder's end that stops the receiver | A process for texts that faults while another hears a voice |
| A full room loses a message and forgets nothing | What finds no room is not noted as heard, so its repeat comes in; a reset empties room and memory together | A number that is noted before the room is asked | A burst of ten messages with six repeats each, a program that is late, and a holder's end with a full room, behind which the next one hears |
| A message from the air takes no more heap and no more time than the program's own bound, and without one a call ends at once | A place within the bound is kept once; the time from the first is looked at with each block; the sound is cut in samples | A list as long as a packet's count; a bound in samples alone, which short blocks never reach, or in blocks alone, of which 133 full ones are longer than four seconds; a wait that each block begins anew | A parrot in software: every count and number, short blocks, a slow sender, a fast one of ever new messages, two at once, blocks doubled, left out and out of order |
| Listening takes no more of the processor than "A flood" promises, whatever is in the air | The bound is on the time that the engine loses, in interrupts and in threads | A count of what reaches the driver | Floods from the Dongle, whole, damaged and partial, beside each of which a row of the LEDs lasts at most 4 ms |
| A codec reads and writes its own block alone, for any bytes | Its checks; the one count is the block's length | A step index, or a lag, taken as it came | The fuzz targets, one for each codec |
| A block is played by the codec that made it | Its length is one that only that codec's blocks have | A third codec with a length of these | `spec/speech` |

## Failure handling

- **A pad that something holds** is no fault that can be told. Held high, it is not touched, and counts as touched for a minute or two once it is let go. Held low from the start, it is not touched, since it never was up; held low from some later moment on, it is, for up to half an hour.
- **No microphone answers**, since none can: silence is the lowest figure. A recording of a dead one is silence.
- **A process that is late for longer than its free room lasts** loses samples. The recording is shorter by them, `take` says how many, and `record` says it with a line of the log.
- **A message that is lost** is told to nobody. Whoever needs an answer sends one.
- **The radio does not start, or refuses to send or to listen.** The driver tries again after the pause of section 31, and the report says so. Where Bluetooth itself does not start, each message is given up at once. A message that could not be sent for a second is given up too, so `send` goes on accepting and nobody is told, as of one that nobody heard. `heard` answers `NONE`. Zephyr tells no end of a start whose longer packet gave way to a phone's or to one that was being received, and would hold the sender up for ever: after a tenth of a second the driver stops that start, counts it as spent and goes on with the next.
- **A sensor of the compass that fails** gives `NONE`, and is started again as `lsm303agr` does it.

## Security

**The microphone.** Whoever loads a program can listen, and the light says so, by wiring and not by promise. No firmware of ours uses the microphone by itself. What was recorded leaves the board only if the program sends it. No later holder is lent anything of it, though its bytes stay in RAM until something else is written there, as all of an ended process's do. A room has ears of its own: a speaker that still finishes the last holder's sound is heard by the next one's microphone.

**The radio has no secret.** Everybody in range hears every message, and can send any, under any group. The group is a house number and no lock. So:

- a message is a stranger's: it is held to 124 bytes, and a voice to the rules of "On the air", each form is checked for its length before a byte of it is used, no form is taken for a sender's name, and on its way to a terminal a text passes the log's escaping as every text does;
- no message is ever acted on by the library: no program is loaded by it, and nothing is answered by itself;
- whoever heard a message can send it again, at any time, and a board takes it for a new one once it has forgotten its number. A program must not open a door for a text, and a secret word in it does not help. The page says both;
- a board that sends can be seen by any phone with a fitting app, though it offers it nothing. Its messages go out under addresses drawn by chance, another for each message, and never under the one of section 31's advertisement. The repeats of one message share its address as they share its number. So nobody follows it by its address, but by what it says, and by the strength and the moments of what it sends. The light beside the microphone tells of a recording, and not that it is sent.

**What a stranger can make a board spend** is bounded in each part: the processor by the promise of "A flood", which a board has still to show with the share as it is before a firmware with the entry is released; the rooms by their eight places; the heap and the time of a voice by the program's number; and no connection is taken for a message, so none can be held. What they can always do is keep a board from hearing others.

Nothing wireless in 0.1 has a key. A program's services are as open: it pairs with nobody and encrypts nothing (section 31, "Security"). What must be safe from a stranger does not hang on either. "Later: a group with a key" has what a key would give.

**What is sent is Bluetooth's own signal**, by a controller whose code is unchanged, at 0 dBm. It takes a sixth of the air, spread over channels, for the three seconds of a voice.

**Recorded blocks** are judged above, as any bytes that a program can make.

## Verification

Each part on a host by its kind's conformance cases over a scripted port, in the evaluator and compiled, and then on the board:

| Part | On the board | Seed that must fail |
|---|---|---|
| Loudness | A tone from a computer at three distances gives figures that fall by 6 for each doubling; a clap among talk is heard as one by the lamp's program; the light is dark before and behind | A figure of the latest run and not the loudest |
| Messages | A heart from the board to the Dongle and back, a hundred times; of a thousand, how many packets and how many messages were lost, and how long one takes; beside a phone that reads and writes; the two floods, of whole packets and of damaged and partial ones, beside which the LEDs keep their rows within 4 ms and the program still gets its timer's message | A repeat that is handed on twice; a bound that counts reports |
| Touch | Each pad by a finger a hundred times, none missed and none added in an hour, on a cable and on a battery, beside Bluetooth | The longest of three looks |
| Compass | Eight directions against a compass, flat and tilted by 30 degrees; the needle stays where it is while the board turns under it | The board's own field left in; an axis that counts the other way |
| Recording | A sentence is understood by a person who did not say it, and no hiss is heard between its words; as many seconds as `smlm run` says, beside the LEDs' process, with a collection forced in each second, lose no sample | A room of one block; hiss that is never learned, or forgotten in a long recording; bands that do not add up |
| Voice messages | Through the parrot: a sentence of four seconds is understood; the same with every tenth block left out; the Dongle has the message within 3.2 s of the release of A, by its own clock, and the board the answer as soon behind its beginning; a stranger's endless message ends at its bound | A wait that each block begins anew |
| Light | A hand over the board, a lamp and a window give three figures in order; the LEDs are seen not to flicker | The columns left low |

## Costs

Computed from this design; nothing was measured. The codec's own figures are not in it: they are beside its code, and its test holds them.

| What | Cost |
|---|---|
| Arena, for a program with a microphone | About 600 bytes: two runs of 128 samples, and the driver's words. With recording 3,416 in all: a room of eight blocks, the samples of two frames beside them, and 1,184 for the voice's level, of which cleaning it takes 368, a tenth of a second of speech |
| Arena, for one with a speaker for sounds | Section 49's 5,180 bytes, and some bytes more: a recorded block becomes levels where it lies |
| Arena, for messages, and as much again for voices | About 1,500 bytes: eight in, two out, the numbers that were heard |
| The firmware, for both, on this board | 3.4 KB of RAM and 9 KB of flash more than before, with what section 36 leaves out for it; without that 8.2 and 28 |
| A voice message of four seconds | 133 blocks, each sent twice; 19,200 bytes of heap on each board, and 21,600 on the one that hears it while it comes; 0.5 s on the air in 2.7 s. By the denser codec 100 blocks, 8,800 bytes, 2 s |
| A block of a voice | One copy into the room, one into the data of the advertisement and one into Zephyr, each time that it is sent; on the other side one from Zephyr's report into the room, and one into the heap the first time alone |
| Arena, for a touched pad, a compass | 24 bytes; 88 bytes for each part on the bus |
| A measurement of light | One for each round in which somebody asked: 6.1 ms in which no row is lit, 0.12 ms of them the processor's wait for the counter; no interrupt; two messages for each who asks |
| A touched pad | While a program feels one or more: 440 interrupts of the kernel's clock in a second, and none of the pad's |
| A heading | Two exchanges and four small objects of the heap |
| A recording of one second | 33 blocks and a short one, each copied once each way; 125 handlers. By the denser codec 25 blocks, each copied once each way |
| The denser codec | 3.3 KB of flash, in every firmware with a microphone or a loudspeaker. Arena: 180 bytes with a microphone and 350 with a speaker, also in a program that does not name it. While a frame is coded some 610 bytes of the handlers' stack, 320 more than by IMA ADPCM; with the radio's two ranks above it, each at its deepest, some 1,630 of that stack's 2,048, by the firmware's machine code and not by a board. Cleaning a voice, which is done before and not within that, takes some 100 more at its deepest: 1,730. A port that states no hiss has that frame too |
| Cleaning a recording | 11,700 instructions for each 8 ms, some 3 % of the processor while it records, on a port that states a hiss, and none on another. About 1.7 KB of flash on this board |
| A message | Of ours, one copy into the room, one into the data of the advertisement and one into Zephyr, for all six together; on the other side one from Zephyr's report into the room and one into the heap. Zephyr makes one more on each side. At most 11 ms on the air in a fifth of a second |
| A program that names none of it | 0 bytes of arena. The firmware's flash grows by the drivers' code |

## Size, order and what can be cut

| | Part | Size | Why there |
|---|---|---|---|
| 1 | Loudness | Two rows, M each | The owner's wish, and the base of recording |
| 2 | Messages | Three rows, M each | The owner's decision; the first row is the shortest way to a heart, and the one that measures |
| 3 | Logo and rings | One row, M | A third button, in every second project |
| 4 | Compass | One row, S | A library alone |
| 5 | Recorded speech | Three rows, M each, behind the codec | By far the largest: the loudspeaker's port, the codec both ways, the library |
| 6 | Voice messages | Three rows: M, S, M | The showpiece; needs 1, 2 and 5 and adds two functions, a kind and a page |
| 7 | Light | One row, M | The least certain |

**Recorded speech is as large as the next two together.** It stands behind the four so that it holds none of them up, and not because it matters less.

What can be cut without a beginner missing it, in this order: the light; the touch of the rings, which leaves the logo; `sendNamed`; the compass. The messages and the voice messages are not to be cut, by the owner's decision, and with them what they stand on.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| The codecs | IMA ADPCM and GSM 06.10 in the WAV forms' blocks | *One of our own*: a third more seconds of as clear a voice, in a form that nobody else reads. *One codec for all*: GSM alone would make every beginner's recording cost an eighth of the processor, and a lost block more than its own length; ADPCM alone gives half the seconds. *Opus, LC3*: see "What may follow" |
| Where a program names the denser codec | `codec = "gsm"` in the microphone's line | *An argument of `record`*: a word more for everybody who wants none, at each call. *A second function beside `record` and `recordWhile`*: two more names for one wish. *A word for what it gives, as "long"*: the next codec is longer and clearer at once, and the codec's name is what a person finds in other programs and books. *A word in the speaker's line too, or a field of a message*: a second place that can be wrong |
| How the board's own field is learned | The plane between two readings | *The middle of the least and the most of each axis*: fewer lines, and no answer ever again once a magnet has passed, since these two forget nothing. It is also right only where each axis once lay along the field both ways. In a computed model, where the earth's field stands 62 degrees steep and the board's own is up to three times as strong in any direction, a board that was turned once round on each of three of its sides gave headings that were 14 degrees off in the middle and 34 in every tenth, where the planes say nothing yet or are 2 and 6 off. *A sphere laid through many readings*, as the makers do: a game that collects them, and floats |
| How a recording is cleaned of hiss | Four bands as differences of means | *A transform of 128 samples with nine bands*: one decibel better in computed mixtures, no better to the owner's ear, with two tables and a kilobyte to work in. *A gate that closes in a pause*: the hiss comes back with each word. *A filter that is always there*: the hiss has no place of its own. *High notes made stronger, for the small loudspeaker*: the owner heard no difference on a computer; it comes back if one is heard from the board |
| How a soft voice is made loud | The factor returns faster, and no wave is bent | *A limit that rounds off the peaks*, which the first trial had: 0.4 decibels louder for a wave that is no longer the voice's |
| Loudness, or a stream of samples for the program to judge | Loudness | *Samples*: 16,000 a second through a program, for a figure that the driver has beside its work. A program that wants the samples asks later |
| A clap as an event of the driver | `waitFor`, in the library | *A threshold in the kind*: a parameter, a state and a signal, for a loop of three lines. What is a clap and what an echo the driver knows no better |
| Loudness from 0 to 255 | Decibels | Numbers of the makers' lessons would carry over, and mean something else on the next board |
| A kind for touch | Its own | *A `Pin.input` that reads low*: one word fewer in a program, and a kind whose promises, that it drives nothing and rests between reads, this pad breaks |
| A voltage read in the middle of a run | Refused together | See "The microphone" |
| The messages as the mail of a process | `heard`, and a watch | *A process that receives for the program and sends on*: each message copied twice more, a heap and a stack for it, and a mailbox that fills |
| A voice by advertisements or by a connection | Advertisements, twice over | See "Why no connection" |
| A voice by Bluetooth's own broadcast of sound | Not that | It is for sound that goes on, to many listeners in time with the speaker, where a message is a thing that is kept. It would be looked at for "Later: to send while speaking"; what the controller takes for it was not measured |
| A lost block | The second time, and then silence | *Asked for again*: a way back, and a memory of it on both sides. *The block before it once more*: a buzz where two are lost. *A sum of several blocks, sent once more in the place of each*: fewer packets for one loss in a group, and none for two; the second time mends either |
| The makers' packet, or ESP-NOW, as the way between boards | Bluetooth's advertisements | *The makers'*: see "Later: the makers' own radio". *ESP-NOW*: one maker's chips alone |
| Repeats for a text | Six, with no answer | *An answer from each who hears*: nobody knows how many there are, and ten answers fall together |
| Light by the converter, at the columns | The rows are none of its inputs and three columns are (section 36). It would tell of less light in the same time, as it need not wait until the charge is half gone; how much less nobody has measured. But it would be refused beside the microphone and a voltage, as they refuse each other, and the makers' way is known to work on this board. It is the next to try if a room in the evening is beyond the 16.6 ms |
| A driver for the LEDs that also measures light | The row's second kind | It is the owner's decision that the base is the pads (section 36) |

## Risks and open questions

1. **Nothing of it was heard, felt or sent.** Each part's first row ends on the board.
2. **What the air takes.** How many packets are lost on a desk, in a room and in a class, and whether twice is enough (tracker `voice_messages_unheard`).
3. **What a report of the radio costs the processor**, measured for a flood from one board on one channel, and not for more (tracker `bluetooth_report_cost`). The controller's check of its own turn-around runs for a scanner too (tracker `radio_turnaround_on_nrf52`).
4. **Whether ten seconds are enough**, and a telephone's width clear enough from this loudspeaker. The denser codec is for whoever wants more (tracker `gsm_unheard`).
5. **How loud a voice is** behind the greatest factor, from half a meter and from a hand's width. From a hand's width it was heard with the factor and the hiss as they were before, and as it is cleaned only on a computer.
6. **The loudspeaker** gives little below a kilohertz. A voice may be thin.
7. **The words of a program** are the owner's to accept: those of the six libraries, the entries `MICROPHONE`, `RADIO`, `LOGO` and `TOUCH0` to `TOUCH2`, `Touch.down`, and decibels (tracker `microbit_words_of_the_parts`).
