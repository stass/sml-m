# Text on a small screen

Many kits have a black screen the size of a stamp, called an OLED: 0.96 inches across, 128 by 64 dots,
four pins. The library `oled` writes four lines of large text on it, ten characters each. It needs two
wires beside power and ground.

**These boards run this:** every board with an RP2040 or an RP2350, such as the Pico and the Pico 2,
and the micro:bit V2 at its edge. It has run
with a kit's screen on a Raspberry Pi Pico.

The library is for screens whose chip is an **SSD1306**, which the shop's page names. A screen of
1.3 inches looks the same and often has another chip, an SH1106. The library does not promise to
work with that one: expect a picture that is shifted or full of dots. There are no pictures,
lines or smaller letters yet.

## The program

This shows the temperature and the humidity that a DHT11 measures, every two seconds:

```sml
(* The room's temperature and humidity on a small screen, read every two seconds.  A
   screen that does not answer is looked for again each second. *)
fun tenths thousandths =
  (if thousandths < 0 then "-" else "") ^ Int.toString (abs thousandths div 1000)
  ^ "." ^ Int.toString (abs thousandths mod 1000 div 100)

fun lines climate =
  case Dht11.read climate of
    Ok {temperature, humidity} => (tenths temperature ^ " C", Int.toString (humidity div 1000) ^ " %")
  | Err _ => ("no sensor", "")

fun find (climate, screen) =
  case Oled.start screen of
    Ok oled => show (climate, screen, oled)
  | Err _ => (Process.sleep (Time.fromSeconds 1); find (climate, screen))

and show (climate, screen, oled) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val (upper, lower) = lines climate
  in
    case (Oled.text (oled, 0, upper), Oled.text (oled, 1, lower)) of
      (Ok (), Ok ()) => show (climate, screen, oled)
    | _ => find (climate, screen)
  end

fun main ({climate : Pulse.line, screen : I2c.device}, _) = find (climate, screen)
```

The project file names the two libraries, the pin of the sensor and the screen:

```toml
libraries = ["dht11", "oled"]

[devices]
climate = { at = "PULSES", line = "GP17" }
screen = { at = "I2C", address = 0x3C, speed = 400000 }
```

On a micro:bit the sensor's `line` is `"P1"`.

This is [`examples/screen`](../../examples/screen/screen.sml). `smlm run` puts it on the board.

* `Oled.start screen` sets the screen up and makes it dark. `Ok oled` is the started screen, which
  the other two functions take.
* `Oled.text (oled, 0, "22.6 C")` puts a text on a line. The lines are 0, 1, 2 and 3, from the top.
  A shorter text leaves the rest of its line dark, so a new text wipes the old one. Of a longer one
  you see the first ten characters.
* `Oled.clear oled` makes all four lines dark.
* It has the letters, the digits and the signs of an English keyboard. Anything else is an
  empty box for each of its bytes: `°` and `é` are two boxes each.
* All three answer `Ok`, or `Err` with what went wrong ([below](#when-it-does-not-work)). After an
  `Err`, start the screen again, as `find` does in the program.
* A text takes about 30 thousandths of a second, and about 15 with `speed = 400000`: worked out, not
  measured. All parts on the same two wires must state that speed, or the bus runs at the usual one
  ([more](i2c.md#a-faster-bus)).

## The wiring

Unplug the USB cable first.

**Read the words beside the screen's pins before you join them.** On some of these screens `GND` and
`VCC` are the other way round from the picture in the kit's book, and a screen that gets its power
backwards can be destroyed.

**Use 3.3 V only, never `VBUS`** or another 5 V pin: the screen's board pulls its two wires up to
what it is fed, and 5 V there can destroy the Pico.

| Screen | Raspberry Pi Pico or Pico 2 | micro:bit V2 |
|---|---|---|
| `GND` | `GND`, pin 38: right side, third from the top | `GND` |
| `VCC` or `VDD` | `3V3`, pin 36: right side, fifth from the top | `3V` |
| `SDA` | `GP4`, pin 6: left side, sixth from the top | `20` |
| `SCL` or `SCK` | `GP5`, pin 7: left side, seventh from the top | `19` |

The top of the Pico is its USB socket. For the DHT11 see
[the page on temperature and humidity](climate.md#the-wiring); both parts can share `3V3`.
Other parts on two wires, such as a motion sensor, join the same two pins as the screen.

## When it does not work

The program looks for the screen again each second and does not say why it failed. To see it, write
`Err error =>` for the `Err _ =>` in `find` and put this line in front of its `Process.sleep`, with a
`;` between the two; `smlm run` then shows the word:

```sml
Log.line (case error of Oled.NoAnswer => "NoAnswer" | Oled.Bus => "Bus" | Oled.Unexpected => "Unexpected")
```

| What you see | What to look at |
|---|---|
| The screen stays dark, and `start` answers `Err NoAnswer` | Nothing answers at this address. Look at the four wires. Then try `address = 0x3D` in the project file, which some screens have. A back that says `0x78` means `0x3C`, and `0x7A` means `0x3D` |
| `Err Bus` | A wire touches another, or `SDA` and `SCL` are joined to each other |
| `Err Unexpected` | The screen answered and says that it is not lit: it lost its power for a moment and forgot how it was set up, or it is another part. Start it again |
| It works at first and then fails now and then | Shorter wires, or leave `speed = 400000` out |
| `no sensor` on the first line | The screen works; the sensor does not answer. See [its page](climate.md) |
| A picture that is shifted, or a stripe of random dots at one side | The chip is probably an SH1106 |
