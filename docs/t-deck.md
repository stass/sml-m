# LilyGO T-Deck pinout: its screen, trackball, keyboard, speaker and microphones

Nearly everything of a LilyGO T-Deck is on the board already, so you begin with no wire at all. This page has each part, and
the line with which a program gets it. **No pin is left for a part of your own yet.** It is for the T-Deck and the
T-Deck Plus, which hides the same board in a case, and [not for the T-Deck Pro](#which-t-deck).

![The T-Deck from the front: the screen, the trackball and the keyboard, and at the edges the sockets, the switch and RST; the two tables below say the same](pictures/t-deck_pins.svg)

| In the picture | What it is |
|---|---|
| A name on a pale ground | For your program |
| A name in a broken line | For your hand, or a part that SML/M does not use yet |

A program can also say lines on the computer with [`Log.line`](language/log.md), and it can wait and compute. The screen
is dark until a program lights it; that is no fault.

**Tried on the LilyGO T-Deck:** `smlm install` works on a T-Deck Plus, its keyboard, trackball and screen work, the game `wall` was played on it, and it recorded a person's voice and played it back.

More of it, [with the records](tried.md): on one T-Deck Plus, from a Mac, this firmware was installed
by `smlm` and by `esptool`, and `smlm install`, `smlm run` and `smlm stop` worked without a hand
on the board. `smlm install` was ended at each of its steps, and the same command repaired the
board each time. The copy of its flash was made. Programs read the keyboard and the
trackball: at an easy pace each key came once and none was lost, shift, space, Enter and backspace
among them, and each way of the ball came under its own name. A program drew on the screen:
upright, with the right colors, and readable in all four fonts. Not tried, or tried
with no record of it: a cable pulled, the power lost or RST pressed in the middle of an installation, fast
typing, a fast roll, the two ways into the loader by hand, the copy written back, the maker's file, a plain T-Deck, and any of this from Linux.

## The back

This is a plain T-Deck, as it comes out of its box. On a T-Deck Plus the case hides it.

![The back of a plain T-Deck: the sockets for a card, for four wires, for the battery and for the speaker, the chip and the radio](pictures/t-deck_pins_below.svg)

## Each part

### What a program uses

| Part | For | The line, under `[devices]` | Its type in the program | What to know |
|---|---|---|---|---|
| **screen** | Its bus | `bus = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }` | `Spi.device` | 40,000,000 is the fastest rate |
| **screen** | The line that tells a command from a color | `command = { at = "SCREEN_DC", end = "hold" }` | `Pin.output` | No other end is taken |
| **screen** | The light behind the glass | `light = { at = "BACKLIGHT", end = "low" }` | `Pin.output` | On or off, and no step between. No other end is taken |
| **trackball** | A step up | `up = { at = "TRACKBALL_UP", pull = "up" }` | `Pin.input` | |
| **trackball** | A step down | `down = { at = "TRACKBALL_DOWN", pull = "up" }` | `Pin.input` | |
| **trackball** | A step left | `left = { at = "TRACKBALL_LEFT", pull = "up" }` | `Pin.input` | |
| **trackball** | A step right | `right = { at = "TRACKBALL_RIGHT", pull = "up" }` | `Pin.input` | |
| **trackball** | A press | `press = { at = "TRACKBALL_PRESS", pull = "up" }` | `Pin.input` | Low while the ball is pressed. No other pull is taken |
| **keyboard** | The keys | `keys = { at = "INTERNAL", address = 0x55 }` | `I2c.device` | The bus inside the board takes no other address |
| **speaker** | Sounds | `speaker = "SPEAKER"` | `Samples.output` | |
| **microphones** | How loud it is, and speech | `microphone = "MICROPHONE"` | `Samples.input` | One of the two is heard. No light says that the board listens: have your program say it on the screen |

### What is for your hand, and what SML/M does not use yet

| Part | Where | What to know |
|---|---|---|
| **Grove** | The left edge, above | A socket for a part with four wires, printed RX, TX, VCC and GND. SML/M does not use it yet: leave it empty. On a T-Deck Plus the receiver for satellite positions is joined to it |
| **RST** | The left edge, under the socket | It starts the board again, and the program with it. Keep your finger off the trackball meanwhile |
| **card** | The right edge, above | The socket for a memory card. SML/M does not use it yet: leave it empty |
| **switch** | The right edge, in the middle | It switches the board on and off. With the cable alone pulled a battery keeps the board running, if one is joined |
| **USB** | The lower edge | The cable to your computer: smlm puts SML/M and your programs on the board through it |
| **radio** | Inside | LoRa, for messages over a long way, on the boards that were bought with it. SML/M does not use it yet, nor the chip's Wi-Fi. The chip's Bluetooth is `RADIO`, for messages to other boards |
| **battery** | Inside. A plain T-Deck has a socket for one | No program can ask yet how full it is. A lithium battery joined the wrong way round can burn, and the socket BAT has no sign for plus that we could find: ask LilyGO which side it is before you join one of your own |
| **touch** | The glass of the screen | The glass can feel a finger. SML/M does not use that yet |

## Which T-Deck

| Board | How you know it | This file |
|---|---|---|
| T-Deck | A color screen, a trackball under it, a keyboard | Yes |
| T-Deck Plus | The same, in a case with a battery and a receiver for satellite positions | Yes, the same file |
| T-Deck Pro | A black and white screen of electronic paper, and no trackball | **No.** Its pads are wired otherwise, and this firmware would drive them wrongly |

Nothing checks this for you: over USB the three look the same.

Take a memory card out of its socket, and leave it out.

## What you need

A USB cable that carries data, and the board's switch on.

SML/M's directory for your computer: [Get SML/M](guide/1-first-blink.md#1-get-smlm). The file for this board is
`firmware/smlmicro-0.1-dev-t-deck.bin` in it. Open a terminal in the directory, and type this in every new window:

```sh
export PATH="$PWD/bin:$PATH"
```

Espressif's program `esptool`, version 5, which needs Python. These three lines install it in a directory of its own, and
the second is needed again in every new terminal window:

```sh
python3 -m venv esptool-5
. esptool-5/bin/activate
pip install 'esptool>=5,<6'
```

The name of the board's serial port. On a Mac `ls /dev/cu.usbmodem*` lists such ports; look with the board plugged in and
again without it. On Linux it is `/dev/ttyACM0` or a higher number.

In each command below write that name in place of `PORT`.

`esptool` comes with a second program, `espefuse`. Never run it on the board. It changes
fuses in the chip, which nothing can change back, and a wrong one ends the chip's use.

## 1. Copy what is on the board, before anything else

The installation replaces the software that the board came with. The copy is the only way to
get back that same software with your settings and your files.

```sh
esptool --chip esp32s3 --port PORT --after no-reset read-flash 0 0x1000000 ~/t-deck-copy.bin
esptool --chip esp32s3 --port PORT verify-flash 0 ~/t-deck-copy.bin
```

The first command takes some minutes and is meant to leave the board in its loader, so that
nothing changes its flash before the second compares it. The second must say that the digests match;
if it does not, run both again. The file has 16,777,216 bytes. It is in your home directory and not
in SML/M's, which you may delete one day: keep it. Keep it to yourself, too: it holds whatever the
board had stored, names and keys among them.

## 2. Install

```sh
smlm install t-deck --board PORT
```

This takes the board's file from the directory `firmware`, writes the first 1,052,672 bytes of the
board's flash and leaves the rest as it is. From a Mac it took about 8 seconds, in which it says
nothing. It ends with `SML/M is installed`; the board then runs SML/M and has no program.

- A file from elsewhere is named behind the port, and the list `SHA256SUMS` that came with it has to lie
  beside it. A file that is damaged, or that is another board's, is refused before anything is erased.
- Without `--board PORT` it lists the ESP32-S3 boards on the computer, asks which one is meant, and
  takes none, not even the only one, before you type its number.
- `--board` takes the port here, or the board's place on the USB, and no name.
- If it says that the board was not seen to start, press RST once.

**If it ends in any other way after it has begun to erase,** do not use the board. If the cable came out,
plug it in. Type the same command again, until it says that SML/M is installed. The chip is left in
its loader, where nothing runs, as long as the board keeps its power and nobody presses RST. So leave
the switch and RST alone until then. If the computer no longer finds the board, enter the loader
[by hand](#if-the-computer-does-not-reach-the-board) and type the command again.

**Pulling the cable does not restart a board that has a battery**, as a T-Deck Plus has: that keeps it running. To restart it,
press RST once, or switch it off and on. That is also what to do where the board stays in its
loader after you entered that by hand, or where `smlm` says that it did.

### Or by `esptool`

It writes the same file, from SML/M's directory:

```sh
esptool --chip esp32s3 --port PORT --after no-reset write-flash --flash-mode keep --flash-freq keep --flash-size keep 0 firmware/smlmicro-0.1-dev-t-deck.bin
esptool --chip esp32s3 --port PORT verify-flash 0 firmware/smlmicro-0.1-dev-t-deck.bin
```

When the second command has said that the digests match, the board starts SML/M, and has no
program. If the cable came out or a command failed, do not use the board: run both commands again
until the second one says that the digests match. A part of a firmware can start, and what it
does then is not known.

## 3. Put a program on it

```sh
smlm new count
cd count
```

The program that `smlm new` makes blinks an LED on a pin, and this board offers no such pin. So
put this in `count.sml` in its place, and make `count.toml` an empty file:

```sml
fun count n =
  ( Log.line ("count " ^ Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (n + 1) )

fun main () = count 1
```

```sh
smlm run --board PORT
```

It says `main: count 1`, then `main: count 2`, and so on. Ctrl-C ends the command and leaves
the program running. Now and then a Mac loses the board for a moment just as it starts:
`smlm run` then says that the board was not seen to start the program. Run it again. If this
board is the only one on the computer, `--board PORT` can be left out. From now on the program
starts whenever the board gets power.
`smlm stop --board PORT` takes the program off. An `smlm run` that shows another board's words
in another window goes on meanwhile.

## 4. Read the trackball

In SML/M's directory, to which `cd ..` leads back:

```sh
cp -R examples/trackball my_ball
cd my_ball
smlm run --board PORT
```

Roll the ball: a line `main: up`, `main: down`, `main: left` or `main: right` comes for each of
its steps. Press it: `main: press`, once for each press that lasts 20 ms or longer.

The ball is five inputs, which a program reads as it reads a [button](language/buttons.md). Write `pull = "up"` for each.
A step turns the pin of its way from high to low, or from low to high. The pin of a press is low while the ball is pressed.
For the four ways `"none"` is taken too, and nobody has tried whether the sensors work with it.

A pin tells that it changed and not how often. Of steps that come faster than the program reads
the pin, it sees one or none. And do not hold the ball pressed while you press RST or switch the
board on: that is the way into the chip's loader, which starts no program.

[`examples/wall`](language/games.md#a-game-in-color-on-the-t-deck) is a game that is steered with the ball.

## 5. Draw on the screen

The screen is 320 dots wide and 240 high, in color. The library `screen` draws on it. Put this in `hello.toml`:

```toml
libraries = ["screen"]

[devices]
bus = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }
command = { at = "SCREEN_DC", end = "hold" }
light = { at = "BACKLIGHT", end = "low" }
```

and this in `hello.sml`:

```sml
val words = Screen.colors (Color.rgb (255, 255, 0), Color.rgb (0, 0, 255), Screen.text (Screen.large, "Hello"))

fun forever () = ( Process.sleep (Time.fromSeconds 3600); forever () )

fun main {bus : Spi.device, command : Pin.output, light : Pin.output} =
  case Screen.start (Screen.createColor (Screen.tdeck, {bus = bus, command = command})) of
    Err error => Log.line (Screen.explain error)
  | Ok screen =>
      ( ignore (Screen.show (screen, 80, 104, words))
      ; Pin.set (light, true)
      ; forever () )
```

`Screen.start` makes the screen black, so the light comes on over a picture and not over what the
glass held before. When the program is over the light goes off.

The bus is shared with the radio and the card. `SCREEN_CS` stands behind `select` and nowhere else.

The light has no steps between on and off here. Nothing on this bus says that the screen is
there, so a screen that stays black is no error to the program.

On a T-Deck Plus the colors and the sides are right. If they are wrong on yours, one word of
`Screen.tdeck` does not fit your board's screen: a program can state the glass itself, as
`{width = 240, height = 320, left = 0, top = 0, turn = 1, inverted = true, blueFirst = false}`,
and change that word. Where black is white and each color its opposite, `inverted` is wrong;
where red and blue have changed places, `blueFirst`; where the picture stands on its head,
`turn`, which is then 3.

## The keyboard and the speaker

**The keyboard** has [a first program of a few lines](language/keyboard.md), on a page that says what comes for each key.
It keeps one key: one that is typed before the last was read takes its place. A program that uses
[`I2c`](language/i2c.md) itself has room for 8 bytes each way there.

**The speaker** plays [notes and effects](language/sounds.md). The piano and the sounds of `wall` were heard from it. It also
plays what a microphone recorded, a little softer than the micro:bit does.

## The microphones

The T-Deck has two microphones, and a program hears one of them, as `MICROPHONE`. It can ask
[how loud it is](language/microphone.md) and [record what you say](language/recording.md). It is off until a
program asks it something, and off again once the program rests it or ends. It needs about an eighth of a second to begin,
so speak a moment after the word is there.

**No light says that it listens.** The micro:bit has one beside its microphone, and the T-Deck has none. So have your program
say it on the screen, before it begins and until it has ended. This one does, and says what you said. In `echo.toml`:

```toml
# A LilyGO T-Deck that says what you said.  Nothing is wired.
libraries = ["microphone", "sound", "button", "screen"]

[devices]
microphone = "MICROPHONE"
speaker = "SPEAKER"
ball = { at = "TRACKBALL_PRESS", pull = "up" }
bus = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }
command = { at = "SCREEN_DC", end = "hold" }
light = { at = "BACKLIGHT", end = "low" }
```

and in `echo.sml`:

```sml
(* Hold the trackball down and speak; let go, and the board says it.  The microphone is asked
   for something only while the ball is held, and the screen says "Listening" for as long. *)
val longest = 4000

fun show (screen, word) =
  let val letters = Screen.text (Screen.large, word)
  in Screen.frame (screen, [((Screen.width screen - #1 (Screen.size letters)) div 2, 104, letters)]) end

fun rest screen = show (screen, "Hold the ball")

fun run (given as {microphone, speaker, ball, screen}) =
  ( if Button.down ball then
      let
        val () = show (screen, "Listening")
        val said = Microphone.recordWhile (microphone, longest, fn () => Button.down ball)
      in
        show (screen, "Playing");
        Sound.play (speaker, said);
        rest screen
      end
    else Process.sleep (Time.fromMilliseconds 10)
  ; run given )

fun main {microphone : Microphone.microphone, speaker : Sound.speaker, ball : Pin.input,
          bus : Spi.device, command : Pin.output, light : Pin.output} =
  let val screen = Screen.createColor (Screen.tdeck, {bus = bus, command = command})
  in
    rest screen;
    Pin.set (light, true);
    run {microphone = microphone, speaker = speaker, ball = ball, screen = screen}
  end
```

**Your voice on the other board.** Hold the trackball down, speak, and let go: the other boards nearby that run a voice
messenger say it. A key says the last message again. The screen says `Listening`, `Sending` and `Playing`. This is
[`examples/voice_messages_tdeck`](../examples/voice_messages_tdeck/voice_messages_tdeck.sml), and a
[micro:bit V2 that runs `voice_messages`](language/voice.md) hears it and answers. It needs the entry `RADIO`.

**Tried:** with `echo` a person recorded their voice on a T-Deck Plus, on 2 January 2027, and heard it from the speaker. By
ear it "works well", and could do with less noise. Loudness in decibels was not asked for, and nobody has sent a voice from a T-Deck yet.

## Messages to other boards

With `radio = "RADIO"` a program sends [texts and numbers](language/radio.md) to the boards nearby that run SML/M, and with
`voice = "RADIO"` [voices](language/voice.md). A BBC micro:bit V2 and an nRF52840 Dongle hear a T-Deck, and it hears them. This is
the chip's own Bluetooth, and not the LoRa radio. No phone can connect to a T-Deck yet.

**Tried:** silent voices went from a T-Deck Plus to a Dongle and back, with an earlier form of this firmware, and nearly every
part of them arrived. Nobody has heard a voice from it yet.

What drives this radio comes from Espressif, the maker of the chip, without its source, and is a part of SML/M's
firmware here. It starts only for a program that names `RADIO`.

## If the computer does not reach the board

`esptool` and `smlm` bring the chip into its loader over USB, whatever runs on it. Where that
fails, for software that uses the USB socket in a way of its own, the loader is entered by
hand. The board's BOOT button is the press of the trackball. The maker gives two ways:

1. Unplug the cable. Hold the trackball pressed, plug the cable in, and let go after two
   seconds.
2. Hold the trackball pressed, press RST for a moment, and let go.

Neither is known to work every time. The first can do nothing while the battery keeps the board
running; then try the second. In a loader that was entered by hand, write
`--before no-reset --after no-reset` behind the port in each command of `esptool`. The chip
stays in that loader: press RST once when you are done, without touching the trackball.

## The way back

**To what the board had**, from your copy:

```sh
esptool --chip esp32s3 --port PORT --after no-reset write-flash --flash-mode keep --flash-freq keep --flash-size keep 0 ~/t-deck-copy.bin
esptool --chip esp32s3 --port PORT verify-flash 0 ~/t-deck-copy.bin
```

**Without a copy**, to a firmware of the maker's: the file
`firmware/tdeck-sx1262-factory-20261103-0x0.bin` of
[LilyGO's repository](https://github.com/Xinyuan-LilyGO/T-Deck), written at address 0 by the
same two commands. It does not bring back the version that the board came with, its settings or
its files.

The keyboard has a processor and a firmware of its own, which neither the installation nor
a way back touches. LilyGO also offers files that repair a touch screen. They are no way
back: on the wrong screen they end its touch.
