# Measuring temperature and humidity

A DHT22 (also sold as AM2302) and a DHT11 are the small white or blue boxes with a grille that
many kits have. Each measures the air's temperature and humidity and sends both over one wire.
The libraries `dht22` and `dht11` read them. Which of the two you have is on the shop's page, and
often on the box.

**These boards run this:** every board with an RP2040 or an RP2350, such as the Pico and the
Pico 2, and the micro:bit V2, the nRF52840 Dongle and the nRF54L15-PDK. It has
been tried with a real part on a Raspberry Pi Pico: the DHT11 of a kit.

## The program

```sml
(* The room's temperature and humidity, every five seconds. *)
fun run climate =
  ( Process.sleep (Time.fromSeconds 5)
  ; case Dht22.read climate of
      Ok {temperature, humidity} =>
        Log.line (Int.toString (Int.quot (temperature, 1000)) ^ " C, " ^ Int.toString (humidity div 1000) ^ " %")
    | Err Dht22.NoAnswer => Log.line "no sensor answers"
    | Err Dht22.Unexpected => Log.line "the reading did not check"
  ; run climate )

fun main ({climate : Pulse.line}, _) = run climate
```

The project file names the library and the pin of the sensor's data leg:

```toml
libraries = ["dht22"]

[devices]
climate = { at = "PULSES", line = "GP17" }
```

This is [`examples/climate`](../../examples/climate/climate.sml). `smlm run` puts it on the
board and shows what it says, such as `main: 21 C, 48 %`. A minus sign is written `~`.
For a DHT11 write `dht11` in the project file and `Dht11` in the program.

* `Dht22.read climate` gives the temperature in thousandths of a degree Celsius and the
  humidity in thousandths of a percent: 21400 is 21.4 °C. A DHT22 measures from -40 to 80 °C
  and tells tenths. A DHT11 measures from -20 to 60 °C, or from 0 to 50 in older ones, and its
  humidity in whole percents.
* **Wait two seconds before the first reading and between two.** The library does not wait for
  you: a sensor that is asked sooner may give no answer. The sensor gives what it measured
  before you asked, so after a long pause read twice, two seconds apart, and keep the second.
* `Err NoAnswer`: nothing answered. A wire is loose, the resistor is missing, the sensor has just
  got its power, or it is a DHT11 and the program asks for a DHT22.
* `Err Unexpected`: something answered and it was not a whole, correct reading, so you get none.
  Read again. If it comes every time, the sensor may be a DHT22 and the program ask for a DHT11,
  the data wire may touch `GND`, or the wire is too long.

## The wiring

**Use 3.3 V only. Never join the sensor to `VBUS` or another 5 V pin**: the resistor would then
put 5 V on the board's pin, and that can destroy the board.

A sensor on a small board of its own has three legs with their names printed beside them, in an
order that differs between makers. A bare one has four legs. Hold it with the grille towards
you and the legs down, and count from the left:

| Leg | Name | Raspberry Pi Pico or Pico 2 | micro:bit V2 |
|---|---|---|---|
| 1 | `VCC`, `VDD` or `+` | `3V3`, pin 36: right side, fifth from the top | `3V` |
| 2 | `DATA`, `OUT` or `S` | `GP17`, pin 22: right side, second from the bottom | `1`, which the project file calls `P1` |
| 3 | none: leave it free | | |
| 4 | `GND` or `-` | `GND`, pin 23: right side, third from the bottom | `GND` |

The top of the Pico is its USB socket. `GP17` is a name, not a count, and `3V3` is not its
neighbor `3V3_EN`. On the micro:bit the line is `line = "P1"`. Power it from its USB socket:
two batteries give less than the 3.3 V that the sheets ask for. Whether `3V` gives all of that from
USB is not measured, so a sensor that stays silent there may work on another board.

**A bare sensor needs a resistor** of 4.7 or 5.1 kilohms between legs 1 and 2: it pulls the wire
up while nobody pulls it down. Most sensors on a small board have one there, marked `472`,
`512` or `103`. A second one does no harm.

**On an nRF54L15-PDK the line is `P1.11`, and the board has to be set to 3.3 V first.** As
delivered its pins work at 1.8 V, too little for the sensor, and 3.3 V from the resistor would be
more than such a pin bears. Nordic's program Board Configurator, part of nRF Connect for Desktop,
changes the voltage. Then take the sensor's power from the board's own supply, `VDDIO` in
Nordic's guide, never from another.

Keep the wires shorter than a meter. Change them only with the USB cable unplugged, and since a
board starts whatever program it already holds, load this one with `smlm run` before you join
the sensor.

## What the makers' sheets do not agree on

* The pause behind power is one second in the older sheets and two in the DHT22's newest.
* The DHT11's start signal is at least 18 ms in two sheets and "1~10ms" in another. The library
  sends 20 ms.
* The pause between two readings of a DHT11 is two seconds, but one sheet asks for five where the
  reading has to be accurate.
* The DHT11's temperature is always whole in the older sheets, while parts on sale also send
  tenths. The library passes them on.
