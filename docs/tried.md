# What was tried on a real board

SML/M is tested on computers that stand in for the boards, at every change. This page lists what
was seen on a real one. **Whatever is not named here as tried was not tried**, and that does not
mean that it fails: nobody has looked. If you try something, please tell us what you saw.

- An example, a library or a part is tried when a board ran it with every part that it needs joined. A program
  that ran with its sensor missing is not tried.
- "An earlier form" is one that has changed since the run. Where it was written anew, it is not tried.
- A board that says "running" shows that the program runs, and not that a light is lit. Where somebody
  looked, the line says so.
- The last column names the record of the run, for whoever works on SML/M: a file and its commit in the
  repository of records.

## Boards

| Board | Its files | Tried on a board | Record |
|---|---|---|---|
| [Raspberry Pi Pico](guide/README.md) or Pico W | `smlmicro-0.1-dev-pico.uf2` | Programs run on a Pico W, and a kit's small screen, distance sensor, motion sensor, DHT11, knob, joystick, servo and ring of color LEDs work with it. A plain Pico was not tried | `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b`, `records:measurements/2026-12-28-the-library-screen-on-a-pico.md@216aaac`, `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@6855942` |
| [Raspberry Pi Pico 2](pico2.md) | `smlmicro-0.1-dev-pico2.uf2`, `smlmicro-0.1-dev-pico2-riscv.uf2` | `blink` runs with either of the board's two files. With nothing wired, tests measured its waves, its analog inputs and the signal for a strip of LEDs. Nobody has watched a light on it yet | `records:measurements/2026-12-29-pico-2-with-its-two-files.md@fc66efe`, `records:measurements/2026-12-31-waves-on-a-pico-2.md@76d3031`, `records:measurements/2026-12-31-analog-inputs-of-a-pico-2.md@608c8c4`, `records:measurements/2026-12-31-a-strips-signal-on-the-pico-2.md@7c8a21e` |
| [BBC micro:bit V2](microbit.md) | `smlmicro-0.1-dev-microbit.hex` | Programs run, its motion sensor works, and its speaker was heard with notes and with a spoken sentence. Over Bluetooth a laptop read `battery`, another board connected to `thermometer`, and messages went to a nRF52840 Dongle and back. Its microphone recorded a person's voice, which came back quiet and noisy. Nobody has watched its lights yet | `records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer.md@db83780`, `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0`, `records:measurements/2026-12-27-microbit-i2c-after-a-restart.md@6b895d6`, `records:measurements/2026-12-28-links-that-bluetooth-does-not-allow.md@81b38ef`, `records:measurements/2027-01-02-the-micro-bits-speaker-first-heard.md@5a8e080`, `records:measurements/2027-01-02-a-flood-of-packets-on-a-micro-bit.md@5a76dbc`, `records:measurements/2027-01-02-voices-first-recorded-by-a-micro-bit-and-a-t-deck.md@c0f6201` |
| [LilyGO T-Deck](t-deck.md) | `smlmicro-0.1-dev-t-deck.bin` | `smlm install` works on a T-Deck Plus, its keyboard, trackball and screen work, the game `wall` was played on it, and it recorded a person's voice and played it back | `records:measurements/2026-12-31-a-faster-installation-on-a-t-deck.md@9217a3d`, `records:measurements/2026-12-31-installing-on-a-t-deck.md@7afbb70`, `records:measurements/2026-12-28-first-runs-on-a-t-deck.md@458af0a`, `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6`, `records:measurements/2027-01-02-voices-first-recorded-by-a-micro-bit-and-a-t-deck.md@c0f6201` |
| [Nordic nRF54L15-PDK](nrf54l15.md) | `smlmicro-0.1-dev-nrf54l15-pdk.hex` | Programs run. `lamp` says that it sends over Bluetooth, but no other device has received it yet | `records:measurements/2026-12-31-what-the-nrf54l15-owed.md@42b4e04` |
| [Nordic nRF52840 Dongle](dongle.md) | `smlmicro-0.1-dev-nrf52840-dongle.hex` | `blink` runs. Over Bluetooth a laptop read `battery` and set the color of `rgb_lamp`, whose light nobody has watched yet | `records:measurements/2026-12-25-nrf52840-dongle-usb-and-link/README.md@14c0648`, `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0`, `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| [Adafruit KB2040](download.md) | `smlmicro-0.1-dev-kb2040.uf2` | Programs that switch four of its pins run, with a firmware made for measuring | `records:measurements/2026-12-24-beside-micropython.md@247dd5a` |
| [Adafruit Feather RP2040 DVI](download.md) | `smlmicro-0.1-dev-feather-rp2040-dvi.uf2` | Its color LED burns as a candle, shows colored sparks and goes through the rainbow, by eye. A program for its red LED runs; what that LED showed was not written down | `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b`, `records:measurements/2027-01-01-seen-by-the-owner-panel-games-and-feather.md@e8a5a5e` |
| [Pimoroni Interstate 75 W](interstate75w.md) | `smlmicro-0.1-dev-interstate75w.uf2`, `smlmicro-0.1-dev-interstate75w-riscv.uf2` | `flames` burns on a panel of 64 by 32 LEDs, and an earlier form of the tutorial's Asteroids-style game ran on it, so far with a test firmware and not with a file of the download | `records:measurements/2026-12-26-rp2350-on-two-boards.md@6b895d6`, `records:measurements/2027-01-01-the-asteroids-style-game-on-a-panel.md@e11b92a` |
| Alif DevKit | none | SML/M's own tests, with test firmwares | `records:measurements/2026-12-21-alif-devkit-port-tests.md@266fb08` |

## Examples

| Example | Board | Seen | Record |
|---|---|---|---|
| `battery` | BBC micro:bit V2 | A laptop connected and read 100, then 99 and 98 | `records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer.md@db83780` |
| `battery` | Nordic nRF52840 Dongle | A laptop connected and read 100, and a minute later 99 | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| `beacon` | BBC micro:bit V2 | A laptop heard it by its name, and could not connect, as it should not; the temperature that it sends was not seen | `records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer.md@db83780` |
| `beacon` | Nordic nRF52840 Dongle | A laptop heard 25.25 and 25.5 °C under its name | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| `bends` | not tried | | |
| `blink` | Nordic nRF52840 Dongle | It ran | `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0` |
| `blink` | Nordic nRF54L15-PDK | It ran | `records:measurements/2026-12-31-what-the-nrf54l15-owed.md@42b4e04` |
| `blink` | Raspberry Pi Pico 2 | It ran, with each of the board's two files | `records:measurements/2026-12-29-pico-2-with-its-two-files.md@fc66efe` |
| `button` | not tried | | |
| `candle` | Adafruit Feather RP2040 DVI | Flickers orange like a flame on the board's own LED, by eye | `records:measurements/2027-01-01-seen-by-the-owner-panel-games-and-feather.md@e8a5a5e` |
| `catch` | not tried | | |
| `clap` | not tried | | |
| `climate` | Raspberry Pi Pico W | Said the temperature that a kit's DHT11 measured | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `clock` | not tried | | |
| `color_lamp` | not tried | No board's firmware offers a strip beside Bluetooth yet, so it runs on none | |
| `daylight` | not tried | | |
| `dial` | not tried | | |
| `dimmer` | not tried | On a Raspberry Pi Pico 2 it ran with no knob and no LED joined, with each of the board's two files | |
| `fan` | not tried | | |
| `flames` | Pimoroni Interstate 75 W | Smooth, on a panel of 64 by 32 LEDs, by eye; with a test firmware | `records:measurements/2026-12-26-rp2350-on-two-boards.md@6b895d6` |
| `gaps` | not tried | | |
| `gps` | not tried | | |
| `heart` | BBC micro:bit V2 | It ran | `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0` |
| `hearts` | not tried | | |
| `joystick` | Raspberry Pi Pico W | A kit's joystick moves the dot on the kit's SSD1306, by hand and eye | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@64180e5` |
| `keyboard` | not tried | An earlier form said a line that was typed on a T-Deck Plus; this one waits by `Keyboard.key`, which has run on no board | |
| `knob` | Raspberry Pi Pico W | A kit's servo followed the knob, and was still while nobody turned it, by eye. The program was `steady.sml` of the record, not the example: it takes the mean of 16 readings, turns for more than 2 degrees and stays from 10 to 170. The example, which goes a quarter of the way at each look and from 0 to 180, was not run on a board | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@6855942` |
| `lamp` | Nordic nRF54L15-PDK | It ran and said that it advertises; nothing has connected to it | `records:measurements/2026-12-31-what-the-nrf54l15-owed.md@42b4e04` |
| `lcd` | not tried | | |
| `marble` | BBC micro:bit V2 | It ran, and its sensor answered; nobody looked at the LEDs, nor at which way it rolls | `records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer.md@db83780` |
| `melody` | not tried | | |
| `needle` | not tried | | |
| `night_light` | not tried | | |
| `piano` | LilyGO T-Deck | Played by a person and heard; its alarm was not asked about. Built before `Sound.stop`, with the same sounds | `records:measurements/2027-01-01-the-t-decks-speaker-first-heard.md@3ffb5f3` |
| `rainbow` | Adafruit Feather RP2040 DVI | On the board's own LED, one pixel, by eye. | `records:measurements/2027-01-01-seen-by-the-owner-panel-games-and-feather.md@e8a5a5e` |
| `rainbow` | Raspberry Pi Pico W | On a kit's ring of 16 color LEDs, by eye | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `remote` | not tried | On a BBC micro:bit V2 it ran with no LED joined to `P0`; a laptop connected and wrote to it three times | |
| `restart` | Nordic nRF52840 Dongle | It ran, with `LD1` for its LED: one process failed nine times and was started again each time, while the other ran on; nobody looked at its light | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| `rgb_lamp` | Nordic nRF52840 Dongle | It ran; a laptop connected, set three colors and read each back; nobody looked at the light | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| `robot` | not tried | | |
| `rocks` | not tried | | |
| `roll` | not tried | | |
| `say_again` | not tried | | |
| `screen` | Raspberry Pi Pico W | The temperature on a kit's SSD1306, by eye, from its DHT11 | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `second_hand` | not tried | | |
| `snake` | not tried | | |
| `snake_leds` | not tried | | |
| `sonar` | Raspberry Pi Pico W | A kit's sensor: 297 mm in 46 of 51 lines, else up to 311; nobody measured the distance | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| `sparks` | Adafruit Feather RP2040 DVI | Changing colors on the board's own LED, by eye | `records:measurements/2027-01-01-seen-by-the-owner-panel-games-and-feather.md@e8a5a5e` |
| `switch` | not tried | | |
| `touch` | not tried | | |
| `thermometer` | BBC micro:bit V2 | A Dongle with a firmware of its own connected to it, 19 times | `records:measurements/2026-12-28-links-that-bluetooth-does-not-allow.md@81b38ef` |
| `tilt` | not tried | | |
| `trackball` | LilyGO T-Deck | Each way of the ball and its press, by hand | `records:measurements/2026-12-28-first-runs-on-a-t-deck.md@458af0a` |
| `tune` | not tried | | |
| `visitor` | not tried | | |
| `voice_messages` | BBC micro:bit V2 | With a nRF52840 Dongle that sent each voice back: a person heard their own voice, quiet and noisy | `records:measurements/2027-01-02-voices-first-recorded-by-a-micro-bit-and-a-t-deck.md@c0f6201` |
| `voice_messages_tdeck` | not tried | | |
| `wall` | LilyGO T-Deck | Played by a person, with its sounds | `records:measurements/2027-01-01-the-t-decks-speaker-first-heard.md@3ffb5f3` |
| `weather` | not tried | | |

## Libraries

| Library | Board | Seen | Record |
|---|---|---|---|
| `bme280` | not tried | | |
| `button` | not tried | | |
| `compass` | not tried | | |
| `dht` | Raspberry Pi Pico W | Under `dht11`, in `climate` and `screen` | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `dht11` | Raspberry Pi Pico W | A kit's DHT11, in `climate` and `screen` | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `dht22` | not tried | | |
| `ds3231` | not tried | | |
| `grid` | BBC micro:bit V2 | In `heart`, which ran | `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0` |
| `hcsr04` | Raspberry Pi Pico W | In `sonar`; and an earlier form, with which a kit's sensor followed a hand from 11 to 35 cm | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9`, `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b` |
| `joystick` | Raspberry Pi Pico W | In its example, with a kit's joystick | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@64180e5` |
| `keyboard` | LilyGO T-Deck | An earlier form: its calls `start` and `read`, and not `Keyboard.key` | `records:measurements/2026-12-28-first-runs-on-a-t-deck.md@458af0a` |
| `lcd` | not tried | | |
| `lsm303agr` | BBC micro:bit V2 | In `marble`, and in a program that says its numbers: as the board lay they made up 1.01 of the earth's pull | `records:measurements/2026-12-31-the-console-of-a-microbit-and-a-peer.md@db83780` |
| `microphone` | LilyGO T-Deck | `Microphone.recordWhile`, in the program `echo` of the board's page: a person heard their own voice, by ear. `Microphone.loudness` and `Microphone.waitFor` were not tried | `records:measurements/2027-01-02-voices-first-recorded-by-a-micro-bit-and-a-t-deck.md@c0f6201` |
| `motor` | not tried | | |
| `mpu6050` | Raspberry Pi Pico W | A kit's sensor at rest, sold as an MPU6050 and by its answer an MPU-6515; in other positions an earlier form | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9`, `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b` |
| `radio` | BBC micro:bit V2 and Nordic nRF52840 Dongle | Numbers went both ways. The micro:bit heard 60 of 60 | `records:measurements/2027-01-02-a-flood-of-packets-on-a-micro-bit.md@5a76dbc` |
| `registers` | Raspberry Pi Pico W | Under `mpu6050` | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9`, `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b` |
| `robot` | not tried | | |
| `screen` | Raspberry Pi Pico W | `Screen.print` on a kit's SSD1306, by eye. An earlier form: text and a graph too | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6`, `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9`, `records:measurements/2026-12-28-the-library-screen-on-a-pico.md@216aaac` |
| `screen` | LilyGO T-Deck | An earlier form: pictures, text and `Screen.frame` on its color screen, of which a person looked at one picture | `records:measurements/2026-12-31-drawing-on-a-t-deck.md@8bf9630`, `records:measurements/2026-12-28-first-runs-on-a-t-deck.md@458af0a` |
| `servo` | Raspberry Pi Pico W | A kit's servo of 9 g followed a knob, by eye, with `steady.sml` of the record, which keeps to angles from 10 to 170 | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@6855942` |
| `sound` | LilyGO T-Deck | In `piano` and `wall`, by ear; loudness and pitch were not measured | `records:measurements/2027-01-01-the-t-decks-speaker-first-heard.md@3ffb5f3` |
| `spleen` | LilyGO T-Deck | The letters of `screen`, readable in all four sizes | `records:measurements/2026-12-28-first-runs-on-a-t-deck.md@458af0a` |
| `stepper` | not tried | | |
| `strip` | Adafruit Feather RP2040 DVI | `rainbow` on the board's own LED, one pixel, by eye. | `records:measurements/2027-01-01-seen-by-the-owner-panel-games-and-feather.md@e8a5a5e` |
| `strip` | Raspberry Pi Pico W | `rainbow` on a kit's ring of 16 color LEDs, by eye | `records:measurements/2027-01-01-the-kit-on-the-pico-wh.md@2988df6` |
| `tone` | BBC micro:bit V2 | A chime of nine notes from its speaker, by ear | `records:measurements/2027-01-02-the-micro-bits-speaker-first-heard.md@5a8e080` |
| `veml7700` | not tried | | |
| `voice` | BBC micro:bit V2 and Nordic nRF52840 Dongle | Four seconds of silence went to the other board and back, whole. A person heard their own voice come back, quiet and noisy | `records:measurements/2027-01-02-the-parrot-and-the-hangs-of-a-microbit.md@0e4305b`, `records:measurements/2027-01-02-voices-first-recorded-by-a-micro-bit-and-a-t-deck.md@c0f6201` |
| `voice` | LilyGO T-Deck and Nordic nRF52840 Dongle | Ten voices of four seconds, silent ones, went each way with an earlier form of the T-Deck's firmware. Of 1,330 parts three and one were missing. Nobody has heard a voice | `records:measurements/2027-01-02-the-t-decks-bluetooth-first-run.md@8721450` |

## What needs no library

| What | Board | Seen | Record |
|---|---|---|---|
| A potentiometer | Raspberry Pi Pico W | The whole turn of its knob | `records:measurements/2026-12-28-first-real-parts-on-a-pico.md@ff93f9b` |
| A panel of color LEDs | Pimoroni Interstate 75 W | `flames`, by eye | `records:measurements/2026-12-26-rp2350-on-two-boards.md@6b895d6` |
| Random draws | Nordic nRF54L15-PDK | Ten starts, ten different first draws | `records:measurements/2026-12-31-what-the-nrf54l15-owed.md@42b4e04` |
| Random draws | Nordic nRF52840 Dongle | The same | `records:measurements/2026-12-31-serial-failure-cases-on-three-boards.md@e8e2ac0` |
| Random draws | LilyGO T-Deck | The same | `records:measurements/2026-12-31-loads-resets-and-the-watchdog-on-a-t-deck.md@5561176` |
| The chip's temperature | Nordic nRF54L15-PDK | Read, with a test firmware; compared with no thermometer | `records:measurements/2026-12-25-chip-temperature-under-zephyr-on-the-nrf54l15.md@3898c9d` |
| The chip's temperature | Nordic nRF52840 Dongle | Read by `beacon`; compared with no thermometer | `records:measurements/2026-12-31-examples-with-nobody-there.md@0af2ea9` |
| The chip's temperature | Raspberry Pi Pico W | Read once a second by the program of its page; compared with no thermometer | `records:measurements/2026-12-31-the-temperature-of-a-picos-chip.md@11df069` |
| The chip's temperature | Raspberry Pi Pico 2 | The same, under each of its two kinds of cores | `records:measurements/2026-12-31-the-temperature-of-a-picos-chip.md@11df069` |
| An analog read | Nordic nRF54L15-PDK | A pad's own levels, with a test firmware | `records:measurements/2026-12-25-analog-read-under-zephyr-on-the-nrf54l15.md@4c99f9f` |
| An analog read | Raspberry Pi Pico W | A pad's own levels, and a knob that nobody turned, with a test firmware | `records:measurements/2026-12-31-what-one-analog-read-of-a-pico-may-be-off-by.md@79d0412` |
| An analog read | Raspberry Pi Pico 2 | A pad's own levels, under each of its two kinds of cores, with a test firmware; no knob was wired | `records:measurements/2026-12-31-analog-inputs-of-a-pico-2.md@608c8c4` |
| A wave | Raspberry Pi Pico 2 | The length of each pulse, measured inside the chip, under each of its two kinds of cores, with a test firmware; no light, servo or buzzer was wired | `records:measurements/2026-12-31-waves-on-a-pico-2.md@76d3031` |
| The signal of a color LED strip | Raspberry Pi Pico 2 | Read back from its own pin, in the same way; no strip was wired | `records:measurements/2026-12-31-a-strips-signal-on-the-pico-2.md@7c8a21e` |
| A knob, a servo or a strip of color LEDs, on a Pico 2 | not tried | | |
| An LED on a pin | not tried | | |
| An MCP3008, on SPI | not tried | | |
| A GPS module, on a serial line | not tried | | |
| A motion detector, a relay and a rain plate | not tried | | |
