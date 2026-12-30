# 7. A screen

At the end of this page a small screen shows the temperature and the humidity, and the Pico needs no computer
for it.

## Join the screen

**Again `3V3`, and never `VBUS` or `VSYS`.**

Unplug the Pico. **Read the names beside the screen's four pins first.** On some of these screens `GND` and
`VCC` have changed places, and a screen that gets its power the wrong way round can be destroyed.

| The screen's pin | To |
|---|---|
| `GND` | `GND`, pin 38: right side, the third from the top |
| `VCC` or `VDD` | `3V3`, pin 36: right side, the fifth from the top, where the sensor's wire is too |
| `SDA` | `GP4`, pin 6: left side, the sixth from the top |
| `SCL` or `SCK` | `GP5`, pin 7: left side, the seventh from the top |

If the row of `3V3` has no free hole, join it with a wire to an empty row, and put both parts there.

## Hello

```sh
cd ~
smlm new hello
cd hello
```

`hello.toml`:

```toml hello.toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

`I2C` is the name of a way to join parts by two wires, here `GP4` and `GP5`. Several parts can share them, so
each has a number, its address. Most of these screens have the number `0x3C`.

`hello.sml`:

```sml hello.sml
fun main {oled : I2c.device} =
  let val screen = Screen.create oled in
    Screen.print (screen, "Hello!")
  end
```

```sh
smlm run
```

```text
The program came to its end. The board is ready.
```

The screen says `Hello!`:

```text glass
Hello!
```

This program does not begin again, so it ends. The word stays on the screen. `Screen.create oled` makes a
screen of the part, and `Screen.print` writes a text on it, in the place of what was there.

## The room on the screen

Now the sensor and the screen together. `hello.toml`:

```toml hello.toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

`hello.sml`:

```sml hello.sml
fun words climate =
  Int.toString (Dht11.celsius climate) ^ " °C\n" ^ Int.toString (Dht11.percent climate) ^ " %"

fun run (climate, screen) =
  (Screen.print (screen, words climate);
   run (climate, screen))

fun main {climate : Dht11.sensor, oled : I2c.device} =
  run (climate, Screen.create oled)
```

```sh
smlm run
```

The sign `°` is on the keyboard of a Mac: with an American one hold Shift and Option and press 8. You can also leave
it out.

After four seconds the screen shows, for example:

```text glass
26 °C
33 %
```

- `words` makes a text of the two numbers. What a `fun` works out can be used like any other value.
- `\n` in a text begins a new line.

Now unplug the Pico from the computer and plug it into a phone charger. That is a thermometer, and you made
it.

## When it does not work

| What you see | What to do |
|---|---|
| `no screen answers: look at its four wires` | Look at the four wires. Then try `address = 0x3D` |
| Random dots, or a picture that is shifted to one side | The screen has another chip, often an SH1106, which this library does not know |
| The first program works, and the second shows nothing | The sensor does not answer. The terminal says so: see [page 6](6-a-sensor.md#when-the-sensor-does-not-answer) |

Next: [Where to go next](8-where-to-go-next.md)
