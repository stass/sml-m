# micro:bit V2 pinout, lights, buttons and projects

Hold the BBC micro:bit V2 with its LEDs facing you and the gold edge below. The five large rings are **0, 1, 2, 3V and
GND**, from the left: a crocodile clip holds there. Between them are narrow contacts, which need a board with a socket
for the edge. **A program writes `P0` for the ring 0**, and the other names as such a socket board prints them.

![The micro:bit V2 from the front: the five rings, the narrow contacts with their names, the LEDs and the buttons; the two tables below say the same](pictures/microbit_pins.svg)

| In the picture | What it is |
|---|---|
| A name on a pale ground | For your program: a contact, a button, the motion sensor |
| A name on red | It gives power. Look twice before you clip a wire there |
| `GND` | Ground. It closes every circuit |
| A name in a broken line | A contact to leave free |
| `COL1` to `COL5`, `A`, `B` | The LEDs or a button are on this contact too |
| `SDA`, `SCL` | The two wires of I2C, for screens and sensors |
| `SCK`, `MOSI`, `MISO` | The clock, the data out and the data in of SPI |

## The back

Turned over, the rings stand in the other order, and a clip works there as well. The narrow contacts of the back are
joined to nothing.

![The back of the micro:bit V2: the rings from GND to 0, and where the motion sensor, the speaker, the reset button and the sockets are](pictures/microbit_pins_below.svg)

It is for the V2, which has a speaker, a gold logo and notches at its rings. The V1 has too little memory.

## What is on the board

Nothing is wired unless the table says so. [The first program](#the-first-program) says how to put SML/M on the board and
run an example; for another one, write its name in the place of `heart`.

| On the board | A program can | Run | With your hands | More |
|---|---|---|---|---|
| 25 red LEDs | Show letters and pictures | `heart` | Watch, then change the text | [A heart on the LEDs](#a-heart-on-the-leds) |
| Buttons A and B | Tell whether each is pressed | `snake_leds` | A turns the snake left, B right | [A snake](#a-snake) |
| Speaker | Play notes, sweeps and alarms | `tune`, with [one word changed](#a-tune-from-the-boards-own-speaker) | Listen | [Notes](#a-tune-from-the-boards-own-speaker), [sweeps](#sweeps-and-alarms-from-the-same-speaker) |
| Microphone | Say how loud it is, and wait for a loud noise | `clap` | Join an LED to ring 0, and clap | [How loud it is](language/microphone.md) |
| Microphone and speaker | Record what you say, and play it | `say_again` | Speak while the ear shows. A says it again, B listens anew | [Record what you say](language/recording.md) |
| Gold logo, and rings 0, 1, 2 | Feel a finger | `touch` | Join an LED to ring 0, and touch the logo | [A touch](language/touch.md) |
| Motion sensor | Feel how the board is held and moved | `marble`, `roll` | Tilt the board | [A marble](#a-marble-that-rolls), [a game](language/games.md#a-game-that-you-tilt-on-the-microbit) |
| Compass | Tell where north is | `needle` | Turn the board over and over until a needle shows, then turn it under the needle | [Where north is](language/compass.md) |
| LEDs, as a light sensor | Tell how bright it is | `night_light` | Cover the LEDs with your hand | [How bright it is](language/light-level.md) |
| Chip temperature | Read how warm the chip is, not the room | `thermometer`, `beacon` | Connect with a phone or a computer (`beacon` is only heard) | [Temperature](language/temperature.md), [Bluetooth](#programs-with-bluetooth) |
| Bluetooth, to a phone | Offer values to read, and take what is written | `battery`, `remote` | Connect with a phone or a computer. `remote` needs an LED at ring 0 | [Programs with Bluetooth](#programs-with-bluetooth) |
| Bluetooth, to boards | Send texts and numbers | `hearts`, on two boards | Press A on one, and a heart shows on the other | [Messages](language/radio.md) |
| Bluetooth, to boards | Send your voice | `voice_messages`, on two boards | Hold A, speak, let go. B says the last message again | [Your voice](language/voice.md), [tutorial](tutorials/voice-messages-on-a-microbit.md) |
| Rings 0, 1, 2 | Blink or dim an LED, read a knob, turn a servo | `blink`, `dimmer`, `knob` | Clip the parts to the rings | [Blink](#blink-an-led-at-ring-0), [knobs and servos](#a-knob-that-dims-a-light-or-turns-a-servo) |

### The board's own parts

| Part | The line for it | What to know |
|---|---|---|
| **25 LEDs** | `row = "ROW2"` and `column = "COL4"` and `row1 = "ROW1"` | An LED is lit while its row is high and its column is low. The library grid does that for pictures and letters, with all ten, and tells how bright it is |
| **A** | `button = { at = "A", pull = "up" }` | It reads false while it is pressed. P5 at the edge is the same pin |
| **B** | `button = { at = "B", pull = "up" }` | It reads false while it is pressed. P11 at the edge is the same pin |
| **motion** | `imu = { at = "INTERNAL", address = 0x19 }` | It feels how the board is held and how it is moved. The library lsm303agr reads it, and nothing has to be wired |
| **logo** | `logo = "LOGO"` | It feels a finger, and nothing has to be wired. The rings 0, 1 and 2 do too, as `TOUCH0`, `TOUCH1` and `TOUCH2` |
| **microphone** | `microphone = "MICROPHONE"` | It says how loud it is, by the library microphone, and nothing has to be wired. Its red light is on while it listens. Beside it no contact measures a voltage |
| **speaker** | `speaker = "SPEAKER"` | It plays notes, by the library tone, or sweeps and rows of them, by the library sound. Nothing has to be wired. Beside it P2 makes no wave |

## Who can hear you, and the red light

**Anybody nearby with such a board can hear your messages and voices, keep them, and send you their own.** There is no
key. A [group number](language/radio.md#your-own-group) keeps neighbors apart, and it is no lock. Send nothing that a
stranger must not hear.

**The red light beside the hole of the microphone means that the microphone is listening.** It comes on when a program first
asks the microphone, and stays on until the program lets it rest or ends.

To build the voice messenger step by step, read
[Send your voice from one micro:bit to another](tutorials/voice-messages-on-a-microbit.md).

## Each contact

Every contact with a `P` but `P5`, `P11` and `P12` can switch a light, read a button, hear a sensor that answers in pulses, and
be either end of a serial line. A program has one line that sends and one that receives.

**The rings 0, 1 and 2 can also dim a light or turn a servo**, each at its own pace, and the board's own speaker plays
notes. Three of these four go at once: ring 2 or the speaker. A program that asks for a wave on both is refused, and ring 2
still does all the rest beside a tune.

**A ring that feels a finger is nothing else in the same program:** `TOUCH0` and `P0` are one piece of gold.

**`P0`, `P1`, `P2`, `P3`, `P4` and `P10` measure a voltage**, as of a knob. The LEDs need the last three, so in a program
that lights them the knob is on a ring. A ring with nothing joined to it reads some high number, and not 0. A program that
listens with the microphone measures no voltage: the chip has one part for both, and `smlm run` refuses such a program.

### The edge, from the left

| Contact | On a bus | What to know |
|---|---|---|
| **P3** | | It is the third column of the LEDs too, COL3: leave it free in a program that lights them. It can read a knob |
| **P0**, a large ring | | A clip, a banana plug or a screw holds here. Keep the clip off the narrow contacts on both sides. It can read a knob, and dim a light or turn a servo |
| **P4** | | It is the first column of the LEDs too, COL1: leave it free in a program that lights them. It can read a knob |
| **P5** | | It is the button A too, which joins it to ground: nothing else belongs here |
| **P6** | | It is the fourth column of the LEDs too, COL4: leave it free in a program that lights them |
| **P7** | | It is the second column of the LEDs too, COL2: leave it free in a program that lights them |
| **P1**, a large ring | | A clip, a banana plug or a screw holds here. Keep the clip off the narrow contacts on both sides. It can read a knob, and dim a light or turn a servo |
| **P8** | | Free |
| **P9** | | Free |
| **P10** | | It is the fifth column of the LEDs too, COL5: leave it free in a program that lights them. It can read a knob |
| **P11** | | It is the button B too, which joins it to ground: nothing else belongs here |
| **P12** | | Leave it free: the board's maker keeps it for an aid for people with a disability |
| **P2**, a large ring | | A clip, a banana plug or a screw holds here. Keep the clip off the narrow contacts on both sides. It can read a knob, and dim a light or turn a servo, but not beside SPEAKER |
| **P13** | SPI, clock | Free while no part is on SPI |
| **P14** | SPI, data in | Free while no part is on SPI |
| **P15** | SPI, data out | Free while no part is on SPI |
| **P16** | | Free |
| **3V**, a large ring | | About 3.3 V out, and less from two batteries, for small parts: at most 190 mA for all that is joined to the edge. It leads straight to the board's chips, so no battery and nothing of 5 V is ever joined to it |
| **P19** | I2C, SCL, with `P20` | A resistor of the board holds it high. Keep it for parts on I2C |
| **P20** | I2C, SDA, with `P19` | A resistor of the board holds it high. Keep it for parts on I2C |
| **GND**, a large ring | | Ground. Each part needs a way to it |

## What to write for it

The [project file](language/project-file.md) has one line for each thing that the program uses. The name before the `=`
is yours.

| You join | The line, under `[devices]` | Its type in the program | More |
|---|---|---|---|
| A light, a relay module made for 3.3 V | `light = "P0"` | `Pin.output` | [Every device](language/every-device.md#pins) |
| The button A, and nothing | `button = { at = "A", pull = "up" }` | `Pin.input` | [Buttons](language/buttons.md) |
| A button of your own | `button = { at = "P1", pull = "up" }` | `Pin.input` | The same page |
| A motion detector made for 3.3 V | `motion = { at = "P1", pull = "none" }` | `Pin.input` | [Detectors and relays](language/relay-and-detectors.md) |
| A knob (a potentiometer), a joystick | `knob = "P1"` | `Analog.input` | [Reading a voltage](language/analog.md) |
| A light that dims, a servo | `servo = "P0"` | `Pwm.output` | [Every device](language/every-device.md#waves), [servos](language/motors.md#a-servo) |
| Nothing: the board's own speaker | `speaker = "SPEAKER"` | `Pwm.output` | [Playing a tune](language/tones.md); for sweeps, [another type](#sweeps-and-alarms-from-the-same-speaker) |
| Nothing: the board's own microphone | `microphone = "MICROPHONE"` | `Samples.input` | [How loud it is](language/microphone.md) |
| Nothing: a finger on the gold logo | `logo = "LOGO"` | `Touch.pad` | [A touch](language/touch.md) |
| Nothing: how bright it is, by the LEDs | `row1 = "ROW1"` | `Light.row` | [How bright it is](language/light-level.md), with the other nine pins of the LEDs |
| A finger, or a wire or a fruit, at a ring | `ring = "TOUCH1"` | `Touch.pad` | The same page |
| A sensor that answers in pulses | `sensor = { at = "PULSES", line = "P2" }` | `Pulse.line` | [DHT11 and DHT22](language/climate.md), [HC-SR04](language/distance.md) |
| A screen or a sensor on I2C | `screen = { at = "I2C", address = 0x3C }` | `I2c.device` | [Screens](language/screens.md), [sensors](language/i2c.md) |
| A part on SPI | `chip = { at = "SPI", select = "P16" }` | `Spi.device` | [SPI](language/spi.md) |
| A part that sends on a serial line, such as a GPS module | `gps = "P1"` | `Stream.reader` | [Serial lines](language/serial.md) |
| A part that hears a serial line | `printer = "P2"` | `Stream.writer` | The same page |

## What can break the board

- **A contact takes 3.3 V at the most**, as on a Pico. A part that runs on 5 V may send 5 V back. So feed it from `3V`,
  and do not join one that needs 5 V.
- **`3V` gives, and takes nothing.** It leads to the board's chips with nothing between, and above 3.6 V they can break.
  So no battery and no supply goes there: the battery pack has its own socket, on the back.
- **Take 190 mA at the most** for all that is at the edge. A motor or a long strip has a supply of its own, and its
  ground joins `GND`.
- **A servo is fed by a supply of its own**, and its ground joins `GND`. The ring gives the signal alone, and `3V`
  has too little for it.
- **No motor, no loudspeaker, no bare relay and no buzzer with a coil straight at a contact.** As it is switched it sends back more
  volts than the chip bears.
- **A contact that a program drives touches no other.** Joined to `3V`, to `GND` or to another driven contact it can
  break the chip.
- **A clip slips.** One that touches `3V` and `GND` at once makes a short circuit, and one on a ring can touch the narrow
  contact beside it. Take out the cable, and the battery, before you move a clip.
- **An LED needs a resistor**, 220 to 1000 ohms, in the same wire.
- **Not from a power bank.** The board's maker advises against those with a USB socket: some give a wrong voltage when so
  little is taken.

## The first program

You need the board, a USB cable that carries data, and SML/M's directory for your computer:
[Get SML/M](guide/1-first-blink.md#1-get-smlm). Nothing has to be wired. Open a terminal in that directory, and type this
in every new window:

```sh
export PATH="$PWD/bin:$PATH"
```

**Put SML/M on the board, once.** Plug the board in. A drive named MICROBIT appears. Drag the file
`firmware/smlmicro-0.1-dev-microbit.hex` onto it. The light beside the USB plug flickers, and the drive goes away and
comes back. If a file FAIL.TXT is on it then, it says what went wrong. If the cable came out before the light was still,
unplug the board, plug it in, and drag the file again.

This removes the program that the board came with.
[The makers' page](https://microbit.org/get-started/user-guide/meet-the-microbit-program/) has it as a file; drag that
onto the drive and the board is as it was.

**Put a heart on it:**

```sh
cp -R examples/heart my_heart
cd my_heart
smlm run
```

HELLO! moves over the 25 LEDs from right to left, in about five seconds. Then a heart lights and stays. From now on the
program starts whenever the board gets power. `smlm stop` ends it and removes it. The button on the back starts it again
from the beginning.

**Tried on the BBC micro:bit V2:** Programs run, its motion sensor works, and its speaker was heard with notes and with a spoken sentence. Over Bluetooth a laptop read `battery`, another board connected to `thermometer`, and messages went to a nRF52840 Dongle and back. Its microphone recorded a person's voice, which came back quiet and noisy. Nobody has watched its lights yet.

The board said that these programs run. Not tried, or tried with no record of it: what the 25 LEDs show, by eye; which
way the marble rolls; the contacts of the edge, the two wires `P20` and `P19` among them; the buttons; a phone; a touch;
the compass; the light by the LEDs; a recording; `hearts` and `voice_messages` between two boards; and the
drive that takes the file, since ours was written with a debugger's program over the same cable.
[The list](tried.md) has the rest.

## A heart on the LEDs

The heart of [the first program](#the-first-program) stays while the program beside it counts prime numbers without
rest. To show something of your own, change the text between the quotes in `heart.sml` and run it again.
The LEDs have the letters, the digits and the signs `.,!?-+:/'`. Small letters appear as capitals.
A space is a gap, and so is anything else, such as `@` or `é`. Leave out `"` and `\`, which mean
something to the program itself.

Then change the picture, where `1` is a lit LED and `0` a dark one. A picture has five rows of five
characters. With any other the build stops and names the line where the picture is made.

**How it works.** The LEDs have no pin each. They share ten: the one in row 2 and column 4 is lit
while `ROW2` is high and `COL4` is low. So one row is lit after another, so fast that you see them
all at once. The library `grid` does that in a process of its own, and the rest of the program only
hands it pictures and texts:

| | |
|---|---|
| `Grid.picture ["01010", ...]` | A picture, drawn row by row from the top |
| `Grid.show (Services.screen, p)` | Sends the picture `p` to the process, which shows it until the next one. The answer is `Ok ()`; `Err Process.Full` when it has more pictures waiting than it has room for, so try again a moment later; or `Err Process.Closed` once it has ended |
| `Grid.scroll (Services.screen, "HELLO!")` | Moves the text through, in the place of what the LEDs showed, and returns once it is gone and they are dark. The next line of the program waits until then. An empty text makes them dark for a moment. The answer is `Ok ()`, or `Err Process.Closed` once the process has ended |

An LED is on or off; there is no half. To use the LEDs in another program, copy the line
`libraries = ["grid"]`, the ten pins and the last `[[process]]` table from `heart.toml`. The table's
`name = "screen"` is what the program calls `Services.screen`.

While a program has the LEDs, the contacts `P3`, `P4`, `P6`, `P7` and `P10` are not free.

## A marble that rolls

The board has a motion sensor of its own, and nothing has to be wired to it:

```sh
cp -R examples/marble my_marble
cd my_marble
smlm run
```

A dot lights in the middle. Tilt the board, and it rolls to the edge that is lowest; hold the
board level, and it stays where it is. Which way it rolls is not yet confirmed on a board: if
it climbs instead, please report it.

The library `lsm303agr` reads the sensor, which is a part of that name on two wires inside the
board.

### How the board is held

This program says it:

```toml
libraries = ["lsm303agr"]

[devices]
imu = { at = "INTERNAL", address = 0x19 }
```

```sml
fun main {imu : Lsm303agr.sensor} =
  let val {x, y, z} = Lsm303agr.acceleration imu in
    Log.line (Int.toString x ^ " " ^ Int.toString y ^ " " ^ Int.toString z)
  end
```

The three numbers are in thousandths of the earth's pull. A minus sign is written `~`.

| The board, held still | The line, or near it |
|---|---|
| Flat on the table, the LEDs up | `main: 0 0 ~1000` |
| Upright, on its right edge | `main: 1000 0 0` |
| Upright, on its bottom edge, where the contacts are | `main: 0 ~1000 0` |

- `Lsm303agr.acceleration` starts the sensor and waits for it, a fiftieth of a second each time.
- A program that reads faster starts it once, with `Lsm303agr.start imu`, and then reads with
  `Lsm303agr.read`. Each gives an `Err` where the sensor does not answer. `marble.sml` does so.
- `no LSM303AGR answers: ...` means that nobody has the address 0x19. The board's makers may fit
  another sensor one day, the FXOS8700CQ, which has another address and which no library reads.
  If your board says this line, please report it.

[Sensors on two wires](language/i2c.md) has the rest, also for a part of your own: its data goes to
`P20` and its clock to `P19`, and the file says `at = "I2C"`.

## A snake

[`examples/snake_leds`](../examples/snake_leds/snake_leds.sml) is a game for the LEDs and the two buttons. The
snake goes on by itself, `A` turns it to its left and `B` to its right, and the LED that blinks is an apple:

```sh
cp -R examples/snake_leds my_snake
cd my_snake
smlm run
```

When the snake bites itself, the number of its apples goes by and the next game begins. [The page on
games](language/games.md#the-snake-on-a-microbit) tells how it is made. Nobody has played it on a board yet.
[Snake on a micro:bit](tutorials/snake-on-a-microbit.md) makes such a game step by step, with the board drawn in the
page.

## A tune from the board's own speaker

A beep is two files. The project file names the library and the speaker:

```toml
libraries = ["tone"]

[devices]
speaker = "SPEAKER"
```

And the program says the notes, each a pitch in hertz and a length in thousandths of a second:

```sml
fun main {speaker : Pwm.output} = Tone.melody (speaker, [(880, 200)])
```

`examples/tune` has more notes. It was written for a buzzer on another board, and one word of it changes:

```sh
cp -R examples/tune my_tune
cd my_tune
```

In `tune.toml` write `SPEAKER` where the pin is, and type `smlm run`:

```toml
libraries = ["tone"]

[devices]
speaker = { at = "SPEAKER", end = "low" }
```

- It plays one note at a time. Two notes at once are not possible.
- `Tone.melody` returns when the tune is over. The program's other processes go on beside it, the one that lights the LEDs too:
  the chip makes the sound by itself.
- `Tone.set (speaker, 440)` starts a note and returns at once, so a game beeps from its loop, with one more line for each
  picture: `Tone.set (speaker, if isEaten then 880 else 0)`.
  [A few notes from a loop](language/tones.md#a-few-notes-from-a-loop) has more.
- A lamp, a servo or a buzzer of your own goes to ring 0 or 1 meanwhile. At ring 2 they want the part of the chip that
  the speaker has.

[Playing a tune](language/tones.md) has the rest.

## Sweeps and alarms from the same speaker

The library `sound` makes what a single note cannot: a pitch that rises or falls, and one sound after another with no
gap. Press A for a chirp and B for an alarm:

```toml
libraries = ["sound"]

[devices]
speaker = "SPEAKER"
a = { at = "A", pull = "up" }
b = { at = "B", pull = "up" }
```

```sml
val chirp = Sound.sweep (600, 2400, 120)
val alarm = Sound.row [Sound.sweep (500, 1500, 300), Sound.sweep (1500, 500, 300)]

(* A button reads false while it is pressed. *)
fun main (given as {speaker : Sound.speaker, a : Pin.input, b : Pin.input}) =
  ( if not (Pin.read a) then Sound.play (speaker, chirp)
    else if not (Pin.read b) then Sound.play (speaker, alarm)
    else Process.sleep (Time.fromMilliseconds 10)
  ; main given )
```

- The line for the speaker is the same. What the program says, `Pwm.output` or `Sound.speaker`, tells which of the two it
  wants. It has one of them, and not both.
- Such a sound takes 5 KB of the program's memory, and a note takes none.
- The program's other processes go on beside it, as the one that lights the LEDs. Ring 2 gives up its wave here too.

[Sounds](language/sounds.md) has the rest.

## Blink an LED at ring 0

Clip the LED's long leg, through a resistor of 220 ohms or more, to ring 0, and its short leg to GND. Then:

```sh
cp -R examples/blink my_blink
cd my_blink
```

In `blink.toml` change the pin to `P0`, and type `smlm run`:

```toml
[devices]
led = "P0"
```

## A knob that dims a light, or turns a servo

A knob is a potentiometer: its middle leg goes to ring 1, and its outer legs to `3V` and `GND`. For the light, clip an
LED with its resistor to ring 0, as for [blink](#blink-an-led-at-ring-0). Then:

```sh
cp -R examples/dimmer my_dimmer
cd my_dimmer
```

In `dimmer.toml` change the two pins, and type `smlm run`:

```toml
[devices]
knob = "P1"
led = "P0"
```

For a servo in the place of the LED, its signal wire goes to ring 0. The servo has a supply of its own, whose ground
joins `GND`:

```sh
cp -R examples/knob my_knob
cd my_knob
```

In `knob.toml` change the two lines under `[devices]`:

```toml
libraries = ["servo"]

[devices]
knob = "P1"
servo = { at = "P0", end = "low" }
```

[Reading a voltage](language/analog.md) and [servos](language/motors.md#a-servo) have the rest.

## Programs with Bluetooth

`examples/thermometer`, `beacon` and `battery` run as they are, and `remote` needs `led = "P0"`.
Anybody nearby can connect to the board and use what the program offers. While a program that
uses no Bluetooth runs, the board sends nothing.

## How much memory a program has

A project file that says nothing about memory works for a program of up to about four
processes: the board shares what it has among those that state no heap, and gives none more than
usual. `heart` is given 63 KB, and a program without the LEDs about 70. A program that needs more than it got
stops, and `smlm run` then says how much this board had for it.

A size that the project file states is given exactly or not at all. A program that states more
than the board has is refused, and `smlm` says which line to make smaller. A program of more
than about four processes that states nothing can be refused too: there is no room for 8 KB of
heap each, the least that the board gives by itself. State smaller heaps, one `[[process]]`
table for each process, for example:

```toml
[[process]]
entry = "main"
heap_space_bytes = 4096
```

## What the board has and SML/M does not use

| The board has | A program gets |
|---|---|
| Waves (PWM) at any contact, three at once | Waves at the rings 0, 1 and 2 |
| Messages by the maker's own radio, as MakeCode and MicroPython send them | Nothing: SML/M's messages go by Bluetooth, and neither hears the other |

## When it does not work

- **A light at a narrow contact flickers**, or a button of your own there does nothing: `P3`, `P4`, `P6`, `P7` and `P10`
  are the LEDs' too, and `P5` and `P11` the buttons'. Take a ring, or `P8`, `P9` or `P16`.
- **No board found.** The cable may carry power alone. The drive MICROBIT must appear.
- **The drive is named MAINTENANCE.** The board was plugged in with its button held. Unplug it and
  plug it in again.
- **`SML/M itself failed`.** Please report it. The board started again by itself
  and did not start your program. Type the same `smlm run` again.
- **Your program begins twice.** On a Mac this is normal, and nothing is broken. The board starts
  again whenever a program on the Mac lets go of the cable's serial port: `smlm run` does so when it
  is done, and a serial terminal when you close it. So `HELLO!` may begin, stop and begin again. To
  watch a program without a new start, leave the terminal open. Other computers were not tried.
- **`smlm run` finds the port and hears nothing.** The firmware is not on the board, or a serial
  terminal has the port open.
