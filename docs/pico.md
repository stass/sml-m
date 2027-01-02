# Raspberry Pi Pico and Pico W pinout

Lay the board down with its USB socket at the top and its parts facing you. Pin 1 is at the top left. Count down the
left side to 20, go across to 21 at the bottom right, and count up to 40 beside the socket. **`GP16` is pin 21, at the
bottom right.** A program uses the name, never the number: the number only tells you where to count to. On a Pico W
every pin has the same name and place.

![The 40 pins of the Pico from above, each with its number and its name; the two tables below say the same](pictures/pico_pins.svg)

| In the picture | What it is |
|---|---|
| A name on a pale ground | A pin for your program: a light, a button, a sensor |
| A name on red | It gives power, or takes it. Look twice before you join a wire |
| A name on black, and a hole with corners | `GND` or `AGND`, ground. It closes every circuit |
| A name in a broken line | Leave it free |
| `SDA`, `SCL` | The two wires of I2C, where most programs have them |
| `SCK`, `MOSI`, `MISO` | The clock, the data out and the data in of SPI |
| `TX`, `RX` | A serial line: this pin sends, or this pin receives |
| `A0`, `A1`, `A2` | The pin can measure a voltage |

## The names are printed on the underside

Turn the board over as you turn a page, with the socket still at the top: now pin 1 is at the **right**.

![The underside of the Pico: pin 1 at the top right, pin 40 at the top left](pictures/pico_pins_below.svg)

At each end three names stand closer together than their holes, and the name beside the second hole belongs to the
first. Count the holes there: the third from each end is ground, and has corners.

## Each pin

Every pin whose name begins with `GP` can switch a light, read a button, dim a light or turn a servo with a wave, light
a strip of color LEDs, and hear a sensor that answers in pulses. The tables say what a pin has beside that.

### The left side, from the top

| Pin | Name | What it has of its own | On I2C | Shares its wave with |
|---|---|---|---|---|
| 1 | **GP0** | serial line 1, sends | SDA, with `GP1` | `GP1`, `GP16`, `GP17` |
| 2 | **GP1** | serial line 1, receives | SCL, with `GP0` | `GP0`, `GP16`, `GP17` |
| 3 | **GND** | Ground. Each part needs a way to one of these | | |
| 4 | **GP2** | | SDA, with `GP3` | `GP3`, `GP18`, `GP19` |
| 5 | **GP3** | | SCL, with `GP2` | `GP2`, `GP18`, `GP19` |
| 6 | **GP4** | serial line 2, sends | SDA, with `GP5` | `GP5`, `GP20`, `GP21` |
| 7 | **GP5** | serial line 2, receives | SCL, with `GP4` | `GP4`, `GP20`, `GP21` |
| 8 | **GND** | Ground. Each part needs a way to one of these | | |
| 9 | **GP6** | | SDA, with `GP7` | `GP7`, `GP22` |
| 10 | **GP7** | | SCL, with `GP6` | `GP6`, `GP22` |
| 11 | **GP8** | serial line 2, sends | SDA, with `GP9` | `GP9`, `LED` |
| 12 | **GP9** | serial line 2, receives | SCL, with `GP8` | `GP8`, `LED` |
| 13 | **GND** | Ground. Each part needs a way to one of these | | |
| 14 | **GP10** | | SDA, with `GP11` | `GP11`, `GP26`, `GP27` |
| 15 | **GP11** | | SCL, with `GP10` | `GP10`, `GP26`, `GP27` |
| 16 | **GP12** | serial line 1, sends | SDA, with `GP13` | `GP13`, `GP28` |
| 17 | **GP13** | serial line 1, receives | SCL, with `GP12` | `GP12`, `GP28` |
| 18 | **GND** | Ground. Each part needs a way to one of these | | |
| 19 | **GP14** | | SDA, with `GP15` | `GP15` |
| 20 | **GP15** | | SCL, with `GP14` | `GP14` |

### The right side, from the top

| Pin | Name | What it has of its own | On I2C | Shares its wave with |
|---|---|---|---|---|
| 40 | **VBUS** | 5 V from the USB cable. It feeds a small servo or a short strip. Never join it to a GP pin | | |
| 39 | **VSYS** | What the board runs from. A battery of 1.8 to 5.5 V can feed the board here while no USB cable is in it | | |
| 38 | **GND** | Ground. Each part needs a way to one of these | | |
| 37 | **3V3_EN** | Not a supply: joined to GND it turns the board off. Leave it free | | |
| 36 | **3V3** | 3.3 V out, for sensors, screens and knobs: less than 300 mA for all of them together | | |
| 35 | **ADC_VREF** | What a voltage at GP26, GP27 and GP28 is measured against. Leave it free | | |
| 34 | **GP28** | reads a voltage; also called `A2`; serial line 1, sends | | `GP12`, `GP13` |
| 33 | **AGND** | Ground too, the best one for a knob at GP26, GP27 or GP28 | | |
| 32 | **GP27** | reads a voltage; also called `A1` | SCL, with `GP26` | `GP10`, `GP11`, `GP26` |
| 31 | **GP26** | reads a voltage; also called `A0` | SDA, with `GP27` | `GP10`, `GP11`, `GP27` |
| 30 | **RUN** | Joined to GND for a moment it starts the board again. Otherwise leave it free | | |
| 29 | **GP22** | | | `GP6`, `GP7` |
| 28 | **GND** | Ground. Each part needs a way to one of these | | |
| 27 | **GP21** | serial line 2, receives | SCL, with `GP20` | `GP4`, `GP5`, `GP20` |
| 26 | **GP20** | serial line 2, sends | SDA, with `GP21` | `GP4`, `GP5`, `GP21` |
| 25 | **GP19** | SPI, data out | SCL, with `GP18` | `GP2`, `GP3`, `GP18` |
| 24 | **GP18** | SPI, clock | SDA, with `GP19` | `GP2`, `GP3`, `GP19` |
| 23 | **GND** | Ground. Each part needs a way to one of these | | |
| 22 | **GP17** | serial line 1, receives | SCL, with `GP16` | `GP0`, `GP1`, `GP16` |
| 21 | **GP16** | SPI, data in; serial line 1, sends | SDA, with `GP17` | `GP0`, `GP1`, `GP17` |

- **Shares its wave with:** of these pins and this one, only one at a time dims a light, turns a servo or plays a tone.
  `smlm run` refuses a second. For everything else they are free. `LED` is the light on a Pico.
- **On I2C:** a program has one such pair, and many parts on it, each with its own address.
- **Serial line:** there are two, and a program has one pin that sends and one that receives on each.

## What to write for a pin

The [project file](language/project-file.md) has one line for each pin that the program uses. The name before the `=` is
yours.

| You join | The line, under `[devices]` | Its type in the program | More |
|---|---|---|---|
| A light, a relay | `light = "GP15"` | `Pin.output` | [Every device](language/every-device.md#pins) |
| A button | `button = { at = "GP14", pull = "up" }` | `Pin.input` | [Buttons](language/buttons.md) |
| A motion detector | `motion = { at = "GP14", pull = "none" }` | `Pin.input` | [Detectors and relays](language/relay-and-detectors.md) |
| A light that dims, a servo, a buzzer | `servo = "GP16"` | `Pwm.output` | [Servos and motors](language/motors.md), [tunes](language/tones.md) |
| A strip of color LEDs | `strip = { at = "GP15", pixels = 30 }` | `ColorLed.strip` | [Color LEDs](language/color-leds.md) |
| A sensor that answers in pulses | `sensor = { at = "PULSES", line = "GP17" }` | `Pulse.line` | [DHT11 and DHT22](language/climate.md), [HC-SR04](language/distance.md) |
| A knob, a joystick | `knob = "GP26"` | `Analog.input` | [Voltages](language/analog.md) |
| A screen or a sensor on I2C | `screen = { at = "GP4/GP5", address = 0x3C }` | `I2c.device` | [Screens](language/screens.md), [sensors](language/i2c.md) |
| A part on SPI | `chip = { at = "SPI", select = "GP17" }` | `Spi.device` | [SPI](language/spi.md) |
| A part that sends on a serial line, such as a GPS module | `gps = "GP5"` | `Stream.reader` | [Serial lines](language/serial.md) |
| A part that hears a serial line | `printer = "GP4"` | `Stream.writer` | The same page |

`"I2C"` is a shorter way to write `"GP4/GP5"`. The temperature of the chip itself is `"TEMPERATURE"`, with
[a page of its own](language/temperature.md), and needs no pin.

A number that the board still has after it was unplugged, such as a best score, needs no pin either:
[a line under `[store]`](language/every-device.md#a-number-that-stays-without-power) keeps it.

## What can break the board

- **A `GP` pin takes 3.3 V at the most.** What counts is what a part sends back, and a part that runs on 5 V may send 5 V.
  So feed it from `3V3`, pin 36, unless its page here says `VBUS`. [The HC-SR04](language/distance.md#the-wiring) comes
  in two kinds, and the one for 5 V is the wrong one to buy.
- **`VBUS` is 5 V, and `VSYS` nearly that, while the USB cable is in.** A wire slips: take out the cable, and
  the battery if there is one, before you move a wire.
- **Never feed the board twice.** While the USB cable is in, a battery at `VSYS` needs a Schottky diode in its own wire,
  which lets the current only towards the board.
- **A lithium battery needs a protection of its own** against charging and emptying it too far and against a short
  circuit. Without one it can catch fire.
- **`3V3_EN` is not `3V3`.** It is the hole beside it. Joined to ground it turns the board off.
- **An LED needs a resistor**, 220 to 1000 ohms, in the same wire. Without one it can ruin itself and the pin.
- **A pin that a program switches on is joined to no supply and no ground**, and to no second pin that is switched, but
  only to a part.
- **A plain motor never goes straight to a pin.** It takes its power elsewhere, and its ground joins the board's:
  [motors](language/motors.md).

## Pico or Pico W

| | Pico | Pico W |
|---|---|---|
| The 40 pins | The same | The same |
| The small light on the board | `led = "LED"` | On the radio's chip: no program can use it. Join a light of your own |
| The chip's GPIO 23, 24, 25 and 29 | At no pin: they serve the supply, the USB cable and the light | At no pin: they lead to the radio |
| The three contacts for a debugger | At the end across from the socket | In the middle of the board |
| Wi-Fi and Bluetooth | None | The board has them, and SML/M does not use them yet |
| SML/M's file | `smlmicro-0.1-dev-pico.uf2` | The same file |

An H at the end of the name, as in Pico WH, says that the pins are soldered on.

## The first program

[The first page of the guide](guide/1-first-blink.md) goes from the box to a blinking light: the download, the button
BOOTSEL, which puts SML/M on the board once, and an LED with its resistor at `GP15`. What is on the board then is this:

```toml
[devices]
led = "GP15"
```

```sml
fun blink led =
  ( Pin.set (led, true)
  ; Process.sleep (Time.fromMilliseconds 250)
  ; Pin.set (led, false)
  ; Process.sleep (Time.fromMilliseconds 250)
  ; blink led )

fun main {led : Pin.output} = blink led
```

`smlm run` builds it and puts it on the board. To move the light to another pin, move the wire and change `"GP15"`.

[Raspberry Pi Pico projects](tutorials/raspberry-pi-pico-projects.md) has what to make next, many of them to be tried in the
browser first.

**Tried on the Raspberry Pi Pico:** Programs run on a Pico W, and a kit's small screen, distance sensor, motion sensor, DHT11, knob, joystick, servo and ring of color LEDs work with it. A plain Pico was not tried.

## What the chip has and SML/M does not use

| The chip has | A program gets |
|---|---|
| Two I2C buses | One, on a pair of your choice |
| Two SPI buses, on several pins | One, on `GP16`, `GP18` and `GP19` |
| Two waves for each counter, with one period | One for each counter: up to eight at once |
| State machines that you can program (PIO) | None for programs of your own. SML/M makes the signals of a strip and the pulses of a sensor with them |
| A second core | Nothing: it sleeps |

## When it does not work

| What you see | What to look at |
|---|---|
| The light stays dark | The pin: number 15 is `GP11`, and `GP15` is number 20. Then the light: its long leg goes towards the pin |
| The board goes dead when a part is joined | Pin 37 taken for pin 36, or a wire from a supply to ground |
| `smlm run` refuses a second servo or buzzer | The two share a wave. Take a pin of another row of the table |
| `"LED"` is refused | The board is a Pico W |
| `"GP 15"` is no name that a board prints | Write it with no space: `"GP15"` |
| The board is not found | [When it does not work](guide/when-it-does-not-work.md) |
