# 8. Where to go next

## Change what you have

You know enough for this one: the light of page 1 comes on when the room is warmer than 25 degrees. Join the
LED as on page 1 and the sensor as on page 6.

```sh
cd ~
smlm new warm
cd warm
```

```toml warm.toml
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }
led = "GP15"
```

```sml warm.sml
fun run (climate, led) =
  (Pin.set (led, Dht11.celsius climate > 25);
   run (climate, led))

fun main {climate : Dht11.sensor, led : Pin.output} = run (climate, led)
```

```sh
smlm run
```

`Dht11.celsius climate > 25` is `true` or `false`, and that is what `Pin.set` wants to know.

Two more to try by yourself:

- Show the presses of page 5 on the screen of page 7.
- Make the light beat, and let a press choose a faster beat.

## Try an example

SML/M's directory has more programs in `examples/`. Copy one, look into its `.toml` file, which says what
to join to which pin, and run it. Many are written for an Adafruit KB2040, whose pins have names such as
`D7`: write a pin of your Pico there. This one plays a tune. It needs a passive
piezo buzzer between `GP16`, pin 21 (right side, the last one at the bottom), and `GND`. **Take no loudspeaker and no
magnetic buzzer:** a coil can damage the Pico. [How to tell them apart](../language/tones.md#what-to-wire).

In the place of `DIRECTORY` write the name of SML/M's directory:

```sh
cp -R ~/DIRECTORY/examples/tune ~/chime
cd ~/chime
```

```toml from
speaker = { at = "D9", end = "low" }
```

```toml to
speaker = { at = "GP16", end = "low" }
```

```sh
smlm run
```

## Join another part

Each of these pages shows how to join one part, and a program for it. Each says whether the part was tried.

| Part | Page |
|---|---|
| Distance, with an HC-SR04 | [Measuring a distance](../language/distance.md) |
| A strip of color LEDs | [Lighting a strip of color LEDs](../language/color-leds.md) |
| A knob, or another part that gives a voltage | [Reading a voltage](../language/analog.md) |
| A servo or a motor | [Servos, motors and a robot](../language/motors.md) |
| A piezo buzzer | [Playing a tune](../language/tones.md) |
| A motion detector, a relay or a rain plate | [A motion detector, a relay and a rain plate](../language/relay-and-detectors.md) |
| The motion sensor MPU6050 | [Sensors on two wires](../language/i2c.md) |
| The motion sensor inside a micro:bit V2 | [A marble that rolls](../microbit.md#a-marble-that-rolls) |
| Pictures, bars and graphs on the screen | [Text and pictures on a small screen](../language/screens.md) |

## Know more

[Everything about SML/M, page by page](../language/README.md) leads to every page. These are good ones to begin with:

- [`smlm`, command by command](../smlm.md): looking for mistakes without a board, and what its messages mean.
- [The language, piece by piece](../language/the-language.md): lists, choices, kinds of your own, and what to
  write if you know another language.
- [Programs with libraries](../language/programs-with-libraries.md): one part, then two, then a tune beside them.
- [Reading a button](../language/buttons.md): a button that wakes the program, in the place of one that is
  asked again and again.
- [Waiting for messages](../language/waiting.md): processes that send each other messages.
- [Every device](../language/every-device.md): what a program can do with each kind of part, and every answer.
- [What a pin does when your app ends](../language/when-your-app-ends.md): read this before you join a relay or a motor.
- [Saying a line of text](../language/log.md).
- [Numbers by chance](../language/chance.md), for a die or a game.
