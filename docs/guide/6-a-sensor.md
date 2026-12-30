# 6. A sensor

At the end of this page the terminal shows the temperature of your room, every two seconds.

## Join the sensor

**Use 3.3 V only: the pin `3V3`. Never use `VBUS` or `VSYS`.** They carry up to 5 V, and that can destroy
the Pico.

Unplug the Pico. The LED and the button can stay. The sensor goes to the other side of the Pico, the right
one:

| The sensor's leg | To |
|---|---|
| `VCC`, `VDD` or `+` | `3V3`, pin 36: right side, the fifth from the top |
| `DATA`, `OUT` or `S` | `GP17`, pin 22: right side, the second from the bottom |
| `GND` or `-` | `GND`, pin 23: right side, the third from the bottom |

**Read the names beside the legs.** Their order is not the same on every sensor, and power the wrong way round can
destroy it. Do not mix up `3V3` and its
neighbor `3V3_EN`, pin 37.

A DHT11 with four legs and no small board under it has no names, and it needs one more resistor:
[how to join that one](../language/climate.md#the-wiring).

## The program

```sh
cd ~
smlm new room
cd room
```

`room.toml`:

```toml room.toml
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }
```

The sensor answers with short pulses on one line, and this says which line that is.

`room.sml`:

```sml room.sml
fun run climate =
  (Log.line (Int.toString (Dht11.celsius climate) ^ " C");
   run climate)

fun main {climate : Dht11.sensor} = run climate
```

```sh
smlm run
```

After two seconds the first line comes, and then one every two seconds:

```text
main: 26 C
```

Hold the sensor between two fingers, and the number rises slowly.

`Dht11.sensor` is the kind of the part, as `Pin.output` is that of a light. `Dht11.celsius climate` asks the sensor, waits for the answer, and
is the temperature in degrees Celsius. For degrees Fahrenheit write `Dht11.fahrenheit`, and for the humidity of
the air, in percent, `Dht11.percent`.

## When the sensor does not answer

Then the program says so, once, and asks again every two seconds:

```text
main: no DHT11 answers: look at its three wires
```

Unplug the Pico before you touch a wire. After that, `smlm run` once more. A line now and then does no harm,
as long as numbers come too.

| What you see | What to do |
|---|---|
| `no DHT11 answers` | Compare the names beside the legs with the table. Look at `3V3` once more: is it the fifth pin from the top? |
| `the DHT11's answer is not right` | A wire is loose, or the sensor is a DHT22, a white one. Then write `dht22` in `room.toml` and `Dht22` in `room.sml` |

Next: [A screen](7-a-screen.md)
