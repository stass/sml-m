# A room thermometer: DHT11 and OLED on a Raspberry Pi Pico

A small screen on your desk shows how warm and how damp the air of the room is. It takes a Raspberry Pi Pico, a DHT11
sensor, a small OLED screen with the chip SSD1306, a breadboard and some wires: [the wiring](#the-wiring) is the same
in every language.

The program is built here in five steps, each of them whole and a few lines long. It is in SML/M, a small language for
boards like this one, and not in Python or Arduino's C++. On the website each step runs in this page, on a drawn Pico, and
two sliders change the air of the room. So you can begin with no board at all.

You can program already, in Python, JavaScript or for an Arduino. If not, [First steps](../guide/README.md) builds the
same thermometer and explains each word.

## 1. Words on the screen

![The screen says: Hello, room!](pictures/room-thermometer-1.svg)

A program has two files. The project file, `room.toml`, says what is joined to the board, and where:

```toml room.toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

The screen takes its pictures over two wires, in a way that is called I2C. `"I2C"` stands for the two pins `GP4` and
`GP5`. Several parts can share these wires, so each has an address, and most screens of this kind have `0x3C`. `speed` is
in bits a second, and is the most that this screen's chip takes.

The program, `room.sml`:

```sml room.sml
fun main {oled : I2c.device} =
  let val screen = Screen.create oled in
    Screen.print (screen, "Hello, room!")
  end
```

- It begins at `main`, which is handed what the project file lists. `oled : I2c.device` is a name from that file and, behind
  the colon, the kind of thing it is.
- `let val screen = ... in ... end` gives the name `screen` to a value, for the lines between `in` and `end`.
- `Screen.print` makes the whole screen the text. There is room for four lines of 16 characters, and `\n` in a text
  begins a new line.
- The program ends there, and the words stay.

**Try it:** write `"Hello,\nroom!"` instead of `"Hello, room!"`.

## 2. A number that changes

![The screen says: 3 s](pictures/room-thermometer-2.svg)

Each print takes the place of the one before it. So a number that changes is a loop that prints. The wires stay, and so
does `room.toml`.

```sml room.sml
fun count (screen, seconds) =
  (Screen.print (screen, Int.toString seconds ^ " s");
   Process.sleep (Time.fromSeconds 1);
   count (screen, seconds + 1))

fun main {oled : I2c.device} = count (Screen.create oled, 0)
```

- `count` does its work and then calls itself with the next number. That is the loop, and it costs no memory, however
  long it runs.
- `^` joins two texts, and `Int.toString` makes a text of a number.
- Steps that follow one another stand in parentheses, with a `;` between them.

**Try it:** count down from 10. Begin with `10` instead of `0` in the last line, and take one away instead of adding one.
What does it show after `0 s`? A minus sign is written `~`.

## 3. The sensor, and no answer from it

![The screen says: 27 degrees Celsius, 60 percent. The sensor stands beside it, and its wire leads to GP17](pictures/room-thermometer-3.svg)

The DHT11 measures the air when it is asked, and answers on one wire with a row of short pulses. The library `dht11`
asks and reads the answer. The project file gets the library's name and a line for the sensor. `"PULSES"` is the part of
the Pico that times such pulses, and `line` is the pin that the sensor is on:

```toml room.toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

A wire can be loose, so a reading is one of two things: `Ok` with the numbers, or `Err` with a reason. `case` looks which
of the two it is, and has a line for each, with a `|` between them. The `_` says that we do not care about the reason.

```sml room.sml
fun whole thousandths = (thousandths + 500) div 1000

fun words reading =
  case reading of
    Ok {temperature, humidity} =>
      Int.toString (whole temperature) ^ " °C\n" ^ Int.toString (whole humidity) ^ " %"
  | Err _ => "No reading.\nIs each wire in\nits place?"

fun run (climate, screen) =
  (Process.sleep (Time.fromSeconds 2);
   Screen.print (screen, words (Dht11.read climate));
   run (climate, screen))

fun main {climate : Dht11.sensor, oled : I2c.device} = run (climate, Screen.create oled)
```

- In the page, move the two sliders beside the board: two seconds later the screen follows.
- The sensor wants two seconds of rest before each question, so the program sleeps first.
- The numbers are thousandths: 21400 is 21.4 °C. `whole` makes the nearest whole number of one.
- **The program cannot use a temperature that is not there.** Leave the line with `Err` out, and the compiler tells you.

**Try it:** the drawn sensor always answers. To see what a loose wire looks like, write `words (Err Dht11.NoAnswer)` instead
of `words (Dht11.read climate)`.

## 4. Two things at once

![The screen says: 21 degrees Celsius, 45 percent, and below that: 3 s ago](pictures/room-thermometer-4.svg)

How old is the number that you see? If the sensor stopped answering last night, the screen should tell you. Now the
program has two things to do: wait for the sensor, which can take long, and count the seconds, which must go on.

Each gets a process: a small program of its own inside the program. They share no variables. The one with the sensor
sends its numbers to the one with the screen. The project file names them both:

```toml room.toml
libraries = ["dht11", "screen"]

[devices]
climate = { at = "PULSES", line = "GP17" }
oled = { at = "I2C", address = 0x3C, speed = 400000 }

[[process]]
entry = "main"
name = "screen"

[[process]]
entry = "sensor"
```

```sml room.sml
fun measure climate =
  (Service.send (Services.screen, (Dht11.celsius climate, Dht11.percent climate));
   measure climate)

fun sensor {climate : Dht11.sensor} = measure climate

fun words ((degrees, percent), age) =
  Int.toString degrees ^ " °C\n" ^ Int.toString percent ^ " %\n\n" ^ Int.toString age ^ " s ago"

fun show (screen, inbox, reading, age) =
  (Screen.print (screen, words (reading, age));
   case Process.receiveBy (inbox, Time.deadline (Time.fromSeconds 1)) of
     SOME newer => show (screen, inbox, newer, 0)
   | NONE => show (screen, inbox, reading, age + 1))

fun main ({oled : I2c.device}, inbox : (int * int) Process.mailbox) =
  let val screen = Screen.create oled in
    Screen.print (screen, "Measuring ...");
    show (screen, inbox, Process.receive inbox, 0)
  end
```

- `Dht11.celsius` gives a whole number and never an `Err`. If the sensor does not answer, it says so once in your computer's
  terminal and keeps asking until it does. Only the process that asked has to wait for that. The other goes on counting.
- `Services.screen` is the process with `name = "screen"`. `Service.send` puts a message into its mailbox.
- **`main` is now handed two things**: its devices, as before, and its mailbox, here called `inbox`. `int * int` is a pair of
  whole numbers, so `(int * int) Process.mailbox` is a mailbox for such pairs: a temperature and a humidity.
- `Process.receiveBy` waits one second for a message. `SOME newer` is the message, and `NONE` means that none came.
- `Dht11.celsius` and `Dht11.percent` take their two seconds each, so a pair comes every four.
- For degrees Fahrenheit write `Dht11.fahrenheit`, and `°F` instead of `°C`.

**Try it:** make the sensor slow. Let `measure` begin with `(Process.sleep (Time.fromSeconds 20); Service.send ...` instead of
`(Service.send ...`. The age climbs to 23 seconds, and not one of them is late.

## 5. Large digits and a bar

![Large on the screen: 24 degrees Celsius and 45 percent. Below it the age, and a frame that is filled to somewhat more than half](pictures/room-thermometer-5.svg)

From across the room you cannot read letters 16 dots high. Instead of one text, this step shows several pictures: digits
twice as high, and a bar that is full at 40 °C. Nothing else changes, and `room.toml` stays.

```sml room.sml
fun measure climate =
  (Service.send (Services.screen, (Dht11.celsius climate, Dht11.percent climate));
   measure climate)

fun sensor {climate : Dht11.sensor} = measure climate

val white = Color.rgb (255, 255, 255)
val frame = Screen.lines (128, 12, [[(0, 0), (127, 0), (127, 11), (0, 11), (0, 0)]])

(* Three dots for each degree from 0 to 40. *)
fun bar degrees = Screen.box (3 * Int.max (0, Int.min (40, degrees)), 6, white)

fun large text = Screen.text (Screen.large, text)

fun face ((degrees, percent), age) =
  [(0, 0, large (Int.toString degrees ^ "°C")),
   (64, 0, Screen.right (64, large (Int.toString percent ^ "%"))),
   (0, 34, Screen.text (Screen.medium, Int.toString age ^ " s ago")),
   (0, 52, frame),
   (4, 55, bar degrees)]

fun show (screen, inbox, reading, age) =
  (Screen.frame (screen, face (reading, age));
   case Process.receiveBy (inbox, Time.deadline (Time.fromSeconds 1)) of
     SOME newer => show (screen, inbox, newer, 0)
   | NONE => show (screen, inbox, reading, age + 1))

fun main ({oled : I2c.device}, inbox : (int * int) Process.mailbox) =
  let val screen = Screen.create oled in
    Screen.print (screen, "Measuring ...");
    show (screen, inbox, Process.receive inbox, 0)
  end
```

- A picture is a value, like a number. `face` is a list of five, each with its place: so many dots from the left and from
  the top. The screen is 128 dots wide and 64 high.
- `Screen.frame` shows that list and nothing else, and sends only what changed. So you never wipe anything.
- `Screen.lines` draws from point to point: it takes the picture's width and height and then a list of lines, each of them a
  list of points. `Screen.box` is a filled rectangle.
- `Screen.right (64, picture)` puts a picture at the right side of a field 64 dots wide, so that `100%` and `5%` both end at
  the edge of the screen.
- The bar counts in degrees Celsius. In degrees Fahrenheit it is always full, until you give `bar` another range.

**Try it:** let the bar begin at 10 °C and be full at 30, with six dots for each degree. That is the range of a room, so
you see more of each change.

## The wiring

Take the USB cable out first, now and each time you move a wire.

**Use 3.3 V only: the pin `3V3`, never `VBUS` or `VSYS`.** A part that is fed 5 V can send 5 V back, and a pin of the Pico takes
3.3 V at the most. More can destroy it.

**Read the names printed beside each part's pins**, and go by them, not by their order. The order differs from one maker
to another, and a part that gets its power the wrong way round can be ruined.

Push the Pico into the middle of the breadboard, over the groove. Beside each of its pins there is now a short row of free
holes. The holes of one row are joined inside, so a wire in any of them reaches that pin.

| From | To the Pico | Where that is, with the USB socket at the top |
|---|---|---|
| Screen, `GND` | `GND`, pin 38 | Right side, the third from the top |
| Screen, `VCC` or `VDD` | `3V3`, pin 36 | Right side, the fifth from the top |
| Screen, `SDA` | `GP4`, pin 6 | Left side, the sixth from the top |
| Screen, `SCL` or `SCK` | `GP5`, pin 7 | Left side, the seventh from the top |
| Sensor, `GND` or `-` | `GND`, pin 23 | Right side, the third from the bottom |
| Sensor, `VCC`, `VDD` or `+` | `3V3`, pin 36 | The same pin as the screen's |
| Sensor, `DATA`, `OUT` or `S` | `GP17`, pin 22 | Right side, the second from the bottom |

- Two parts need pin 36. Put both wires into its row.
- **A bare DHT11**, a blue box with four legs and no small board under it, needs a resistor of about 5 kilohms from its
  `DATA` leg to its `VCC` leg. [Its page](../language/climate.md#the-wiring) has the order of the legs. On a small board the
  resistor is there already.
- The names on the Pico are printed on its underside. [Its page](../pico.md) has every pin from both sides.

![A Pico on its side, the screen above it and the sensor at the left](pictures/room-thermometer-5.svg)

**The drawing is the same circuit, laid out otherwise.** The Pico lies on its side, with the USB socket at the right. One wire
brings 3.3 V to the long red row at the edge of the breadboard and one brings ground to the long black row, and each part
takes them from there. So it has more wires than the table, and it uses other `GND` pins: they are all one ground. The
drawn DHT11 is a bare one, and its resistor is not drawn. One on a small board has three pins, in an order of its own.

## On a real Pico

1. Get SML/M and put it on the Pico, once: [the first page of the first steps](../guide/1-first-blink.md) goes through it.
2. Type `smlm new room` and `cd room`. Copy a step's project file into `room.toml` and its program into `room.sml`.
3. Type `smlm run`. The program is on the board, and what it says comes to your terminal.

Then plug it into a phone charger instead of the computer. It starts again by itself.

**What was seen on a real board.** A kit's DHT11 and SSD1306, on the same three signal pins of a Raspberry Pi Pico W, showed the
temperature of the room with [`examples/screen`](../../examples/screen/screen.sml), a program much like step 3. At the
first try the sensor did not answer, and a wire was to blame. The five programs as they stand here ran on the drawn board
alone.

**How exact is it?** A DHT11 is a sensor for a room, not for a laboratory: its maker allows it to be off by 2 °C and by 5 %
of humidity. Keep it away from the Pico's own warmth, from your hand and from the sun.

## When it does not work

| What you see | What to do |
|---|---|
| The screen is dark, and the terminal says `no screen answers: look at its four wires, then at its address` | Look at the four wires: `SDA` and `SCL` are easily exchanged. Then try `address = 0x3D` |
| Random dots, or a picture that is shifted to one side | The screen has another chip, often an SH1106. [The page of the SSD1306](ssd1306.md#what-goes-wrong) says how to tell |
| The screen says `No reading.`, or `Measuring ...` for more than ten seconds | The sensor's wires: compare the printed names with the table. In steps 4 and 5 the terminal says `no DHT11 answers: look at its three wires` |
| The terminal says `the DHT11's answer is not right` | A loose wire, or the sensor is a DHT22, a white box. Then write `dht22` in the project file and `Dht22` in the program |
| The temperature is too high by some degrees | The sensor is too near to something warm |

## What next

- [The SSD1306](ssd1306.md): what else it can show, and how to find its address.
- [Temperature and humidity](../language/climate.md): the DHT22, which is more exact, and the BME280, which measures the
  pressure of the air too.
- [`examples/fan`](../language/screens.md#when-the-program-has-other-work) switches something on when it gets warm.
- [Raspberry Pi Pico projects](raspberry-pi-pico-projects.md): what else to make with the parts of a kit.
