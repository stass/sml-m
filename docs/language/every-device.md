# Every device

Every kind of device that a board has for a program: what you can do with it, each answer that it may give, and the page
that shows it at work. This page is for looking things up. How to wire a first part is shown in [A
button](../guide/4-a-button.md) and [A sensor](../guide/6-a-sensor.md).

| Piece | For |
|---|---|
| [What holds for every device](#what-holds-for-every-device) | How a program gets one, waits for it, and is stopped by it |
| [Pins](#pins) | `Pin.output`, `Pin.input`: on or off, high or low |
| [Waves](#waves) | `Pwm.output`: the brightness of an LED, a servo, a tone |
| [Voltages](#voltages) | `Analog.input`: a knob, a sensor that gives a voltage |
| [A speaker](#a-speaker) | `Samples.output`: sound, sample by sample |
| [A microphone](#a-microphone) | `Samples.input`: how loud it is, and recorded speech |
| [Messages from board to board](#messages-from-board-to-board) | `Packet.messages`: what boards say to each other by Bluetooth |
| [Timed pulses](#timed-pulses) | `Pulse.line`: a distance sensor, a DHT22 |
| [Parts on two wires](#parts-on-two-wires) | `I2c.device`: most sensors, small screens |
| [Parts on an SPI bus](#parts-on-an-spi-bus) | `Spi.device`: converters, screens |
| [Serial lines](#serial-lines) | `Stream.reader`, `Stream.writer`: a GPS module, another board |
| [Color LEDs](#color-leds) | `ColorLed.strip`: a strip, a panel, the board's own |
| [Every function of `Color`](#every-function-of-color) | The colors for them |
| [LEDs in rows and columns](#leds-in-rows-and-columns) | The 25 LEDs of a micro:bit |
| [A row that measures light](#a-row-that-measures-light) | `Light.row`: the first row of those LEDs |
| [The temperature of the chip](#the-temperature-of-the-chip) | `Temperature.sensor` |
| [A pad that feels a finger](#a-pad-that-feels-a-finger) | `Touch.pad`: the logo and the rings of a micro:bit |
| [A number that stays without power](#a-number-that-stays-without-power) | `Store.number`: a best score, a setting |
| [Bytes that stay without power](#bytes-that-stay-without-power) | `Store.bytes`: a color, two numbers that belong together |
| [Every function of `Bluetooth`](#every-function-of-bluetooth) | Values that a phone reads and writes |
| [What the compiler refuses](#what-the-compiler-refuses) | What to write in its place |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`. Put the project file that stands in front of the example there, and the example into
`try.sml`, in the place of all that is there. Join the part, and type `smlm run`. Each line that a program says comes
behind `main:`, the name of the process, which this page leaves out.

**The examples were run beside made-up parts, not on a board.** So their numbers are those of the made-up parts: a knob
that is turned up step by step, a motion sensor, a GPS module that ends. Yours says what your parts do. The pins are
those of a Raspberry Pi Pico, and `row1` is of a micro:bit V2. On another board take the names that are printed there.

The rows of the tables name these devices. Each stands with its line under `[devices]`:

| In the rows | Its line in the project file | Its type |
|---|---|---|
| `led` | `led = "GP15"` | `Pin.output` |
| `button` | `button = { at = "GP14", pull = "up" }` | `Pin.input` |
| `lamp` | `lamp = "GP16"` | `Pwm.output` |
| `knob` | `knob = "A0"` | `Analog.input` |
| `sonar` | `sonar = { at = "PULSES", line = "GP12", trigger = "GP13" }` | `Pulse.line` |
| `sensor` | `sensor = { at = "I2C", address = 0x68 }` | `I2c.device` |
| `converter` | `converter = { at = "SPI", select = "GP17" }` | `Spi.device` |
| `gps` | `gps = "GP9"` | `Stream.reader` |
| `modem` | `modem = "GP8"` | `Stream.writer` |
| `strip` | `strip = { at = "GP22", pixels = 4 }` | `ColorLed.strip` |
| `chip` | `chip = "TEMPERATURE"` | `Temperature.sensor` |
| `row1` | `row1 = "ROW1"` | `Light.row` |

To try a row, put it into this program, in the place of what stands behind `case`, with its device in the first line:

```toml
[devices]
lamp = "GP16"
```

```sml
fun main {lamp : Pwm.output} =
  case Pwm.set (lamp, 1000000, 250000) of
    Ok () => Log.line "as expected"
  | _ => Log.line "something else"
```

```text
as expected
```

## What holds for every device

- **A program is handed its devices.** The project file says which pin or part each one is, and `main` takes them by the
  same names, in `{ }`, each with its type. A process with a mailbox takes a pair of the two,
  `({led : Pin.output}, self)`.
- One process has a device, and nobody else can use it. A device cannot be sent, or handed to a process that
  `Process.spawn` starts.
- **No operation waits.** One that takes time, such as a question to a sensor, has two halves. The first begins it, and
  gives `Busy` where that cannot be now. The second takes the outcome, and gives `Empty` while there is none.
- **To wait, watch the device.** `Process.watch (device, self, message)` puts the message into the mailbox once at the
  start, and then whenever the device is worth another look. [Watching a device](processes.md#watching-a-device) has the
  rules.
- Where an operation lends bytes, your function gets them as `reply` or `input`, or gets a writer for bytes to send. It
  has them until it returns and must not wait meanwhile. [Bytes](bytes.md) shows how to read and to write them.
- `end` in the line of a device says what becomes of it when its process ends. The sections name the words, the one that
  holds without an `end` first. [What a pin does when your app ends](when-your-app-ends.md) says more.
- **Boards** at the end of a section says which boards have the device. The Alif DevKit is not named there: it has pins
  and nothing else.

**An answer never stops a program.** What a part or a wire does wrong comes as an `Err`, or as an odd number. Only these
stop the process, and each is a mistake in the program or in its project file:

- the function of `Stream.take` says that it used more bytes than it got, or fewer than none (`Bounds`);
- `scratch_bytes` in the project file is too small for an operation that lends bytes, or for `Bluetooth.write` or
  `Bluetooth.advertise` (`RegionLimit`). The usual 1024 are enough for one at a time;
- a `Process.watch` finds no free [registration](processes.md#the-figures-of-a-process) (`Quota`). When you write none,
  there is one for each device that the process watches.

And of course your own function in an operation can stop it, as any function can, and so can a lack of memory. Here
`listen` uses one byte too many, and `main` is told how it ended:

```toml
[devices]
gps = "GP9"

[[process]]
entry = "main"

[[process]]
entry = "listen"
```

```sml
fun listen ({gps : Stream.reader}, self : unit Process.mailbox) =
  ( Process.receive self
  ; ignore (Stream.take (gps, fn input => Bytes.length input + 1)) )

fun main ((), self : int Process.mailbox) =
  ( Process.monitor (valOf (Service.whereis Services.listen), self, 1)
  ; Service.send (Services.listen, ())
  ; case Process.receiveFrom self of
      {origin = Process.Monitor {ended = Process.Bounds, ...}, ...} => Log.line "it went past the end"
    | _ => Log.line "something else" )
```

```text
it went past the end
```

## Pins

| You write | It gives | What it does |
|---|---|---|
| `Pin.set (led, true)` | `()` | Drives the pin high, and with `false` low |
| `Pin.read button` | `true` | `true` while the pin is high. With `pull = "up"` that is a button that nobody presses |
| `Pin.set (led, not (Pin.read button))` | `()` | Lights the LED while the button is pressed |

- Neither can fail. Until the first `Pin.set` the board does not drive the pin.
- An input needs a `pull` in its line: `"up"`, `"down"` or `"none"`. It says what the pin reads while nothing holds it.
  [Some pins](buttons.md#which-boards) do not take all three.
- A watch of an input tells that the pin is no longer as `Pin.read` last said. It does not tell how often it changed. A
  watch of an output gives its first message and no other, and so does one of an input at `P2.06` to `P2.10` of the
  nRF54L15-PDK: read those at the ticks of a timer.
- When its process ends, an output is let go (`"release"`), or is driven `"low"` or `"high"`, or stays as it is
  (`"hold"`). An input has `"release"` alone. A board can refuse a word for a pin of its own: the T-Deck's
  `SCREEN_DC` takes `"hold"` alone, and its `BACKLIGHT` `"low"`.
- **Boards:** all have pins of both types. On a T-Deck the inputs are its trackball, and the outputs belong to its
  screen.

**Lessons:** [Reading a button](buttons.md), [What a pin does when your app ends](when-your-app-ends.md), [The first
blink](../guide/1-first-blink.md).

## Waves

`Pwm.set (lamp, period, high)` makes a wave that goes on by itself: the pin is high for `high` nanoseconds of each
`period`. A thousandth of a second is 1000000 nanoseconds.

| You write | It gives | What it does |
|---|---|---|
| `Pwm.set (lamp, 1000000, 250000)` | `Ok ()` | High for a quarter of the time: an LED at a quarter of its light |
| `Pwm.set (lamp, 1000000, 0)` | `Ok ()` | Low all the time |
| `Pwm.set (lamp, 1000000, 1000000)` | `Ok ()` | High all the time |
| `Pwm.set (lamp, 20000000, 1500000)` | `Ok ()` | What a servo takes for its middle |
| `Pwm.set (lamp, 1000000, 1000001)` | `Err Pwm.Set.Range` | `high` is more than the period |
| `Pwm.set (lamp, 1000000, ~1)` | `Err Pwm.Set.Range` | `high` is below 0 |
| `Pwm.set (lamp, 100, 50)` | `Err Pwm.Set.Range` | The period is too short |

| Answer | What it says |
|---|---|
| `Ok ()` | The wave begins when the old one's period is over |
| `Err Pwm.Set.Range` | The board cannot make this wave. The old one goes on |

- The boards make periods from 1000 nanoseconds up to 133 thousandths of a second on a Pico, a KB2040 and a Feather, up
  to 111 on a Pico 2, and up to 262 on the micro:bit V2, the Dongle and the nRF54L15-PDK. A `high` so near to 0 or to the period that the
  board would have to round it there gives `Range` too.
- Until the first `Pwm.set` the pin is not driven. The words for `end` are those of an output pin.
- A watch gives its first message and no other.
- **Boards:** the Pico and Pico W, the KB2040 and the Feather RP2040 DVI on their pins, and the Pico and the Feather on
  their `LED`; the Dongle on its color light, `LD2R`, `LD2G` and `LD2B`; the nRF54L15-PDK on `LED1` and `LED3`;
  the micro:bit V2 on its rings `P0`, `P1` and `P2` and, for notes, on its own `SPEAKER`, where nobody has tried them yet. The Pico
  2 has them where the Pico has; a test measured them there, and no light, servo or buzzer was tried. The Interstate 75 W
  and the T-Deck have none.
- Some pins share one counter, and only one of them has a wave at a time. `smlm run` refuses a second. A Pico and a
  Pico 2 make eight waves at once: [which pins share one](../pico2.md#each-pin).

**Lessons:** [Playing a tune](tones.md), [Servos, motors and a robot](motors.md).

## Voltages

Each call measures once.

| You write | It gives | What it does |
|---|---|---|
| `Analog.read knob` | `0` | The voltage from 0 at ground to 65535 at the board's supply: 3.3 V, 1.8 V on the nRF54L15-PDK, and less than 3.3 V on a micro:bit with batteries |
| `Analog.microvolts knob` | `0` | The voltage in millionths of a volt. 1650000 is 1.65 V |

```toml
[devices]
knob = "A0"
```

```sml
fun percent knob = Analog.read knob * 100 div 65535

fun main {knob : Analog.input} =
  List.app (fn _ => Log.line (Int.toString (percent knob) ^ " %")) [1, 2, 3, 4, 5]
```

```text
0 %
0 %
16 %
16 %
33 %
```

- Neither can fail. A converter that is broken reads as 0.
- There is nothing to watch: measure at the ticks of a timer.
- `end` has the word `"release"` alone.
- **Boards:** the Pico and Pico W, the KB2040, the Feather RP2040 DVI, the nRF54L15-PDK on `P1.12`, and the
  micro:bit V2 on `P0`, `P1`, `P2`, `P3`, `P4` and `P10`, where nobody has tried one yet. The Pico 2 has the Pico's; a test
  measured them there, and no knob was tried. The Interstate 75 W, the Dongle and the T-Deck have none.

**Lesson:** [Reading a voltage](analog.md).

## A speaker

A `Samples.output` plays samples, 16,000 in a second. A sample is one byte by the telephone's law (G.711, µ-law): 255 is
silence, 128 is the highest level and 0 the lowest. The device has room for eight blocks of up to 512 samples, a quarter
of a second in all.

- `Samples.send (speaker, write)` gives `write` the room of one block. What it wrote plays behind what was sent before. It
  is `Err Samples.Send.Busy` while no block is free.
- `Samples.sendRecorded (speaker, write)` does the same for one block of recorded speech, as a [microphone](#a-microphone)
  gives it. Bytes that are no such block are silent and take no time. A block of the microphone's `codec = "gsm"` goes on
  from the one before it, so send a block of no bytes between two recordings, if nothing else stands there.
- `Samples.cut speaker` drops what was sent. Up to 16 thousandths of a second of it are still heard.
- `Samples.over speaker` is `Ok n` when all that was sent has been heard and the speaker is silent, and
  `Err Samples.Over.Busy` until then. `n` counts the gaps since the last `Samples.cut`: how often the speaker had nothing to
  play and more came behind it.

Each of them is `Busy` too, `Samples.cut` as `Err Samples.Cut.Busy`, while the sound of the process before this one comes
to its end. A watch tells when to ask again.

- **A program that is late is heard as silence**, never as a buzz. The sound goes on with the next block.
- **Nothing clicks.** The device goes from silence to your first sample and back in small steps of its own.
- When the process ends, what was sent is still played (`"finish"`), or dropped with `end = "cut"`.
- **Boards:** the T-Deck, whose own loudspeaker is `SPEAKER`. To spare it, no level goes beyond a quarter of the highest:
  160 to 255 and 32 to 127 are played as they are, and every other sample as loud as that bound. Recorded speech is made
  softer there, so that no peak of it is cut. The micro:bit V2 too, under
  the same name, with every level as it is and in 500 steps. There `SPEAKER` is a
  `Pwm.output` as well, and a program has one of the two.

**Lesson:** [Sounds from a board's own speaker](sounds.md), with a library that makes the samples.

## A microphone

A `Samples.input` hears how loud it is, and records speech. It rests until the program asks it to listen. Then it measures
how loud each 8 thousandths of a second were.

- `Samples.listen (microphone, 1)` begins to measure, and `Samples.listen (microphone, 0)` rests. What it does already goes
  on. Any other number is `Err Samples.Listen.Range`.
- `Samples.loudness microphone` is `Ok` with the loudest moment since the last such call, in decibels, or
  `Err Samples.Loudness.Empty` where nothing was measured since. That is so at rest, for some hundredths of a second from the
  beginning on, and for up to 8 thousandths behind each answer. A watch tells when there is something again.
- `Samples.record (microphone, 4000)` records for 4,000 thousandths of a second, and then the microphone rests by itself.
  A recording that was still going on is dropped. A number below 0 is `Err Samples.Record.Range`.
- `Samples.take (microphone, use)` lends `use` the oldest block of the recording that was not taken: up to 124 bytes,
  which are 30 thousandths of a second. With `microphone = { at = "MICROPHONE", codec = "gsm" }` it is 65 bytes at the
  most, which are 40: a good twice as much speech in the same memory, a little rougher. To keep it, copy it:
  `Samples.take (microphone, Bytes.copyHeap)`. The microphone has room for eight. `Err Samples.Take.Empty` says that
  the next one is not there yet, and a watch tells when it is. `Err (Samples.Take.Lost n)` says that `n` samples are
  missing here, of 8,000 in a second: nobody took the blocks in time.
  `Err Samples.Take.Over` says that there is no more.

- When the process ends, the microphone rests, and nothing that it heard is left (`"drop"`).
- **Boards:** the micro:bit V2 and the T-Deck, whose own microphone is `MICROPHONE`. A T-Deck Plus recorded a person's voice
  and played it; nobody has asked either board for a loudness yet. On the micro:bit a light beside it is on while it listens. On the T-Deck nothing is, so have your program say it on the screen.
  A program on the micro:bit that has it cannot measure a voltage with `Analog.input` too: both need one part of the chip, and
  `smlm run` says so.

**Lessons:** [How loud it is](microphone.md) and [Record what you say](recording.md), with a library that waits for you.

## Messages from board to board

A `Packet.messages` says whole messages to every board of a group that listens, and hears theirs. Nobody confirms one. Its
line states the group, from 0 to 255, which is 0 where it states none: `radio = { at = "RADIO", group = 7 }`.

A message is bytes: its form, and behind it what the form has. The forms are 1, a text in UTF-8 of up to 124 bytes; 2, an
`int`, four bytes with the low one first; and 3, such a number and behind it its name, of up to 32 bytes.

- `Packet.send (radio, fn room => Buffer.buildInto (room, <<1:u8, text:bytes>>))` sends one. It is `Err Packet.Send.Busy`
  while two are on their way. What is none of the forms is not sent.
- `Packet.take (radio, fn message => ...)` lends the oldest that came to the function, or is `Err Packet.Take.Empty`. Eight
  wait at the most, and what comes while they do may be lost. Anybody can send anything, so a text may be none: ask
  `String.fromBytes`.
- A watch tells of a message that came, and of room behind a `Busy`.
- When the process ends, what it sent still goes out, and what came and was not taken is gone (`"drain"`).
- **Boards:** the micro:bit V2, the nRF52840 Dongle and the nRF54L15-PDK, as `RADIO`.
  No board has run a program with it yet.

**Lesson:** [Messages from board to board](radio.md), with a library that makes the bytes.

## Voices from board to board

A `Packet.voice` sends recorded speech to every board of a group that listens, and hears theirs: a message of up to 255
blocks, each a packet of its own. Its line states the group as that of messages does, and a program may have one of each:
`voice = { at = "RADIO", group = 7 }`.

A block is bytes: the number of its message, four bytes with the low one first; the group; which part of the message it is,
from 0 on; of how many; 4; and behind them the block, up to 124 bytes, as `Samples.take` lends it.

- `Packet.sendBlock (voice, fn room => Buffer.buildInto (room, <<number:u32le, 0:u8, part:u8, parts:u8, 4:u8, block:bytes>>))`
  sends one, once. It is `Err Packet.SendBlock.Busy` while two are on their way. Draw the number by chance
  (`Random.below`), another one for each message. The radio puts your group where the 0 is. What is no block is not sent.
- `Packet.takeBlock (voice, fn block => ...)` lends the oldest block that came to the function, or is
  `Err Packet.TakeBlock.Empty`. Eight wait at the most, one that is said twice comes twice, and anybody can send anything.
- `Packet.dropVoice (voice, number)` says that a message is over for you: no more blocks of it come.
- A watch tells of a block that came, and of room behind a `Busy`.
- When the process ends, what it sent still goes out, and what came and was not taken is gone (`"drain"`).
- **Boards:** those of messages, as `RADIO`. Nobody has tried it on a board yet.

**Lesson:** [Your voice on the other board](voice.md), with a library that puts the blocks together.

## Timed pulses

`Pulse.exchange (sonar, pulse, count)` sends one pulse of so many millionths of a second, and has the board write down
how long the line then stays low, high, low and so on, up to `count` times. `Pulse.answer (sonar, f)` hands these times
to your function.

| You write | It gives | What it does |
|---|---|---|
| `Pulse.exchange (sonar, 10, 2)` | `Ok ()` | A pulse of 10 millionths of a second, and two times back |
| `(Pulse.exchange (sonar, 10, 2); Pulse.exchange (sonar, 10, 2))` | `Err Pulse.Exchange.Busy` | The first one is not taken yet |
| `Pulse.exchange (sonar, 65532, 2)` | `Err Pulse.Exchange.Range` | The pulse is longer than 65531, or below 0 |
| `Pulse.exchange (sonar, 10, 85)` | `Err Pulse.Exchange.Range` | More than 84 times, or fewer than none |
| `Pulse.answer (sonar, fn reply => Bytes.length reply)` | `Err Pulse.Answer.Empty` | Nothing was asked |

`Pulse.exchange` answers:

| Answer | What it says |
|---|---|
| `Ok ()` | The board has taken it on. It is not done yet |
| `Err Pulse.Exchange.Busy` | The last one is not over, or its answer was not taken |
| `Err Pulse.Exchange.Range` | The pulse or the count is out of its range. Nothing was sent |

And `Pulse.answer`:

| Answer | What it says |
|---|---|
| `Ok result` | There was an answer. `result` is what your function gave for it |
| `Err Pulse.Answer.Empty` | There is none yet |
| `Err Pulse.Answer.Lost` | The board could not write down the times. The pulse was sent |

Each time is two bytes, the low one first. This is an HC-SR04, whose second time is that of the echo:

```toml
[devices]
sonar = { at = "PULSES", line = "GP12", trigger = "GP13" }
```

```sml
fun echo (reply : bytes) =
  case reply of
    <<_:u16le, high:u16le>> => SOME (U16.toInt high)
  | _ => NONE

fun answer (sonar, self) =
  case (Process.receive self; Pulse.answer (sonar, echo)) of
    Err Pulse.Answer.Empty => answer (sonar, self)
  | outcome => outcome

fun main ({sonar : Pulse.line}, self) =
  ( Process.watch (sonar, self, ())
  ; case Pulse.exchange (sonar, 10, 2) of
      Err _ => Log.line "not asked"
    | Ok () =>
        case answer (sonar, self) of
          Ok (SOME time) => Log.line (Int.toString time)
        | _ => Log.line "no echo" )
```

```text
5800
```

- **A part that is not there is no error.** Its answer has other times, or fewer.
- A first time of 0 says that the line was high when the pulse began. A pulse of 0 sends none, and the board only
  listens.
- The line of a part on one wire, such as a DHT22, has no `trigger`. The pulse then pulls the line itself low.
- When the process ends, a pulse that has begun is finished (`"finish"`, the one word of `end`).
- **Boards:** all but the T-Deck.

**Lessons:** [Measuring a distance](distance.md), and [Temperature and humidity](climate.md) for a DHT22 or a DHT11.
Their libraries do all of this in one call.

## Parts on two wires

`I2c.exchange (sensor, count, write)` sends the bytes that `write` puts into its writer, and asks for `count` bytes
back. `I2c.answer (sensor, read)` hands the bytes that came to `read`.

| You write | It gives | What it does |
|---|---|---|
| `I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>))` | `Ok ()` | Sends one byte and asks for one |
| `(I2c.exchange (sensor, 0, fn w => Buffer.buildInto (w, <<0x6B:u8, 1:u8>>)); I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>)))` | `Err I2c.Exchange.Busy` | The first answer is not taken yet, though it has no bytes |
| `I2c.exchange (sensor, 100, fn w => Buffer.buildInto (w, <<0x75:u8>>))` | `Err I2c.Exchange.TooLarge` | More is asked for than the board has room for |
| `I2c.exchange (sensor, 1, fn w => Err "nothing to ask")` | `Err (I2c.Exchange.Callback "nothing to ask")` | `write` gave an `Err`, so nothing was sent |
| `I2c.answer (sensor, fn reply => Bytes.length reply)` | `Err I2c.Answer.Empty` | Nothing was asked |

`I2c.exchange` answers:

| Answer | What it says |
|---|---|
| `Ok ()` | The board has taken it on. It is not done yet |
| `Err I2c.Exchange.Busy` | The last one is not over, or its answer was not taken |
| `Err I2c.Exchange.TooLarge` | `count` is more than the board has room for, or below 0 |
| `Err I2c.Exchange.Unavailable` | The two wires are stuck. To wait does not help |
| `Err (I2c.Exchange.Callback why)` | `write` gave `Err why`, such as `Buffer.TooLarge` for bytes that found no room. Nothing was sent |

And `I2c.answer`:

| Answer | What it says |
|---|---|
| `Ok result` | All the bytes came. `result` is what `read` gave for them |
| `Err I2c.Answer.Empty` | There is no answer yet |
| `Err I2c.Answer.NoAnswer` | No part has this address, or it did not take a byte |
| `Err I2c.Answer.Timeout` | The part took too long. What it did, nobody knows |
| `Err I2c.Answer.Unavailable` | The wires failed. What the part did, nobody knows |

This asks a motion sensor, an MPU6050, for its name:

```toml
[devices]
sensor = { at = "I2C", address = 0x68 }
```

```sml
fun name (reply : bytes) = case reply of <<it:u8>> => U8.toInt it | _ => 0

fun answer (sensor, self) =
  case (Process.receive self; I2c.answer (sensor, name)) of
    Err I2c.Answer.Empty => answer (sensor, self)
  | outcome => outcome

fun main ({sensor : I2c.device}, self) =
  ( Process.watch (sensor, self, ())
  ; case I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>)) of
      Err _ => Log.line "not asked"
    | Ok () =>
        case answer (sensor, self) of
          Ok it => Log.line (Int.toString it)
        | Err I2c.Answer.NoAnswer => Log.line "no part has this address"
        | Err _ => Log.line "the wires fail" )
```

```text
104
```

- The room is 32 bytes each way, and 8 on a T-Deck.
- The line has the part's `address`, from 0x08 to 0x77, and may have its `speed`, 100000 or 400000. The buses
  inside a board, and `I2C` of the Feather, run at 100000 alone.
- When the process ends, what it asked is given up (`"cancel"`, the one word of `end`).
- **Boards:** the Pico and Pico W, the Pico 2, the KB2040, the Feather RP2040 DVI and the micro:bit V2. The T-Deck has
  one inside the board alone. The Interstate 75 W, the Dongle and the nRF54L15-PDK have none.

**Lessons:** [Sensors on two wires](i2c.md), with a library that asks in one call; [screens](screens.md),
[air](climate.md), [light](light.md), [a clock](clock.md), [a keyboard](keyboard.md).

## Parts on an SPI bus

`Spi.exchange (converter, count, write)` sends the bytes of `write`, and then reads `count` bytes.
`Spi.answer (converter, read)` hands them to `read`.

| You write | It gives | What it does |
|---|---|---|
| `Spi.exchange (converter, 2, fn w => Buffer.buildInto (w, <<0x18:u8>>))` | `Ok ()` | Sends one byte and reads two |
| `Spi.exchange (converter, 1000, fn w => Buffer.buildInto (w, <<0x18:u8>>))` | `Err Spi.Exchange.TooLarge` | More is asked for than the board has room for |
| `Spi.answer (converter, fn reply => Bytes.length reply)` | `Err Spi.Answer.Empty` | Nothing was asked |

`Spi.exchange` answers:

| Answer | What it says |
|---|---|
| `Ok ()` | The board has taken it on. It is not done yet |
| `Err Spi.Exchange.Busy` | The last one is not over, or its answer was not taken |
| `Err Spi.Exchange.TooLarge` | `count` is more than the board has room for, or below 0 |
| `Err (Spi.Exchange.Callback why)` | `write` gave `Err why`. Nothing was sent |

And `Spi.answer`:

| Answer | What it says |
|---|---|
| `Ok result` | It is done. `result` is what `read` gave for the bytes |
| `Err Spi.Answer.Empty` | There is no answer yet |
| `Err Spi.Answer.Unavailable` | The board's own hardware failed. What reached the part, nobody knows |

This reads the first input of an MCP3008, a converter for voltages:

```toml
[devices]
converter = { at = "SPI", select = "GP17" }
```

```sml
fun level (reply : bytes) =
  case reply of <<_:u1, 0:u1, value:u10, _:u4>> => SOME (U16.toInt value) | _ => NONE

fun answer (converter, self) =
  case (Process.receive self; Spi.answer (converter, level)) of
    Err Spi.Answer.Empty => answer (converter, self)
  | outcome => outcome

fun main ({converter : Spi.device}, self) =
  ( Process.watch (converter, self, ())
  ; case Spi.exchange (converter, 2, fn w => Buffer.buildInto (w, <<0x18:u8>>)) of
      Err _ => Log.line "not asked"
    | Ok () =>
        case answer (converter, self) of
          Ok (SOME value) => Log.line (Int.toString value)
        | _ => Log.line "no converter" )
```

```text
0
```

- **A part that is not there is no error.** Its answer is all ones, all zeros or anything else.
- The room is 256 bytes each way.
- The line has the pin of the part's `select`, and may have the fastest `rate` that the part bears, 1000000 where you
  write none, and its `mode`, 0 to 3, which is 0.
- When the process ends, an exchange that has begun is finished (`"finish"`, the one word of `end`).
- **Boards:** the Pico and Pico W, the Pico 2, the KB2040, the Feather RP2040 DVI, the micro:bit V2, the Dongle and the
  nRF54L15-PDK. The T-Deck has one inside the board, for its screen. The Interstate 75 W has none.

**Lessons:** [Parts on an SPI bus](spi.md), [a color screen](screens.md).

## Serial lines

The two directions are two devices. `Stream.take (gps, f)` hands your function all the bytes that have come, and the
function gives the number of those that it used, from the first. The others come again, with what follows.
`Stream.send (modem, write)` sends what `write` puts into its writer, whole or not at all.

| You write | It gives | What it does |
|---|---|---|
| `Stream.room gps > 0` | `true` | `Stream.room` gives the number of bytes that the board keeps for you: the longest message that you ever get in one piece |
| `Stream.send (modem, fn w => Buffer.buildInto (w, <<(String.toBytes "AT"):bytes, 13:u8>>))` | `Ok ()` | Sends three bytes |
| `Stream.send (modem, fn w => Err "nothing to say")` | `Err (Stream.Send.Callback "nothing to say")` | `write` gave an `Err`, so nothing was sent |

`Stream.take` answers:

| Answer | What it says |
|---|---|
| `Ok used` | Your function had bytes, and used so many |
| `Err Stream.Take.Empty` | Nothing has come |
| `Err (Stream.Take.Lost count)` | Here about so many bytes are missing. `count` is a `u32`. The next take has what follows |
| `Err Stream.Take.Closed` | The stream has ended. A line on wires never does |
| `Err Stream.Take.Failed` | It failed, and nothing follows. A line on wires never says so |

And `Stream.send`:

| Answer | What it says |
|---|---|
| `Ok ()` | The board has the bytes and sends them. Whether anybody hears them, nobody says |
| `Err Stream.Send.Busy` | There is no room now. Send again later |
| `Err (Stream.Send.Callback why)` | `write` gave `Err why`, and nothing was sent. `Buffer.TooLarge` and `Buffer.Full` both say that the bytes find no room now. Send again later, unless they are more than the 256 that the boards have room for at the most |
| `Err Stream.Send.Closed` | The stream has ended. A line on wires never does |
| `Err Stream.Send.Failed` | It failed. A line on wires never says so |

This counts what comes. The made-up module loses three bytes on the way and ends, and yours goes on:

```toml
[devices]
gps = "GP9"
```

```sml
fun listen (gps, self) : unit =
  ( Process.receive self
  ; case Stream.take (gps, fn input => Bytes.length input) of
      Ok used => (Log.line (Int.toString used ^ " bytes"); listen (gps, self))
    | Err Stream.Take.Empty => listen (gps, self)
    | Err (Stream.Take.Lost count) => (Log.line (U32.toString count ^ " lost"); listen (gps, self))
    | Err _ => Log.line "the end" )

fun main ({gps : Stream.reader}, self) =
  ( Process.watch (gps, self, ())
  ; listen (gps, self) )
```

```text
7 bytes
7 bytes
5 bytes
3 lost
2 bytes
the end
```

- A message cut in two is no trouble: use none of it, give 0, and it comes again with the rest. If the rest
  is lost, it is dropped too, and `Lost` counts it.
- The room of a reader on the boards is 256 bytes. What comes while it is full is lost.
- A watch of a reader tells of bytes, of a loss and of the end. One of a writer tells of new room.
- The line may have the speed, `baud`, from 300 to 4000000. It is 9600 where you write none.
  The micro:bit V2 and the Dongle make [some speeds alone](serial.md#which-pins-and-which-speeds).
- When the process ends, a writer still sends what it has taken (`"drain"`), or throws it away (`"drop"`). A reader has
  `"drop"` alone.
- **Boards:** the Pico and Pico W, the Pico 2, the KB2040, the Feather RP2040 DVI, the Interstate 75 W, the micro:bit V2
  and the Dongle. The nRF54L15-PDK and the T-Deck have none.

**Lesson:** [A serial line](serial.md).

## Color LEDs

A strip keeps a picture. `ColorLed.set` changes one LED of it and `ColorLed.show` sends the whole picture to the LEDs.

| You write | It gives | What it does |
|---|---|---|
| `ColorLed.length strip` | `4` | How many LEDs the project file says that there are |
| `ColorLed.set (strip, 0, Color.rgb (60, 0, 0))` | `Ok ()` | Makes the first one red, at the next `show` |
| `ColorLed.set (strip, 4, Color.rgb (60, 0, 0))` | `Err ColorLed.Set.Range` | There is no LED 4: the last of four is number 3 |
| `ColorLed.show strip` | `Ok ()` | Sends the picture |
| `(ColorLed.show strip; ColorLed.show strip)` | `Err ColorLed.Show.Busy` | The first picture is still on its way |
| `(ColorLed.show strip; ColorLed.set (strip, 0, Color.rgb (0, 0, 60)))` | `Err ColorLed.Set.Busy` | So the picture cannot change either |

`ColorLed.set` answers:

| Answer | What it says |
|---|---|
| `Ok ()` | The LED has this color in the picture |
| `Err ColorLed.Set.Busy` | The last picture is still on its way. Nothing has changed |
| `Err ColorLed.Set.Range` | There is no LED of this number. Nothing has changed |

And `ColorLed.show`:

| Answer | What it says |
|---|---|
| `Ok ()` | The picture is on its way. Whether an LED got it, nobody says |
| `Err ColorLed.Show.Busy` | The one before is still on its way, and this one is not sent |

- What you do not set keeps its color. At the start all are dark.
- A watch tells, after a `Busy`, that the strip is free again. Without a `Busy` it tells nothing after its first
  message.
- The line has the number of LEDs, `pixels`, which is 1 where you write none, and may have the `order` of the colors.
- When the process ends the strip goes dark (`"off"`), or keeps its picture (`"hold"`).
- **Boards:** the Pico and Pico W, the KB2040 and the Feather RP2040 DVI on their pins, and the last two also have an
  LED of their own, `NEOPIXEL`. The Interstate 75 W has its own, `LED`, alone, and its panel with a test firmware only.
  The Pico 2 takes a strip where the Pico does; a test read the signal back there, and no strip was tried. The
  micro:bit V2, the Dongle, the nRF54L15-PDK and the T-Deck have none. The Dongle's color light is made of three [waves](#waves).

**Lessons:** [Lighting a strip of color LEDs](color-leds.md), with a library that draws in one call and waits by itself;
[When a light shows the wrong colors](color-lights.md); [When a device has something to say](watching.md).

## Every function of `Color`

A color is a `u32` with two digits each for red, green and blue: `0xFF8000` is orange. These make one. None of them
needs an LED, and none stops the program.

| You write | It gives | What it does |
|---|---|---|
| `Color.rgb (255, 128, 0)` | `0xFF8000` | A color of red, green and blue, each from 0 to 255 |
| `Color.rgb (300, ~5, 0)` | `0xFF0000` | A number beyond them counts as 255, one below 0 as 0 |
| `Color.rgbw (0, 0, 0, 255)` | `0xFF000000` | With the white part of an LED that has one. Others pass over it |
| `Color.wheel 0` | `0xFF0000` | A color of the rainbow by its place, from 0 to 255: here red |
| `Color.wheel 85` | `0x00FF00` | A third of the way: green |
| `Color.wheel 170` | `0x0000FF` | Two thirds: blue |
| `Color.wheel 256` | `0xFF0000` | It goes round: 256 is 0 again, and ~1 is 255 |
| `Color.dim (0xFF8000, 128)` | `0x804000` | Each part times 128 of 255, rounded down. White is dimmed too |
| `Color.dim (0xFF8000, 255)` | `0xFF8000` | 255 changes nothing |
| `Color.dim (0xFF8000, 0)` | `0x000000` | 0 is dark. The level is held to 0 to 255 as well |

## LEDs in rows and columns

The 25 LEDs of a micro:bit V2 are no device of their own. They are ten pins of the type `Pin.output`, `ROW1` to `ROW5`
and `COL1` to `COL5`, and an LED is lit while its row is high and its column low. The library `grid` lights them, in a
process of its own that runs `Grid.scan`:

- `Grid.picture ["01010", "11111", "11111", "01110", "00100"]` makes a picture, row by row from the top. With another
  number of rows or of characters, or a character that is neither `0` nor `1`, it stops the program, and the build where
  the picture is made at the top of the program.
- `Grid.show (Services.screen, picture)` shows it until the next one.
- `Grid.scroll (Services.screen, "HELLO!")` moves a text through, and comes back when it is gone.

`show` gives the answers of [`Process.send`](processes.md#sending). `scroll` waits where `show` would say `Full`.

- `Grid.light (Services.screen, self)` is how bright it is, `SOME` of 0 to 255, where that process runs `Grid.scanWithLight`
  in the place of `Grid.scan`, and `NONE` where it does not. `self` is the caller's own mailbox of the type `int`, and
  another message that comes to it before the answer is lost. [How bright it is](light-level.md) has a program.

**Lesson:** [The micro:bit](../microbit.md), with the ten lines of the project file.

## A row that measures light

A `Light.row` is a row of LEDs that also feels how bright it is. Its line has the pin's name alone, `row1 = "ROW1"`. The library
`grid` uses it in `Grid.scanWithLight`; a program of your own can too.

| You write | It gives | What it does |
|---|---|---|
| `Light.set (row1, true)` | `()` | As `Pin.set`: a high row lights the LEDs whose columns are low |
| `Light.measure row1` | `()` | Makes the row low, lets go of it and begins to time it |
| `Light.level row1` | `Err Light.Level.Empty` | The light of the last measurement is `Ok` of 0 to 255. It is `Empty` where nothing was measured, as here, and until the measurement is over, which takes up to 17 thousandths of a second |

- **First set every column high and every other row low.** With a column low the row says 0, as in the dark.
- **Leave some thousandths of a second between two measurements** in a program that feels a finger too. Both have one timer, and no
  touch is felt while light is measured without a pause.
- A level is told once. After it, and after a `set`, the next answer is `Empty` until the next `measure`.
- It has nothing for a watch to tell. When the process ends, nothing drives the row (`"release"`).
- **Boards:** the micro:bit V2, as `ROW1`. One board has measured one room by daylight with it, and nobody more. The same pin is a `Pin.output` too, and a program has one of
  the two.

**Lesson:** [How bright it is](light-level.md).

## The temperature of the chip

| You write | It gives | What it does |
|---|---|---|
| `Temperature.read chip` | `~1250` | Measures once, in thousandths of a degree Celsius: 1.25 degrees below zero |

- It is the temperature of the chip, not of the room, and the chip warms itself.
- It cannot fail. A sensor that does not answer gives ~2147483648, the smallest `int`.
- There is nothing to watch. `end` has the word `"release"` alone.
- On a Pico, a Pico W and a Pico 2 it shows a change and is no room thermometer: it can be many degrees off.
- **Boards:** the Pico and Pico W, the Pico 2, the micro:bit V2, the Dongle and the nRF54L15-PDK. The KB2040, the
  Feather RP2040 DVI, the Interstate 75 W and the T-Deck have none.

**Lesson:** [Reading the chip's temperature](temperature.md).

## A pad that feels a finger

A `Touch.pad` is a bare piece of metal that the board made for a finger. Its line has the pad's name alone, `logo = "LOGO"`.

- `Touch.down logo` is `true` while a finger is there. It cannot fail. The first call begins the looks and is `false`, and so
  is every call until the pad was seen without a finger.
- A watch tells once at the start, and from the first call on at each change of the answer.
- When the process ends, the looks stop, nothing drives the pad, and what was learned of it is forgotten (`"release"`).
- **Boards:** the micro:bit V2, as `LOGO`, `TOUCH0`, `TOUCH1` and `TOUCH2`. Nobody has tried one yet. A ring that is a
  touch is nothing else in the same program, and `smlm run` says so.

**Lesson:** [A touch on the micro:bit](touch.md).

## A number that stays without power

A `Store.number` is a number that the board has again after it was unplugged, and after you changed the program. Its line
stands under `[store]` and says what the number is until your program sets it: `best = 0`.

- `Store.get best` is the number.
- `Store.set (best, 12)` makes it 12. The board writes it down a moment later. A program may set it as often as it
  likes, but then the board writes less often, and the last few changes may be lost when it is unplugged. `smlm run`
  says so, once.

What holds of it:

- **The name keeps it.** The board keeps the number under the name of your project file and its own. Under another name it
  starts anew, and the old number is there again under the old one. Two projects of one name that both have a `best`
  share it.
- **Once it was set, its line no longer counts.** To start anew, set it.
- **A program has at most 17 of them**, and one process no more than 12 devices in all.
- **Boards:** none yet, and a computer keeps nothing between two runs.

## Bytes that stay without power

A `Store.bytes` keeps what no single number says: a color, a short text, two numbers that belong together. Its line says
how many bytes it has at most: `ends = { bytes = 4 }`. Until your program writes some it has none.

- `Store.read ends` gives the bytes as they are now.
- `Store.write (ends, bytes)` puts others in their place, all at once. It answers `Ok ()`, or `Err Store.TooLong` where
  they are more than the line allows; then nothing has changed. `Store.error` is the type of `Store.TooLong`.

```toml
[store]
ends = { bytes = 4 }
```

```sml
fun say ends =
  case Store.read ends of
    <<low:u16, high:u16>> =>
      Log.line (Int.toString (U16.toInt low) ^ " to " ^ Int.toString (U16.toInt high))
  | _ => Log.line "nothing kept yet"

fun main {ends : Store.bytes} =
  ( say ends
  ; ignore (Store.write (ends, Bytes.buildHeap <<120:u16, 3900:u16>>))
  ; say ends )
```

```text
nothing kept yet
120 to 3900
```

The two ends are one value here, so the board never has a new low end beside an old high one. As two `Store.number` they
could come apart, if the board is unplugged between two calls of `Store.set`.

The board keeps bytes under their name, writes them down a moment later, and does so on the same boards as a number. And
these hold of them:

- **The case for other bytes is the one for "nothing yet".** `_` takes no bytes, and any that another program of the same
  name kept there.
- **A shorter line hides longer bytes.** If you write a smaller number of bytes into the line than were kept, the program
  finds none. They come back with the longer line, as long as the program has written no others.
- **All of a program's kept values share 244 bytes.** A number takes 14 of them, and bytes take 10 more than the line
  allows. The compiler tells you when they do not fit.

## Every function of `Bluetooth`

A phone that is connected to the board reads and writes **values** of your program, each a `Bluetooth.characteristic`.
And the board can send a few bytes to whoever listens, by a `Bluetooth.advertisement`. Both have their lines under
`[bluetooth]` and not under `[devices]`.

- `Bluetooth.read value` gives the bytes of the value as they are now, whoever wrote them last. It takes nothing away.
  It gives no bytes where nobody has written and the line has no `first`.
- `Bluetooth.write (value, bytes)` puts others in their place, all at once. Where the line has
  `"notify"`, a phone that asked for it is told of bytes that are not those from before.
- `Bluetooth.count value` gives how often a phone has written since the last `count`. What the program writes does not
  count.
- `Bluetooth.advertise (data, bytes)` changes the bytes that the board sends to all.

`write` and `advertise` answer:

| Answer | What it says |
|---|---|
| `Ok ()` | The board has the bytes. Whether anybody got them, nobody says |
| `Err Bluetooth.TooLong` | They are more than `bytes` in the line allows. Nothing has changed |

`Bluetooth.error` is the type of `Bluetooth.TooLong`. `read` and `count` cannot fail.

```toml
[bluetooth]
name = "My lamp"

[bluetooth.service.lamp]
brightness = { bytes = 1, phone = ["read", "write"], first = [7] }

[bluetooth.advertisement]
reading = { bytes = 2 }
```

```sml
fun told answer =
  case answer of
    Ok () => "the board has it"
  | Err Bluetooth.TooLong => "too long"

fun shown value =
  case Bluetooth.read value of
    <<n:u8>> => U8.toInt n
  | _ => ~1

fun main ({brightness : Bluetooth.characteristic, reading : Bluetooth.advertisement}, self) =
  ( Process.watch (brightness, self, ())
  ; Process.receive self
  ; Log.line ("at the start " ^ Int.toString (shown brightness))
  ; Process.receive self
  ; Log.line ("from a phone " ^ Int.toString (shown brightness))
  ; Log.line (told (Bluetooth.write (brightness, Bytes.fromList [100])))
  ; Log.line ("from the program " ^ Int.toString (shown brightness))
  ; Log.line (told (Bluetooth.write (brightness, Bytes.fromList [1, 2])))
  ; Log.line (told (Bluetooth.advertise (reading, Bytes.fromList [1, 2]))) )
```

```text
at the start 7
from a phone 32
the board has it
from the program 100
too long
the board has it
```

- A watch of a value tells that a phone has written. Several writes can come as one message, and `count` tells how many
  there were. An advertisement has nothing to tell.
- **A phone chooses how many bytes it writes**, from none to `bytes`. So have an answer for fewer, as `shown` has.
- `bytes` of a value is 1 to 20. That of an advertisement is 24 at the most, and fewer beside other lines that need the
  room.
- When the process ends, a value is its `first` again (`"reset"`), and the advertised bytes are gone (`"withdraw"`).
  There is no `end` to write.
- **Anybody nearby can read and write the values.** There is no password.
- **Boards:** the Dongle, the nRF54L15-PDK, and the micro:bit V2. The Pico and Pico W, the
  Pico 2, the KB2040, the Feather RP2040 DVI, the Interstate 75 W and the T-Deck have none.

**Lessons:** [The Dongle](../dongle.md#3-set-the-color-from-a-phone), [The
nRF54L15-PDK](../nrf54l15.md#3-a-lamp-with-bluetooth).

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `Pin.set (led, 1)` | `` a bool is `true` or `false` `` | `Pin.set (led, true)` |
| `Pin.set led` | `` `Pin.set` takes 2 values together `` | `Pin.set (led, true)` |
| `Pin.toggle led` | `` `Pin` has no `toggle`; it has `read` and `set` `` | `Pin.set (led, false)` |
| `Pin.read led` | `` expected Pin.input, found Pin.output `` | `Pin.read button` |
| `Pwm.set (led, 1000000, 250000)` | `` the first value is a Pin.output, where a Pwm.output belongs `` | `Pwm.set (lamp, 1000000, 250000)` |
| `Pwm.set (lamp, 1000000, 0.5)` | `` an int is a whole number, written without a point `` | `Pwm.set (lamp, 1000000, 500000)` |
| `I2c.exchange (sensor, 1, <<0x75:u8>>)` | `` a builder stands only as the argument of a build function `` | `I2c.exchange (sensor, 1, fn w => Buffer.buildInto (w, <<0x75:u8>>))` |
| `I2c.answer (sensor, fn reply => reply)` | `` copy the result to the heap before returning it `` | `I2c.answer (sensor, fn reply => Bytes.copyHeap reply)` |
| `I2c.answer (sensor, fn reply => Process.sleep (Time.fromSeconds 1))` | `` the driver lends its memory until the callback returns, so receive or sleep before the operation or after it `` | `(Process.sleep (Time.fromSeconds 1); I2c.answer (sensor, fn reply => Bytes.length reply))` |
| `Stream.send (modem, "AT")` | `` the second value is a string, where a local writer `` | `Stream.send (modem, fn w => Buffer.buildInto (w, <<(String.toBytes "AT"):bytes>>))` |
| `ColorLed.set (strip, 0, (60, 0, 0))` | `` the third value is an int * int * int, where a u32 belongs `` | `ColorLed.set (strip, 0, Color.rgb (60, 0, 0))` |
| `Color.red` | `` `Color` has no `red`; it has `dim`, `rgb`, `rgbw` and `wheel` `` | `Color.rgb (255, 0, 0)` |
| `Process.send (Process.self self, led)` | `` the second value is a Pin.output, where an int belongs `` | `Process.send (Process.self self, 5)` |
| `fun main led = Pin.set (led, true)` | `` write `fun main {led : Pin.output} = ...` `` | `fun main {led : Pin.output} = Pin.set (led, true)` |
| `fun main {led : Pin.Output} = Pin.set (led, true)` | `` did you mean `Pin.output`? `` | `fun main {led : Pin.output} = Pin.set (led, true)` |

A name that the board does not have is no matter for the compiler. `smlm run` refuses it, and lists the names that there
are.

## Know more

- What stands between `<<` and `>>`, and every function for bytes: [Bytes](bytes.md).
- Mailboxes, timers and `Process.watch`: [Processes and time](processes.md).
- Where to begin with a part: [Where to go next](../guide/8-where-to-go-next.md#join-another-part).
