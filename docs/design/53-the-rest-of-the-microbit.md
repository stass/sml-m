# 53 The rest of the micro:bit: microphone, radio, touch, compass and light

## Decisions every reader needs

- **Six parts of the board are still unused, and each becomes one or two words of a library**: the microphone as loudness, the makers' radio, the logo and the rings that feel a finger, the compass, recorded speech, and the brightness of the room. In that order of worth. **Together they are one showpiece, a voice message from board to board** ("Voice messages"), by which the design is measured.
- **The radio speaks the makers' own language.** A text or a number goes to every board of a group, with no pairing. Boards with MakeCode and with MicroPython understand it and are understood. It lives in the firmware without Bluetooth, which the owner is asked to keep for it.
- **Speech can be recorded, and a recording is a sound like any other.** `Microphone.record` answers a `Sound.sound`, which `Sound.play` plays. It lies in the heap of the process as a row of small blocks, each copied once on its way in and once on its way out. About sixteen seconds fit in a program that does little else, at 8,000 samples a second and four bits a sample.
- **The codec is a standard, chosen for recordings that others can read: IMA ADPCM, in the blocks that a WAV file has.** It is behind one seam: a program, the library's words and a kept sound do not know it, and a second standard can take its place there ("What a recording asks of a codec").
- **A touched pad is used as a button is.** `Touch.down logo` stands where `Button.down a` stands, and the library `button` tells a press of either.
- **The light beside the microphone is the board's own wiring.** It is fed by the pad that feeds the microphone, so no program can listen in the dark.
- **Whatever the air brings is a stranger's bytes**, held to one short packet at a time, eight at once, and a length that the program states. What a flood can cost the board is bounded, at 7 % of the processor, and no message of it is handed to a program that did not ask.

## Context and requirements

The owner, 1 January 2027: the microphone is for 0.1, everything of this popular board should be supported, and messages between boards are for 0.1. Then, of recorded sound: "let's build a microbit to microbit messaging app that sends audio messages". Section 36 has the board, its two firmwares and its memory. The waves, the speaker for tones and the contacts that measure a voltage are section 36's too. Section 49 has recorded sound and its speaker.

The reader to serve has a board, a cable and a wish of one sentence. What the two common systems give for it (read, not run; sources in Appendix C):

| Part | MakeCode | MicroPython | What it leaves to the person |
|---|---|---|---|
| Loudness | `sound level`, 0 to 255; `on loud sound` | `sound_level()`, 0 to 255, and `sound_level_db()`; `was_event(LOUD)` [A7] | Which number is loud |
| Recording | An extension: 51,200 bytes at 11,000 samples a second and one byte each, 4.7 seconds; one recording at a time [A5] [A3] | None at the commit that was read [A7] | A second one overwrites the first |
| Messages | `radio send string`, `send number`, `on radio received` [A6] | `radio.send("heart")`, `radio.receive()` [A7] | Each reads the other's text only in part ("Who understands whom") |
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

These six and the voice messages below were type-checked and built over stand-in libraries with these signatures. None has run on a board, and a stand-in does not say that a line of the project file is right.

## The microphone

**The part** is an analog microphone, Knowles' SPU0410LR5H, behind a capacitor on the pad 0.05, in the middle of a divider of 33 and 1 kilohms. The pad 0.20, `RUN_MIC`, feeds the microphone and the divider, and a red LED on the front with them: "D70 always lights when mic powered" [H80, both schematics, page 2]. The makers state its sensitivity as -38 dB, give or take 3, at 94 dB of sound, and 100 Hz to 80 kHz [A8].

**The entry is `MICROPHONE`, of the kind `Samples.input`**, the other half of section 49's `Samples.output`. The pad 0.20 has no entry and no name.

| Operation | Form | What it does |
|---|---|---|
| `listen` | call | Says what the device does from now on: rest, measure or record. At rest the microphone has no supply and the LED is dark |
| `loudness` | call | The loudest moment since the last such call, in decibels, or `Empty` while nothing was measured |
| `take` | take | Lends the oldest recorded block, or answers `Empty`, or `Lost` with the number of samples that found no room |

A device rests until its holder asks, and again when its holder ends, whatever its end policy.

**The library is `microphone`:**

| Function | What it promises |
|---|---|
| `Microphone.loudness : microphone -> int` | The loudest moment since the last call, in decibels. The first call waits until there is one |
| `Microphone.waitFor : microphone * int -> unit` | Returns once it was louder than so many decibels, after a look at which it was quieter. It knows levels and no claps: an echo that comes back loud is a second one, for which the lamp's program rests a moment |
| `Microphone.record : microphone * int -> sound` | Listens for so many thousandths of a second and answers what it heard. The microphone rests behind it |
| `Microphone.recordWhile : microphone * int * (unit -> bool) -> sound` | The same, ended sooner by a function that says no, as a button that is let go |
| `Microphone.rest : microphone -> unit` | Takes the supply, and with it the LED's light |

**Loudness has a unit, decibels of sound pressure.** A number that means something on every board is worth more than the makers' 0 to 255: about 60 is a person who speaks beside the board, and a clap is above 80. MicroPython has such a figure too. The port knows its microphone's sensitivity and the converter's scale, and nothing else. The figure is good to a few decibels, by the part's own spread, and it is no instrument. What the quietest figure is, where the converter's own noise begins, the board has to say (tracker `microbit_microphone_unheard`). The loudest moment since the last call, and not the one now, is what lets a program look fifty times a second and miss no clap.

**How it is sampled.** The converter runs by itself at a rate of its own timer, which it can do for one channel [H87, 6.21.2.2], and writes runs of 8 ms by DMA. It measures against a quarter of the supply, with its greatest gain, four. So full scale is a sixteenth of the supply, and the divider, which the same supply feeds, rests at 47 % of it on a cable and on a battery. The makers do the same [A1] [A2]. Three things follow for the port:

- *The microphone hears far above what 16,000 samples a second can hold*, and nothing filters before the converter. So it is sampled at four times that rate and averaged, which weakens most of what would come back as a tone and does not take it away: what lies near 64,000 itself is heard as a low tone. Whether a room has such a source is for the board to say.
- *A voice is small there.* At 65 decibels it is some 0.45 mV of 200, by the stated sensitivity. So the port amplifies a recording by a fixed factor, held at the ends of the scale. A factor that follows the voice is left out until somebody has heard the fixed one.
- *The first milliseconds* after the supply comes are the capacitor's, and are thrown away.

**The converter is the microphone's alone while a program has it.** The contacts that measure a voltage (section 36) use the same one, and it cannot make a second kind of conversion while it runs by itself [H87, 6.21.2.2]. So the table states it as a thing that one unit at a time can have (section 13, "The board's side"): the voltages are one unit and the microphone another, and a program that names both is refused at its load, with both names. To read a voltage in the middle of a run was the first thought. It stops the run, its time beside a radio's interrupt has no figure yet, and a program may ask for voltages without a pause, so neither a recording nor a voltage could promise anything. A sound meter with a knob is what this costs; it comes when a board has shown what one reading takes from a run (tracker `microbit_microphone_unheard`).

**Elsewhere.** The T-Deck's two microphones come over I2S through a converter of their own, and a Pico's will be a module on I2S or an analog one on a contact. Each gives runs of samples at 16,000 a second, which is all that the driver asks of a port, and its sensitivity. The T-Deck has no light beside its microphones, so there the program has to say on the screen that it listens; that is asked again before that port is built.

## Recorded speech

### Where the bytes live

**A recording is a list of blocks in the heap of the process that made it**, behind the library's hidden type. The way of a sample is: the converter's run, by DMA; the driver's codec, which writes a block in the microphone's place; one copy of the block, whole, into the heap. Back it is one copy into the speaker's room, where the driver's codec makes samples of it. So each block is copied once each way, and no sample is ever a value of the program.

**What keeps a collection from being heard** is the room, and what makes the collection short is the form:

- *The microphone's room is a quarter of a second*, and the converter and the codec fill it whatever the process does. The process takes blocks as they come, so the room is nearly empty when a collection begins, and a pause within what is free loses nothing. A longer one loses samples, which are counted.
- *The recording is some hundreds of objects and not thousands.* The bytes of a block are not looked at, and the cells of the list that holds them are short.
- *Old blocks seldom move.* The collector slides what lives downward and keeps the order (section 6), so a block moves only where something below it has died since.

That no sample is lost beside forced collections is measured and not derived ("Verification").

**One piece would be worse.** An array of the whole length has to be found before the first word is said, keeps its full size when the speaker stops early, and a shorter copy of it needs the room twice.

**The bytes in the microphone's own place** are the other way that was looked at: the project file states the seconds, the load reserves them, and the driver writes straight into them, with no copy and no heap. It lost because what was said is then no value. A program could not keep two sayings, put a tone in front of one, or give up the room when it is done, and `Sound.play` would need a second form for it.

### How long

The figures are for the one process that records, in a program that states no memory of it and has no other process but the LEDs', whose heap of 2,048 bytes its project file states as `examples/heart` does. In the firmware without Bluetooth that process is given about 83,000 bytes of heap, with the microphone's place and the speaker's beside it, and a small program leaves about 79,000 of them for speech. In the firmware with Bluetooth it is about 58,000. A second process that states no heap halves both. A block takes 20 bytes more in the heap than it has. Computed, the last row for the blocks that are used, of 124 bytes, and the others for blocks of 244:

| Form | Bytes a second | Without Bluetooth | With it | What it keeps of a voice |
|---|---|---|---|---|
| 8 bits at 8,000 | 8,000 | 9.1 s | 6.7 s | A telephone's width: s and f are alike |
| 8 bits at 11,000, as MakeCode | 11,000 | 6.6 s | 4.9 s | A little more |
| 8 bits at 16,000, as section 49 | 16,000 | 4.6 s | 3.4 s | All that the loudspeaker can give, and more |
| 4 bits at 8,000 | 4,058 | 18.0 s | 13.2 s | As the first, with a hiss behind loud words |
| 4 bits at 16,000 | 8,116 | 9.0 s | 6.6 s | As the third, with that hiss |
| **4 bits at 8,000, in blocks of 30 ms** | 4,116 | **16.5 s** | **12.1 s** | As the first, with that hiss |

**The rate is 8,000, half of every other sound's** (section 49). It is a telephone's, which carries speech, and it doubles the seconds: sixteen are three times what MakeCode gives. The rate is the codec's own figure and no word of a program. The ports keep to 16,000, so the driver goes between the two: on the way in it gives the codec the mean of each two samples, and on the way out it puts between each two samples the one halfway. What that leaves above 4,000 is weak and is above a voice. A second rate beside it, for sound and not speech, would be a question in the program; it waits until somebody asks. How the form sounds from this loudspeaker, which its maker tunes to 2,700 Hz [A8], is for an ear.

**How a person is told how long.** The codec states one figure, its most bytes a second. The build knows it and the heap that the recording process states or has as its share, so for a program that names a microphone it prints about how many seconds that heap could hold if nothing else were in it, and `smlm run` says it again where the board gave less. That is an estimate. What a program has alive beside the recording is its own, an older recording above all, and no one can promise at the call that a length will fit: a recording grows block by block, and one that finds no room ends the process with the fault `HeapLimit`, as everything does that does.

### What a recording asks of a codec

The codec is a few functions behind the kinds `Samples.input` and `Samples.output`, in the driver, and nothing above them knows its name: one that begins each way, one that makes a block of samples, one that makes samples of a block, and one that says of a block's bytes how many samples they are. What it must be:

- **It works by blocks.** A block is a fixed number of samples in at most a fixed number of bytes, and no longer than a few hundredths of a second, so that a button that is let go ends the recording soon.
- **Blocks follow each other, and a recording has a beginning.** It is played from its first block, in order. The codec may carry something from each block into the next. One that does marks the first block of a recording, so that the decoder begins afresh there and two recordings in a `Sound.row` do not run into each other. One that does not needs no mark.
- **The last block says how many of its samples count**, by its length or in itself, so that a recording is as long as it was asked for and no piece of silence or noise is put behind it.
- **Its state has a place**, the microphone's for the one way and the speaker's for the other, so a program that names neither pays nothing (section 13). What it needs to work in is counted with that: the seconds above shrink by it.
- **Its work for a block fits where it is done.** One that takes some tens of cycles a sample is done in the driver's own handler. One that takes milliseconds a block needs a stack and a turn of its own below the engine, which the firmware then pays for always, and the row that brings it says so.
- **A block fits one packet of the radio**, 244 bytes at the most ("Voice messages"), and a decoder can begin afresh behind one that is missing.
- **Any bytes decode to samples.** A program can put any bytes into a block, so the decoder checks what it reads from them, ends, and stays within its memory for every input. It lands with a fuzz target.
- **Its license lets it into a firmware**, and its code fits beside what the two firmwares have left of their 320 KiB.

**It is IMA ADPCM, 4 bits a sample at 8,000 a second**, in the blocks of the WAV format's form 0x11 [A10], byte for byte. The owner, 1 January 2027: "i'd much prefer we add a standard codec people will use rather than our own invention". A recording is then something that others can read: a WAV file is a head, the blocks as they lie in the heap, and zeros behind the last one to its full size. libsndfile and ADPCM-XQ play such a file as it is. The player of macOS does not: of this form it takes only blocks of 256 bytes, or of a greater power of two, and a packet of this radio holds no such block. So a tool that writes a file for everybody writes the samples plain, or puts them into blocks of 256, which codes them once more. `spec/speech` has the form. What follows from it:

- *A block begins with its first sample and its step*, so each decodes by itself: behind one that was lost, at the start of a recording, and where two recordings meet, with no mark. Two blocks with different neighbors are the same sound.
- *A block is 124 bytes and 241 samples, 30 ms.* It could be twice as long and still fit a packet, which would give 18 seconds in place of 16; but a block that is lost is a gap of its length, and a gap of 60 ms takes a sound out of a word where one of 30 leaves a part of it.
- *The last block tells its samples by its length*, which the form has in steps of eight samples. What is missing to the next step is the last sample said again, for less than a thousandth of a second.
- *Any bytes are samples.* A length that is no block's is none at all, and a step beyond the table is its last one.
- *A silence costs as much as a word.* A block that says only that it is quiet is not in the standard. If leaving out quiet blocks is worth its while, it is done beside the codec and not in it, as the radio leaves out what is lost.

**What was measured** is in `records:research/2027-01-01-speech-in-the-micro-bits-memory.md@f059ab3`: nine codecs and one of our own, for a Cortex-M4F, with sentences to hear. IMA ADPCM takes about 1 % of the processor and the least code of those that compress. Our own codec keeps about as much of a voice in 3 bits as this one in 4, and so gives a third more seconds. It lost because nobody else could read what it writes. SBC is for music, and for speech no better than this at the same size.

**A second standard may follow**, for more seconds, when it is known how small one gets. What the seam has for it: the samples and the most bytes of a block are the codec's figures; what it keeps from block to block, and the memory it works in, are in a state for each way, whose size the driver does not know; and how many samples a block holds is asked of the codec.

| Codec | Its block | The functions | What else it asks |
|---|---|---|---|
| GSM 06.10 | Two frames, 65 bytes, 40 ms, as the WAV form 0x31 has them | Unchanged | 1.7 KB in place of some bytes, and some 4 ms of work for a block, which is the longest that a driver's handler should have |
| LC3 | Three frames of 10 ms, 60 bytes at its least rate for 8,000 | Unchanged but for the end: its sound comes some milliseconds late, so a recording needs that much more put in before its last block | 5 KB for each way, and a turn of its own below the engine for some 9 ms of work |
| Opus | One packet of 20 ms or more, of any length | As LC3 | 26 KB to record, most of it stack, so a thread; the firmware pays for it always |

Each carries something from block to block, so each needs the beginning marked, which is a matter of the kind's operations and not of the codec. No program changes with any of them.

**The same seam serves section 49.** A sound file could be put into the image in the codec's form, for twice the seconds or more in the same flash. That waits until flash is short.

### The speaker's side

`Samples.output` gets one operation more, a fill that takes one block of a recording. It waits in the same room, in the order of its sending, among the blocks of tones. `Sound.start` returns at once for what the room takes, which is eight blocks and not a length: each recording in a row ends with a block that is not full, so a row of many short ones is waited for sooner than section 49's quarter of a second says, and that section gets the exception. The PWM port of section 49 on this board is part of this work, as `SPEAKER`: the same entry name as a wave's, one pad and one holder (section 36). The library `sound` has one function more, by which `microphone` makes a sound of its blocks.

## The radio between micro:bits

### What is sent

The makers' radio is no Bluetooth. It is the chip's own packet at 1 Mbit a second: a length, up to 32 bytes, and a check of 16 bits, to an address that the makers fixed, with the group's number as its last part [A2] [A7]. The order of these on the air is the committed packets' to say, not a comment's in a source. Who listens on the same channel and group hears it, and nobody answers. MakeCode and MicroPython share all of that, and their defaults too: group 0, channel 7 (2,407 MHz), 0 dBm.

**The kind is `Packet.radio`**, which carries packets of up to 32 bytes and knows nothing of what is in them. Its operations are `send`, a fill, and `take`, a take. Its one end is `drain`: what was accepted is still sent, which is four packets at the most, and what came and was not taken is dropped. The receiver then begins anew with an empty room, before the next holder's first operation is anything but `Busy` or `Empty`. Its parameters are the three words that both systems have, with the same numbers: `group`, 0 to 255; `channel`, 0 to 83; `power`, 0 to 7. The entry is `RADIO`:

```toml
radio = { at = "RADIO", group = 7 }
```

**The library is `radio`:**

| Function | What it promises |
|---|---|
| `Radio.send : radio * string -> unit` | Sends a text, as MakeCode's `send string` does. Its first 19 bytes, which end with a whole character |
| `Radio.sendNumber : radio * int -> unit` | Sends a number, as MakeCode's `send number` |
| `Radio.sendNamed : radio * string * int -> unit` | A number with a name of up to 8 bytes, as MakeCode's `send value` |
| `Radio.sendToPython : radio * string -> unit` | Sends a text as MicroPython's `radio.send` does, up to 29 bytes |
| `Radio.heard : radio -> message option` | The oldest message that came and was not taken, or `NONE`. It never waits |

```sml
datatype message = Text of string | Number of int | Named of string * int | Other of bytes
```

A send returns once the radio has accepted the packet, which goes out behind those before it, each in some 0.5 ms. It waits only where four are on their way, or where an earlier holder's are. Nobody tells whether anybody heard it.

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

### Who understands whom

Both systems begin a packet with the same three bytes: version 1, group 0, protocol 1. Behind them they part. MicroPython puts the text [A7]. MakeCode puts a kind of value, a time and a serial number, and then the value [A6].

| From | To ours | To MakeCode | To MicroPython |
|---|---|---|---|
| Our `send` | `Text` | A string | A text with ten odd characters in front |
| Our `sendNumber`, `sendNamed` | `Number`, `Named` | A number, a value with its name | Odd characters |
| Our `sendToPython` | `Text` | Nothing | The text |
| MakeCode's string, number, value | `Text`, `Number`, `Named` | The same | Odd characters |
| MakeCode's number with a point, and its buffer | `Other` | The same | Odd characters |
| MicroPython's `send` | `Text` | Nothing | The text |

**The two are told apart by the first byte behind the three, and by nothing else.** 0 to 5 is a kind of MakeCode's, and anything above begins a text. A Python text can begin with such a byte too, as no text does that a person types, and then it is read as MakeCode's, here as on a board with MakeCode. So the form of a message says nothing about who sent it, and a program that asks for a `Number` can be given one by a board with MicroPython. A packet of a kind whose bytes do not hold what it needs, and one without the three bytes, is `Other`, with all its bytes, so nothing that came is hidden.

**A packet of MakeCode states a length of 35 and carries 32 bytes** [A6]: its runtime hands on 32 and counts three in front, and the radio sends what its bound allows, leaves the stated length as it is, and checks what it sent [H87, 6.18, `PCNF1.MAXLEN`]. So a length above 32 is no fault. The driver takes the smaller of the two as the packet's length before anything reads a byte, as MicroPython's does [A7]. `Other` is also what MakeCode's fractions are for now: a case for them would bring `real` into every program that listens.

**One form is the default, and it is MakeCode's.** A packet can have one form only. Sending each text twice, once in each form, was looked at: MicroPython would show odd characters beside each text, and our own boards would hear everything twice. The time and the serial number of a packet of ours are 0, as MakeCode's own serial number is by default.

### A flood

The receiver's room is eight packets, in the radio's place, and each is a copy of at most 32 bytes that the chip itself bounded. What comes meanwhile:

- **Every packet that reaches the handler is paid for at one bound**, good, bad or not wanted. The shortest lasts 72 µs on the air, so at most 14,000 can come in a second, and the handler for one is held to 300 cycles by a count, its own check of a packet that the chip refused included ("Failure handling"). That is 7 % of the processor at the worst, and the process of the LEDs loses no more than that.
- **While the room is full the receiver is off**, and a flood costs nothing. It is on again when a message was taken, or behind a holder's end. Packets with a wrong check fill no room, so a flood of those is the worst case above for as long as it lasts.
- **A program takes one message at a time**, in its own share of the turns, and signals merge into one message of the watch (section 13).

A flood does drown what others say, and somebody who jams the channel silences it. No design on this radio changes that.

### Beside Bluetooth

**The radio is one block of the chip, and Zephyr's Bluetooth controller holds its interrupt and its timing for good** [A9]. It has a switch for extensions of a maker's own inside the controller, and no way for a neighbor to ask for time. A share would be a part of ours inside that controller, to be carried through each of its versions. The makers do not share it either: their radio refuses to send while Bluetooth runs [A2].

So `RADIO` is an entry of the firmware without Bluetooth, and `BLUETOOTH` one of the other. A program that names the one on the other's firmware is refused as for any name that the table lacks, and for these two names on this board `smlm run` adds which of the two files to drag. The radio costs that firmware some code, which it has the flash for, and the program that names it about 700 bytes of arena.

Whether the board keeps two firmware files is the owner's open question (tracker `microbit_one_firmware`). The radio answers it from a new side: the file without Bluetooth is no longer a saving of memory but a function of the board, and without that file there is no radio.

**Elsewhere** the same driver serves Nordic's other boards, whose radio has the same packet: the nRF52840 Dongle and the nRF54L15. The Dongle is the second radio of the proof below, by a test firmware. That it is offered there is not part of 0.1. The Pico W and the T-Deck have radios that cannot speak this.

### How it is proven with one board

One micro:bit and one Dongle are on the desk.

- **Against the makers' own software, with no second micro:bit.** The micro:bit is given MicroPython's own firmware file, and the Dongle runs our driver: each hears what the other sends, in both of our text forms. Then the same with a file that MakeCode's page made from a program of four blocks. This is their real code on the real air, and needs a hand to drag two files.
- **Our library, on the micro:bit,** against the Dongle, whose test firmware sends packets of committed bytes and answers what it heard over USB.
- **On a host,** the committed bytes, which were written down from the two sources and not from our library, through the library both ways.

What stays unproven: two micro:bits that send to each other at once, a V1, more than two boards, and distance.

## Voice messages

Hold A and speak. Let go, and it is sent. Every other board of the group that is not itself recording, sending or playing shows a mouth and says it. B says the last one again. Who holds A for longer sends four seconds at a time, with a gap of a second while they go out. `radio = "RADIO"` and `speaker = "SPEAKER"`, with the microphone, the two buttons and the LEDs as in the programs above, and the same program on each board:

```sml
val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun run (given as {microphone, speaker, radio, a, b}, last) =
  if Button.down a then
    let
      val () = show ear
      val said = Microphone.recordWhile (microphone, 4000, fn () => Button.down a)
    in
      show dark;
      Voice.send (radio, said);
      run (given, last)
    end
  else if Button.down b then (Sound.play (speaker, last); run (given, last))
  else
    case Voice.heard (radio, 4000) of
      SOME said => (show mouth; Sound.play (speaker, said); show dark; run (given, said))
    | NONE => (Process.sleep (Time.fromMilliseconds 10); run (given, last))

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   radio : Voice.radio, a : Pin.input, b : Pin.input}) =
  run (given, Sound.tone (880, 200))
```

**What it asks of the parts is that a recording is a value.** What was recorded, what came and what is kept for B are each a `Sound.sound`, and no step copies more than it has to: a block goes from the microphone's place to the heap, from there to the radio's; on the other board from the radio's place to the heap, and from there to the speaker's. It is never joined to its neighbors or taken apart.

**The library is `voice`**, with two functions:

| Function | What it promises |
|---|---|
| `Voice.send : radio * sound -> unit` | Sends the recordings of a sound, block by block, and returns when the radio has accepted the last. A tone in it is not sent, since it is no recording |
| `Voice.heard : radio * int -> sound option` | `NONE` where no message begins, after eight packets at the most. Where one begins, it stays until the message has ended, for no longer than so many thousandths of a second, and answers it, or `NONE` if too much of it was lost |

### On the air

**One block is one packet.** Packets of this size need a kind of their own, `Packet.blocks`, at the same entry `RADIO`: up to 250 bytes, at an address that is ours and not the makers'. The chip can hear long packets or MakeCode's and not both, since the length to which it cuts a packet is part of how MakeCode's are checked ("Who understands whom"). So a program has the one kind or the other, which the type of its field says, and a program of voice messages sends no texts to MakeCode.

Cutting each block into nine of the makers' packets was the other way. Each packet would have to be taken within 4 ms or the next ones are lost, a block would be lost with any one of its nine, and a program in MicroPython that receives one stops with an error, since it takes every packet that is no text for a mistake [A7].

**Boards with MakeCode or MicroPython are not disturbed**: another address is filtered by their radio itself, and no program of theirs is told. They do share the air. While a voice message is on its way, a packet of theirs that falls together with one of it is lost, about one in five for that second. Another channel avoids that.

**Four seconds are 133 packets, a seventh of a second of air, sent in about one.** A packet of 130 bytes lasts 1.1 ms; the kind has room for 250, for a codec whose blocks are longer. The sender leaves 8 ms from one to the next, so the room of eight gives the other board 64 ms to take its turns, and the message is there in a quarter of the time that it was spoken in.

**A packet says for itself where it belongs**: a number that the sender draws by chance for each message, which block it is, and how many there are. There is one hop and no second way, so blocks come in their order or not at all. The receiver keeps to these rules, and they are all:

- *A message begins with its first block.* What comes of a message whose beginning was missed is dropped, and one call drops eight packets at the most before it answers `NONE`. So a sender of such blocks without a pause does not keep the program from its buttons.
- *While a message comes, another one's blocks are dropped*, by its number. So two who speak at once do not mix; one of them is not heard.
- *A block is kept once, and only in its place*: later than the last one, and at a place that lies within the length that the program allows. A block that is not full and not the last one counts as lost.
- *It ends* with the last block, or at the last place that the program allows, or after a fifth of a second without a block of it, or once it has lasted as long on the way as it may sound, and never later.
- *A message that lost more than a quarter is none*: of the blocks that it says it has, or of those that the program allows if these are fewer.
- *What has waited in the radio's room for more than a fifth of a second is forgotten*, by the driver. It came while the program did something else, and what came behind it found no room. So a board that was busy misses a message and does not begin with its remains.

**A lost block is a gap of silence of the same length**, 30 ms, so the voice keeps its pace. To ask for it again needs a way back, a receiver that remembers who asked, and a sender that keeps the message and waits; with several who listen it needs that for each. In one room few blocks are lost, and a word with one short gap is understood. If a board shows otherwise, the sender says each message twice before anybody asks for anything (tracker `voice_messages_unheard`).

**What a stranger can make a board do** is bounded by the one number in the program. Its length in blocks is the most that is kept, 133 for four seconds, whatever a packet says of its number, its count or its size: a place has one block or silence. That is the heap of a recording of that length, and no longer is it played. A count in a packet only says when to stop sooner. Any bytes are samples to the decoder, and no louder than the port lets the loudspeaker be.

One call is held up for that length at the most. The program is not freed by that from a stranger who begins message after message: between two calls it looks at its buttons once, so a button that is held is seen within four seconds, or eight behind a message that it plays, and a short tap is missed. In the use that it is made for it is about a second and the length of what is said. A program that must do more than that puts the radio into a process of its own. Nobody can be kept from saying something rude to every board of a group: a voice has no sender's name here, as a text has none, and everybody in range can listen to it.

**The memory** holds two messages of four seconds beside the program, the one for B and the new one: 2 times 19,200 bytes of the 79,000 above, less the radio's place. In the firmware with Bluetooth there is no such radio.

### How it is heard with one board

The Dongle is a **parrot**: its test firmware takes a voice message into its own memory and sends it back a second later. So one person with one micro:bit speaks to it and hears the answer: through the microphone and the loudspeaker once, and the radio both ways. It can leave out blocks that it was told to, say a message of a stranger's making, and send without a pause. That two micro:bits do it stays untried until there are two.

### Later: to send while speaking

A voice needs 33 packets a second, a twenty-seventh of the air, so a board could send each block as it is made, and the other could play it a quarter of a second behind. The length would have no bound and no memory, and B would have nothing to say again. Each part is there. What is new is a function that listens, sends and watches the button in one, and one that plays what is still coming, and what a pause in the air then sounds like. It is worth having, as a walkie-talkie, and it is another program. It waits until this one was heard.

## Touch

**The logo and the three rings each have a resistor of 10 megohms to the supply** [H80]. Pulled low and let go, such a pad comes up within a fraction of a millisecond, and with a finger on it later, since a finger adds to what has to be filled. The makers measure that time [A4], and so does this.

**The entries are `LOGO`, `TOUCH0`, `TOUCH1` and `TOUCH2`, of the kind `Touch.pad`**, which has one operation: `Touch.down` answers whether a finger is there. Its watch tells of a change. It is no `Pin.input`: an input reads a level, drives nothing and interrupts once for each read (section 13), and this pad is pulled low by the board again and again, and what it answers is a judgment. A program loses nothing by that, since `Button.step` and `Button.pressed` take a yes or a no from whoever gives it.

`TOUCH0` and `P0` are two names of one pad, so a program has one of them, and a wave, a voltage and a serial line on a ring exclude its touch in the same way. A ring that is felt is for a finger, a wire or a fruit, and not for a part that drives it: the board pulls against such a part for some microseconds at each look. At a holder's end the looks stop and the pad is let go.

- **The port looks at each bound pad a hundred times a second**, and a program that names none pays nothing. A look needs no timer of the chip, of which none is free: an interrupt notes the processor's own count of cycles. A pad that has not risen within the look's time counts as touched, and as unknown if it never has.
- **A late interrupt only makes a time longer, so the shortest of three looks is believed.** That is meant against the radio's handler in the firmware with Bluetooth. A touch is to be known within 30 ms, which the board has to show.
- **The pad's own time is learned and never asked for.** It is the shortest that was seen, and rises slowly where the air grows damp. So a finger that is there at the start is seen once it has left and come again.

How much longer a finger makes it, through a banana plug or an orange too, and what the supply's hum does on a cable, is for the board to say (tracker `microbit_touch_unfelt`).

## The compass

The chip that senses motion senses the magnetic field too, at the address 0x1E of the bus `INTERNAL`, which the table admits [H85]. So this is a library with no C and no entry, **`compass`**. It is for the LSM303AGR, as `lsm303agr` is: a board with the other sensor that the makers may fit has no heading, and the log's line says so (section 36).

| Function | What it promises |
|---|---|
| `Compass.start : I2c.device * I2c.device -> compass` | Takes the sensor of motion and the one of the field |
| `Compass.heading : compass -> int option` | Where the top edge of the board points, in degrees from the magnetic north and to the right, 0 to 359. `NONE` while the board was not turned enough, while its top edge points so steeply up or down that it points nowhere on a map, or while a sensor does not answer, which a line of the log says once |

**The board's own metal and magnets are a field of their own, often larger than the earth's.** It turns with the board, and the earth's does not. So the library keeps the least and the most that it saw of each axis, whose middle is the board's own field, and answers once all three have spread as far as the earth's field makes them. Every later turn improves it. The makers have a game for that, which begins at the first question and holds the program until it is won [A2]. Here it is an answer, and the program says what it likes meanwhile.

The heading is that of the board as it is held, flat or not, by the direction down that the other sensor gives. Values are kept for the next start by section 42's store in a later step: what is learned depends on what stands beside the board.

## The brightness of the room

**An LED that is not driven is a poor light cell.** The makers charge the LEDs of a row backwards, let go of the row, and measure how soon light has emptied it, for 11 ms in each picture [A2]. It takes the row's pad and all columns, in the dark.

**Only the process that lights the rows can do it**, since it holds these pins. `ROW1` is an entry of a second kind too, `Light.row`: an output as before, whose row can be asked how soon it empties. The kind reaches that one pad. The columns stay that process's own outputs, and it is the one that sets them before it asks. `Grid.scanWithLight` takes its first row as a `Light.row`, and is `Grid.scan` in everything else.

`Grid.light (screen, self)` asks that process and waits for its answer, by a reply target of section 12, so its caller has a mailbox of numbers. The process measures between two pictures and answers a number from 0, dark, to 255. A picture is then 6 ms later, once for each question and not once for each picture. A process that runs `Grid.scan` cannot measure, and the answer is `NONE`.

The number has no unit, and which one is a room in the evening has to be tried. It is the least certain and the least asked for of the six, so it is the last, and the one to leave out if something has to be.

## What goes with what

| Together | |
|---|---|
| The microphone and the LEDs, the speaker, the radio, Bluetooth, touch | Yes. Each has a block of its own. A recording of what the speaker plays is a recording of that |
| The microphone and a voltage on a contact | No, for now: one converter. Refused at the load, with both names |
| The speaker for sounds and a wave on `P2`, or the speaker for tones | No: one unit of the chip (section 36). Refused at the load, with both names |
| `RADIO` and `BLUETOOTH` | No: never in one firmware |
| Texts to MakeCode and voice messages in one program | No: one radio, two kinds of packet |
| A touch on a ring and anything else on it | No: one pad |
| Light and the LEDs | Only so: it is the LEDs' process that measures |

None of the six takes a timer of the chip, of which the console, the serial line and the radio's controller have all five (section 36).

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A later holder gets no sample, loudness or block from before its start | Each is the place's, and the reset empties them before the device answers again | A run that ends behind the reset | The scripted port: an end while a run is written, while a block is encoded and inside a take |
| The microphone has no supply without its light | The board's wiring | An entry for the pad 0.20 | A check of the table: no entry names the pad |
| At the end of a holder the microphone rests | The kind has no end that goes on | A port that stops the converter and leaves the supply | The kind's conformance cases, a fault in the middle of a recording among them |
| Every sample between two moments is in a block or in one loss | One writer, one reader, a run encoded once | A room that wraps | The scripted port, late at each point, against a plain count |
| No more of a packet is written or read than its kind has: 32 bytes, or 250 of a voice message | The chip's bound, and the length byte judged before it is used | A length byte believed: it can say 255, and MakeCode's says 35 | A scripted radio with every length, and MakeCode's own packet |
| A full room stops the receiver, and a reset starts it with an empty one | A take and a reset are all that start it | A handler that starts it again; a reset that empties a full room and leaves the receiver off | The flood's test: the handler's count stands still; a holder's end with a full room, behind which the next one hears |
| A message from the air takes no more heap and no more time than the program's own bound, and without one a call ends after eight packets | A place within the bound is kept once; the time from the first is looked at with each block; what is dropped is counted | A list as long as a packet's count; a bound in samples, which short blocks never reach; a wait that each block begins anew | A parrot in software: every count and number, short blocks, a slow sender, a fast one with no first block, two at once, blocks doubled, left out and out of order |
| A codec reads and writes its own block alone, for any bytes | Its checks; the one count is the block's length | A step index taken as it came | The fuzz target |

## Failure handling

- **No microphone answers**, since none can: silence is the lowest figure. A recording of a dead one is silence.
- **A process that is late for longer than its free room lasts** loses samples. The recording is shorter by them, `take` says how many, and `record` says it with a line of the log.
- **A message that is lost** is told to nobody. Whoever needs an answer sends one.
- **The chip's check of a packet can be wrong.** An erratum of every revision says that a good packet may be reported as a bad one, with the very settings that the makers use [H89, 245]. Whether it happens here is the first thing to count on the board. If it does, the driver computes the check itself for a packet of 32 bytes that the chip refused, within the bound above. A packet of a voice message leaves the address out of its check, which the erratum does not touch.
- **A sensor of the compass that fails** gives `NONE`, and is started again as `lsm303agr` does it.

## Security

**The microphone.** Whoever loads a program can listen, and the light says so, by wiring and not by promise. No firmware of ours uses the microphone by itself. What was recorded leaves the board only if the program sends it. No later holder is lent anything of it, though its bytes stay in RAM until something else is written there, as all of an ended process's do. A room has ears of its own: a speaker that still finishes the last holder's sound is heard by the next one's microphone.

**The radio has no secret.** Everybody in range hears every message, and can send any, under any group. The group is a house number and no lock. So:

- a message is a stranger's text: it is held to 32 bytes, and a voice to the rules of "On the air", each form is checked for its length before a byte of it is used, a name or a text that is not UTF-8 is `Other`, no form is taken for a sender's name, and on its way to a terminal it passes the log's escaping as every text does;
- no message is ever acted on by the library: none of the makers' remote events is taken, no program is loaded by it, and nothing is answered by itself;
- a program must not open a door for a text. The page says it, with an old message that is sent again as the reason why a secret word does not help.

Nothing wireless in 0.1 has a key. A program's Bluetooth is as open: it pairs with nobody and encrypts nothing (section 31, "Security"). What must be safe from a stranger does not hang on either.

**What is sent is the makers' own signal**, at 1 Mbit a second, at their default power and no more than their highest, on their channels. A text is their packet too. A voice message is not: its packets are eight times as long, and they take a quarter of the air for a second. What their approvals of the radio cover was not read, since no page of theirs that was found has them (tracker `makers_radio_approval`).

**Recorded blocks** are judged above, as any bytes that a program can make.

## Verification

Each part on a host by its kind's conformance cases over a scripted port, in the evaluator and compiled, and then on the board:

| Part | On the board | Seed that must fail |
|---|---|---|
| Loudness | A tone from a computer at three distances gives figures that fall by 6 for each doubling; a clap among talk is heard as one by the lamp's program; the light is dark before and behind | A figure of the latest run and not the loudest |
| Radio | The three proofs above; the Dongle sends without a pause for a minute, good packets and then only ones with a wrong check, and the LEDs keep their rows within 4 ms while the program still takes messages and its timer's | A length byte believed; a receiver that stays on |
| Touch | Each pad by a finger a hundred times, none missed and none added in an hour, on a cable and on a battery, beside Bluetooth | The longest of three looks |
| Compass | Eight directions against a compass, flat and tilted by 30 degrees | The middle left at 0 |
| Recording | A sentence is understood by a person who did not say it; as many seconds as the build says, beside the LEDs' process, with a collection forced in each second, lose no sample | A room of one block |
| Voice messages | Through the parrot: a sentence of four seconds is understood; the same with every tenth block left out; the message is there within 1.5 s; a stranger's endless message ends at its bound | A wait that each block begins anew |
| Light | A hand over the board, a lamp and a window give three figures in order; the LEDs are seen not to flicker | The columns left low |

## Costs

Computed from this design; nothing was measured. The codec's own figures are not in it: they are beside its code, and its test holds them.

| What | Cost |
|---|---|
| Arena, for a program with a microphone | About 3,600 bytes: a room of eight blocks, the samples of one, and two runs of the converter at four times the port's rate |
| Arena, for one with a speaker for sounds | Section 49's 5,180 bytes |
| Arena, for the radio | About 700 bytes: eight packets in, four out, a run of each |
| Arena, for the radio of voice messages | About 2,700 bytes: eight packets in, two out |
| A voice message of four seconds | 133 packets, 19,200 bytes of heap on each board, 0.15 s on the air in 1.1 s |
| Arena, for a touched pad, a compass | A few words; 88 bytes for each part on the bus |
| A second of recording | 33 blocks, 66 copies of a block there and back, 125 handlers |
| A message | One copy by the handler, one into the heap; at most 0.33 ms on the air, and the radio's turn to sending and back |
| A program that names none of it | 0 bytes of arena. The firmware's flash grows by the drivers' code |

## Size, order and what can be cut

| | Part | Size | Why there |
|---|---|---|---|
| 1 | Loudness | Two rows, M each | The owner's wish, and the base of recording |
| 2 | Radio | Three rows: M, M, S | The owner's decision; waits for nothing |
| 3 | Logo and rings | One row, M | A third button, in every second project |
| 4 | Compass | One row, S | A library alone |
| 5 | Recorded speech | Three rows, M each, behind the codec | By far the largest: the loudspeaker's port, the codec both ways, the library |
| 6 | Voice messages | Three rows: M, S, M | The showpiece; needs 1, 2 and 5 and adds two functions, a kind and a page |
| 7 | Light | One row, M | The least certain |

**Recorded speech is as large as the next two together**, and it is the only one with an open choice. It stands behind the four so that it holds none of them up, and not because it matters less.

What can be cut without a beginner missing it, in this order: the light; the touch of the rings, which leaves the logo; `sendNamed`; the compass. The radio and the voice messages are not to be cut, by the owner's decision, and with them what they stand on.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| The codec | IMA ADPCM in the WAV form's blocks | *One of our own*: a third more seconds of as clear a voice, in a form that nobody else reads. *GSM 06.10, LC3, Opus*: more seconds for 12 to 160 KB of code; each can follow behind the seam |
| Loudness, or a stream of samples for the program to judge | Loudness | *Samples*: 16,000 a second through a program, for a figure that the driver has beside its work. A program that wants the samples asks later |
| A clap as an event of the driver | `waitFor`, in the library | *A threshold in the kind*: a parameter, a state and a signal, for a loop of three lines. What is a clap and what an echo the driver knows no better |
| Loudness from 0 to 255 | Decibels | Numbers of the makers' lessons would carry over, and mean something else on the next board |
| A kind for touch | Its own | *A `Pin.input` that reads low*: one word fewer in a program, and a kind whose promises, that it drives nothing and rests between reads, this pad breaks |
| A voltage read in the middle of a run | Refused together | See "The microphone" |
| The messages as the mail of a process | `heard`, and a watch | *A process that receives for the program and sends on*: each message copied twice more, a heap and a stack for it, and a mailbox that fills |
| A voice in long packets or in the makers' | Long ones, at an address of ours | See "On the air" |
| A lost block | Silence | *Asked for again*: a way back, and a memory of it on both sides. *The block before it once more*: a buzz where two are lost |
| ESP-NOW, or Bluetooth's advertisements, as the way between boards | The makers' packet | Nobody's micro:bit speaks the one, and the other is 31 bytes in every second with a radio that is busy |
| A driver for the LEDs that also measures light | The row's second kind | It is the owner's decision that the base is the pads (section 36) |

## Risks and open questions

1. **Nothing of it was heard, felt or sent.** Each part's first row ends on the board.
2. **Whether sixteen seconds are enough**, and a telephone's width clear enough from this loudspeaker. A denser standard is measured for that (tracker `codec_denser_standard`).
3. **How loud a voice is** behind a fixed factor, from half a meter and from a hand's width.
4. **The loudspeaker** gives little below a kilohertz. A voice may be thin.
5. **The words of a program** are the owner's to accept: those of the six libraries, the entries `MICROPHONE`, `RADIO`, `LOGO` and `TOUCH0` to `TOUCH2`, `Touch.down`, and decibels (tracker `microbit_words_of_the_parts`).
6. **The chip's wrong check of a packet**, above (tracker `makers_radio_check_erratum`).
