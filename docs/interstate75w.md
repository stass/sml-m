# The Pimoroni Interstate 75 W

This board is for a panel of LEDs, and it is experimental here: **no program draws on the panel.** The file of the
download has none. Programs draw on one with a test firmware alone, until SML/M can keep the panel dark in every state
of the board. While SML/M runs, it holds the panel dark. What a program can do is light the board's own color LED, read
its three buttons, and use the two lines of its connector for sensors.

**Tried on the Pimoroni Interstate 75 W:** `flames` burns on a panel of 64 by 32 LEDs, and an earlier form of the tutorial's Asteroids-style game ran on it, so far with a test firmware and not with a file of the download.

Nothing else of this page is tried on it; [the list](tried.md) has every board. If something else happens, please
report it.

It is for an Interstate 75 W whose chip is an RP2350. There was one with an RP2040 before it, for which there is no file:
the chip's name is printed on the chip.

## Put SML/M on the board, once

You need a USB cable that carries data and SML/M's directory for your computer:
[Get SML/M](guide/1-first-blink.md#1-get-smlm).

**If a panel is plugged in, take it off first, or cut the supply that it has of its own.** While the board waits for a
file, nothing of SML/M's runs yet, and the panel can light up with whatever it holds, which can take more current than a
USB port gives. Do so whenever you hold BOOT.

Unplug the board. Hold its button BOOT down, plug the cable in, and let go. Then, in SML/M's directory:

```sh
export PATH="$PWD/bin:$PATH"
picotool load -v -x firmware/smlmicro-0.1-dev-interstate75w.uf2
```

It ends by saying that the board was restarted. Take no other board's file: this one would take a Pico 2's too, and
use its pins wrongly.

## A light

The board's own light is a color LED, which a plain blinking program cannot drive. Take the
candle from the examples. In SML/M's directory:

```sh
cp -R examples/candle ~/my_candle
cd ~/my_candle
```

In `candle.toml` write `"LED"` for `"NEOPIXEL"`:

```toml
[devices]
led = "LED"
```

Then `smlm run`, and the light flickers as a candle does.

| Name | What it is |
|---|---|
| `LED` | The color LED |
| `A`, `B`, `BOOT` | The three buttons, which read `false` while pressed. With `pull = "up"` |
| `SDA`, `SCL` | The two lines of the connector for sensors, as plain pins |

## The rest

The chip is the Pico 2's, and so is what that page says of
[the second file](pico2.md#what-the-chip-has-and-smlm-does-not-use), of
[troubles](pico2.md#when-it-does-not-work) and of
[a button that no longer wakes the board](pico2.md#if-the-button-no-longer-wakes-the-board).
