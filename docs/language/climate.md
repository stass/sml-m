# Measuring temperature and humidity

A DHT22 (also sold as AM2302) and a DHT11 are the small white or blue boxes with a grille that
many kits have. Each measures the air's temperature and humidity and sends both over one wire.
The libraries `dht22` and `dht11` read them. Which of the two you have is on the shop's page, and
often on the box.

A third sensor, the BME280, also measures the pressure of the air. It is wired otherwise, and has
[a part of this page of its own](#a-bme280-the-pressure-of-the-air-too).

**These boards run this:** every board with an RP2040 or an RP2350, such as the Pico and the
Pico 2, and the micro:bit V2, the nRF52840 Dongle and the nRF54L15-PDK. It has
been tried with a real part on a Raspberry Pi Pico W: the DHT11 of a kit.

## The program

```sml
fun main {climate : Dht11.sensor} =
  Log.line (Int.toString (Dht11.fahrenheit climate) ^ " F")
```

The project file names the library and the pin of the sensor's data leg:

```toml
libraries = ["dht11"]

[devices]
climate = { at = "PULSES", line = "GP17" }
```

`smlm run` puts it on the board and shows what it says after two seconds, such as `main: 72 F`.
For a DHT22 write `dht22` in the project file and `Dht22` in the program.

* `Dht11.fahrenheit climate` is the temperature in degrees Fahrenheit, `Dht11.celsius climate` in
  degrees Celsius, and `Dht11.percent climate` the humidity in percent. Each is the nearest whole
  number. A minus sign is written `~`.
* **The call waits for the sensor**, and the next line of the program does not run before there is a
  number. It always waits the two seconds that the sensor wants before it is asked. Where no sensor
  answers it says one line, such as `main: no DHT11 answers: look at its three wires`, and asks
  again every two seconds until one does. Then the program goes on by itself.
* That is right for a program that does nothing but this. One that has other work, such as a
  button or a motor, uses [`Dht11.read`](#temperature-and-humidity-at-once).
* The sensor gives what it measured before you asked, so the first number after a long pause is an
  old one.

To go on for ever, let a function call itself. This is
[`examples/climate`](../../examples/climate/climate.sml), which says a number every two seconds:

```sml
fun run climate =
  ( Log.line (Int.toString (Dht11.fahrenheit climate) ^ " F")
  ; run climate )

fun main {climate : Dht11.sensor} = run climate
```

## Temperature and humidity at once

Each of the calls above waits its two seconds and gives one number. So a program that shows the
temperature and the humidity with them waits four seconds for the two, and they come from two
measurements. `Dht11.read` gives both numbers of one measurement. It asks once and never waits for
a sensor that is not there, so the program says what happens then. This one writes the line that
the plain calls write, at every reading that fails:

```sml
(* The room's temperature and humidity, every five seconds. *)

(* The nearest whole number to so many thousandths. *)
fun whole thousandths = (thousandths + 500) div 1000

fun run climate =
  ( Process.sleep (Time.fromSeconds 5)
  ; case Dht11.read climate of
      Ok {temperature, humidity} =>
        Log.line (Int.toString (whole temperature) ^ " C, " ^ Int.toString (whole humidity) ^ " %")
    | Err error => Log.line (Dht11.explain error)
  ; run climate )

fun main {climate : Dht11.sensor} = run climate
```

* `Dht11.read climate` gives the temperature in thousandths of a degree Celsius and the
  humidity in thousandths of a percent: 21400 is 21.4 °C. A DHT22 measures from -40 to 80 °C
  and tells tenths. A DHT11 measures from -20 to 60 °C, or from 0 to 50 in older ones, and its
  humidity in whole percents.
* **Wait two seconds before the first reading and between two.** `read` does not wait for
  you: a sensor that is asked sooner may give no answer. After a long pause read twice, two seconds
  apart, and keep the second.

* `Dht11.explain error` is the sentence that the plain calls write. A program that does something else for one of the two errors
  names them, `Err Dht11.NoAnswer` and `Err Dht11.Unexpected`.

## A BME280: the pressure of the air too

A BME280 measures temperature, humidity and air pressure, and is wired by the four wires of
[an I2C bus](i2c.md#wiring). The library `bme280` reads it, on every board with such a bus but a T-Deck.
**It has not been tried with a real part.** The library follows its maker's data sheet, and was tested
against a part that a program plays. If you have one, tell us what it says.

```sml
fun main {climate : Bme280.sensor} =
  Log.line (Int.toString (Bme280.fahrenheit climate) ^ " F")
```

```toml
libraries = ["bme280"]

[devices]
climate = { at = "I2C", address = 0x76 }
```

* `Bme280.celsius`, `Bme280.fahrenheit` and `Bme280.percent` are as those of the DHT11 above, and
  `Bme280.hectopascals climate` is the pressure in hectopascals, which are the same as millibars. Each
  call measures anew and waits as those do, but without the two seconds: a call takes some thirty
  thousandths of a second.
* **The pressure is that of the place where the sensor is.** A weather report states what it would be at
  the level of the sea, which is some 12 hectopascals more for each 100 meters that you are above it.
* `Bme280.read climate` gives all three of one measurement, `Ok {temperature, humidity, pressure}`,
  in thousandths of a degree Celsius, of a percent and of a hectopascal, or an `Err`.
  [`examples/weather`](../../examples/weather/weather.sml) says them every ten seconds.
* Use 3.3 V, never 5 V. If nothing answers at 0x76, write `address = 0x77`: it is one of the two.

| The plain calls say | `read` gives | What to look at |
|---|---|---|
| `no climate sensor answers: ...` | `Err NoAnswer` | The four wires, and then the address |
| `the climate sensor's wires fail: ...` | `Err Bus` | A wire touches another or is held low |
| `the part that answers is no BME280, or loses its power: ...` | `Err Unexpected` | Many boards that are sold as a BME280 bear a BMP280, which looks the same and measures no humidity: the library does not read it. If it is the right one, its power wire is loose. A number outside what the part can measure is told so too |

## When it does not work

| The plain calls say | `read` gives | What to look at |
|---|---|---|
| `no ... answers: ...` | `Err NoAnswer` | Nothing answered. A wire is loose, the resistor is missing, the sensor has just got its power, or the program asks for a DHT22 and it is a DHT11 |
| `the ...'s answer is not right: ...` | `Err Unexpected` | Something answered and it was not a whole, correct reading, so you get none. The next one may be right. If it comes every time, the sensor may be the other of the two, the data wire may touch `GND`, or the wire is too long |

A plain call says a line once and then goes on asking in silence. So a line with no number behind it
means that the sensor still does not answer.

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
