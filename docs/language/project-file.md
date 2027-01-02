# The project file

A project has two files: `NAME.sml`, the program, and `NAME.toml`, the project file. The project file says what the
program itself leaves open: which contacts of the board it uses, which ready-made parts, and how many processes
run. This page has every line that it can have, what holds where you leave one out, and what `smlmc`, the
compiler, says of a wrong one.

| Piece | For |
|---|---|
| [How it is written](#how-it-is-written) | Quotation marks, brackets and notes |
| [Libraries](#libraries) | Ready-made parts of programs |
| [Devices](#devices) | Which contact is which |
| [What else a device's line says](#what-else-a-devices-line-says) | Pull-ups, addresses, speeds, and what holds at the end |
| [Processes](#processes) | Two things at once, and their memory |
| [Starting again after a mistake](#starting-again-after-a-mistake) | `on_fault` and `on_exit` |
| [Processes that the program starts](#processes-that-the-program-starts) | `start = 0` and `slots` |
| [Long messages](#long-messages) | `[app]` |
| [Kept values](#kept-values) | `[store]` |
| [Bluetooth](#bluetooth) | What a phone sees |
| [What only the board can refuse](#what-only-the-board-can-refuse) | A pin that it has not |

An empty project file is a good one. It is a program without devices, of one process that begins with `main`.

## Try the examples

Each example is a project file, a whole program, and what that program says. To try one, make a project:

```sh
smlm new try
cd try
```

Put the example's project file into `try.toml` and its program into `try.sml`, each in the place of all that is there,
and type `smlm run`. The pins are those of a Raspberry Pi Pico. For another board write the names that are
printed on it. Each line that a program says comes behind the name of its process, which this page leaves out.

The tables below an example are about its project file: which line holds when you write none, so that writing it
changes nothing, what else you may write, and what `smlmc` says of a wrong line.

## How it is written

```toml
# A note for people goes from the sign # to the end of its line.
libraries = ["button"]    # a list of texts

[devices]                 # a table: the lines below belong to it
button = { at = "GP14", pull = "up" }
led = "GP15"
```

```sml
fun main { button : Pin.input, led : Pin.output } =
  ( Pin.set (led, true)
  ; Log.line "the light is on" )
```

```text
the light is on
```

- A line is a key, `=` and a value. A text stands between `"` and `"`, a number stands alone.
- A name in brackets begins a table. A line belongs to the last table above it, so `libraries`, which belongs to none,
  stands above them all.
- `{ ... }` holds several keys in one line, with commas between them.
- Small and capital letters differ.
- The form is [TOML](https://toml.io), which other tools use as well.

Nearly every message begins with the place, as in `try.toml:5:1`: the file, the line, and the letter in the line.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `led = GP15` | `a value that is text stands in quotes, as in key = "text"` | `led = "GP15"` |
| `led: "GP15"` | `a key and its value are joined by =, as in key = "text"` | `led = "GP15"` |
| `Led = "GP15"` | `[devices] Led: no entry of the program takes a device of this name, only button (Pin.input) and led (Pin.output)` | `led = "GP15"` |
| `[device]` | `device: the project file has no such key: did you mean devices?` | `[devices]` |

You hear of one wrong line at a time. Mend it and build again.

## Libraries

```toml
libraries = ["button", "servo"]
```

```sml
fun main () = Log.line "two libraries, and neither is used"
```

```text
two libraries, and neither is used
```

| The line of this file that holds when you write none | What it sets |
|---|---|
| `libraries = []` | The names of the libraries that the program uses, with commas between them |

A library that you name and do not use costs nothing on the board. Beside the ones that come with SML/M you can write your
own: the library `lamp` is the file `lamp/lamp.sml` in the project's directory. [Writing a library](writing-a-library.md)
shows how.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `libraries = "button"` | `libraries is a list of names: write libraries = ["button"]` | `libraries = ["button"]` |
| `libraries = ["Button"]` | `libraries names "Button", and the name of a library is lower-case letters and digits, a letter first: write "button"` | `libraries = ["button"]` |
| `libraries = ["buton"]` | `libraries names buton, and there is no such library: the project has no file buton/buton.sml` | `libraries = ["button"]` |
| `librarys = ["button"]` | `librarys: the project file has no such key: did you mean libraries?` | `libraries = ["button"]` |

Below a table the line is refused, since it would belong to that table:

```toml
[app]
libraries = ["button"]
```

```sml
fun main () = Log.line "ready"
```

```text
smlmc build: try.toml:2:1: [app] libraries is a key of the top of the file alone: put this line above every table
```

## Devices

`[devices]` has one line for each device that the program takes. The key is the name that the device has in the
program, and the text is the name that is printed beside the contact, or that the board's page gives. Here is one of every
kind that a Pico has:

```toml
[devices]
button = { at = "GP14", pull = "up" }
led = "GP15"
lamp = "GP13"
knob = "A0"
strip = "GP12"
clock = { at = "I2C", address = 0x68 }
converter = { at = "SPI", select = "GP20" }
gps = "GP9"
printer = "GP8"
sonar = { at = "PULSES", line = "GP2" }
```

```sml
fun main { button : Pin.input, led : Pin.output, lamp : Pwm.output, knob : Analog.input
         , strip : ColorLed.strip, clock : I2c.device, converter : Spi.device, gps : Stream.reader
         , printer : Stream.writer, sonar : Pulse.line } =
  Log.line "ten devices"
```

```text
ten devices
```

The program says what a device is, and the project file where it is. So to move a wire to another contact you change
the project file only. Two devices cannot share a contact, but parts on one bus can: they have the same `at`, and
differ in `address` on I2C, in `select` on SPI and in `line` at `PULSES`.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `led = "GP 15"` | `[devices] led: "GP 15" is no name that a board prints` | `led = "GP15"` |
| `led = 15` | `[devices] led is not the name of a device: write led = "NAME"` | `led = "GP15"` |
| `led = { end = "low" }` | `[devices] led has no key at, the name of the device` | `led = { at = "GP15", end = "low" }` |
| `light = "GP17"` | `[devices] light: no entry of the program takes a device of this name` | `led = "GP17"` |

## What else a device's line says

A line that says more than the contact has it behind `at`, as those of `button` and `clock` above. Which keys there are
depends on the kind of the device:

| The whole line | The same, shorter | What its last key says |
|---|---|---|
| `led = { at = "GP15", end = "release" }` | `led = "GP15"` | What the pin does when the program has ended: it is let go. Or `"low"`, `"high"` or `"hold"` |
| `lamp = { at = "GP13", end = "release" }` | `lamp = "GP13"` | The same for a pin with waves |
| `strip = { at = "GP12", pixels = 1 }` | `strip = "GP12"` | How many LEDs the strip has |
| `strip = { at = "GP12", order = "default" }` | `strip = "GP12"` | The order in which the strip wants its colors, as `"rgb"`, or with a white LED `"grbw"` |
| `strip = { at = "GP12", end = "off" }` | `strip = "GP12"` | The strip goes dark when the program has ended. With `"hold"` it keeps its last picture |
| `clock = { at = "I2C", address = 0x68, speed = 100000 }` | `clock = { at = "I2C", address = 0x68 }` | Bits in a second, up to `400000` |
| `converter = { at = "SPI", select = "GP20", rate = 1000000 }` | `converter = { at = "SPI", select = "GP20" }` | The most bits in a second that the part bears |
| `converter = { at = "SPI", select = "GP20", mode = 0 }` | `converter = { at = "SPI", select = "GP20" }` | The mode that the part's data sheet asks for, 0 to 3 |
| `gps = { at = "GP9", baud = 9600 }` | `gps = "GP9"` | Bits in a second, the same as the part's. The two directions of one serial line have one speed |
| `printer = { at = "GP8", baud = 9600 }` | `printer = "GP8"` | The same for the other direction |
| `printer = { at = "GP8", end = "drain" }` | `printer = "GP8"` | What is not yet sent goes out when the program has ended. With `"drop"` it is dropped |

Four keys have no value of their own, and you have to write them: `pull` of a `Pin.input` says what holds the pin
while the button is open, `"up"`, `"down"` or `"none"`. `address` of an `I2c.device` is the part's number on the bus,
from its data sheet. `select` of an `Spi.device` is the pin that is wired to the part's CS, and `line` of a
`Pulse.line` the one on which the part answers. One key you may leave out where there is nothing to say:

| You may write in this file | What it sets |
|---|---|
| `sonar = { at = "PULSES", line = "GP2", trigger = "GP3" }` | The pin that asks the part, where it has one of its own |

`Analog.input` has nothing to state, and neither has the [temperature](temperature.md) of a chip that measures its own.
[What a pin does when your app ends](when-your-app-ends.md) explains `end`, and the page of each part has its lines:
[I2C](i2c.md), [SPI](spi.md), [serial lines](serial.md), [color LEDs](color-leds.md).

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `button = "GP14"` | `[devices] button states no pull, a parameter without a default of Pin.input` | `button = { at = "GP14", pull = "up" }` |
| `button = { at = "GP14", pull = "high" }` | `[devices] button pull: high is none of the words down, none, up` | `button = { at = "GP14", pull = "up" }` |
| `led = { at = "GP15", end = "off" }` | `[devices] led end is not what a Pin.output can do when the app ends: write one of "high", "hold", "low", "release"` | `led = { at = "GP15", end = "low" }` |
| `led = { at = "GP15", pull = "up" }` | `[devices] led pull: the line of a Pin.output has no such key, only at and end` | `led = "GP15"` |
| `strip = { at = "GP12", pixels = "8" }` | `[devices] strip pixels is not an integer` | `strip = { at = "GP12", pixels = 8 }` |
| `strip = { at = "GP12", pixels = 0 }` | `[devices] strip pixels is not from 1 to 65535` | `strip = { at = "GP12", pixels = 8 }` |
| `strip = { at = "GP12", order = "white" }` | `[devices] strip order: white is none of the words` | `strip = { at = "GP12", order = "grbw" }` |
| `clock = "I2C"` | `[devices] clock states no address, a parameter without a default of I2c.device` | `clock = { at = "I2C", address = 0x68 }` |
| `clock = { at = "I2C", address = 0xD0 }` | `[devices] clock address is not from 8 to 119` | `clock = { at = "I2C", address = 0x68 }` |
| `clock = { at = "I2C", address = 0x68, speed = 1000000 }` | `[devices] clock speed is not from 100000 to 400000` | `clock = { at = "I2C", address = 0x68, speed = 400000 }` |
| `converter = { at = "SPI", select = "GP20", mode = 4 }` | `[devices] converter mode is not from 0 to 3` | `converter = { at = "SPI", select = "GP20", mode = 3 }` |
| `gps = { at = "GP9", baud = 110 }` | `[devices] gps baud is not from 300 to 4000000` | `gps = { at = "GP9", baud = 300 }` |

Some data sheets print an address twice as large, with a last bit for reading. `0xD0` is such a one: half of it is `0x68`.

## Processes

Each `[[process]]`, with two brackets on each side, is one process. A file without any has one all the same, as if it said
`[[process]]` and nothing below it.

```toml
[[process]]
```

```sml
datatype message = Tick

fun count (inbox, n) =
  if n = 0 then Log.line "done"
  else
    case Process.receive inbox of
      Tick => (Log.line (Int.toString n); count (inbox, n - 1))

fun main ((), inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 1, Tick)
  ; count (inbox, 3) )
```

```text
3
2
1
done
```

| The line that holds when you write none | What it sets |
|---|---|
| `entry = "main"` | The function that the process begins with |
| `name = "main"` | What the terminal and the other processes call it. When you write none, it is the function's name |
| `start = 1` | How many of these processes start with the program |
| `slots = 1` | How many of them there can be at once. It is for processes that [the program starts](#processes-that-the-program-starts), and otherwise as many as start |
| `memory = "normal"` | Where its memory lies. `"fast"` asks for the quicker part that some boards have. A board without one, as all of this release are, runs the program as if you had written `"normal"` |
| `scratch_bytes = 1024` | The memory for its regions |
| `mailbox_bytes = 512` | The memory for messages that wait |
| `registrations = 4` | How many timers, watches and awaited answers it can have at once |
| `on_fault = "stop"` | What follows a mistake, see [below](#starting-again-after-a-mistake) |
| `on_exit = "stop"` | What follows its end, see [below](#starting-again-after-a-mistake) |

Two have no fixed value:

| You may write in this file | What it sets |
|---|---|
| `stack_bytes = 2048` | The memory for calls that have not returned. Without it, what the program needs |
| `heap_space_bytes = 16384` | The memory for what the process keeps. Without it, a fair share |

- **Leave the memory out** until a program stops for want of it. `smlm run` then names the key and a number to try.
- All sizes are in bytes and can be divided by 4.
- The fair share: the build counts on 88 KB for a program, and what the other sizes leave of it goes in equal parts to the
  processes that state no heap. Each part is at least 8192 bytes. A board with less room gives less, down to those
  8192. A heap that you state is given whole, or the board refuses the program.
- The stack is as large as the deepest calls need. Where a function calls itself and then goes on, nobody knows how
  deep that gets, and the stack is 4096 bytes, or more where the other calls need it.
- `registrations` is the one that nobody names for you: one timer or watch too many stops the process with `Quota`. Then
  write more of them.
- A process that takes no mailbox has no `mailbox_bytes` and no `registrations`. One without timers and awaited
  answers has none of these 4, and to all of them comes one for each device that it [watches](watching.md). A mailbox
  whose largest message needs more than 512 bytes gets as much as that needs.
- To see what the build chose, type `smlmc build --listing sizes.txt try.toml try.sml try.img`. The file begins
  with every line of `[app]` and `[[process]]` as it holds for your program.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `[process]` | `process is not a [[process]] table` | `[[process]]` |
| `entry = "mian"` | `process class mian: its entry mian names no value` | `entry = "main"` |
| `enrty = "main"` | `[[process]] enrty: the table has no such key: did you mean entry?` | `entry = "main"` |
| `name = "my clock"` | `[[process]] name: my clock is no name that a program can give a value` | `name = "my_clock"` |
| `start = "2"` | `[[process]] start is not an integer` | `start = 2` |
| `start = 70000` | `[[process]] start is not from 0 to 65535` | `start = 2` |
| `start = 0` | `[[process]] has no key slots, and start is 0: add slots = 1` | `start = 1` |
| `slots = 2` | `[[process]] has no key start, so 1 process starts, and slots is 2: add start = 2` | `start = 2` |
| `memory = "slow"` | `[[process]] memory is not "normal" or "fast"` | `memory = "normal"` |
| `heap_space_bytes = 10001` | `[[process]] heap_space_bytes is not a whole number of 4-byte words from 4 to 4294967292 bytes` | `heap_space_bytes = 10000` |
| `stack_bytes = 16` | `process class main: stack_bytes is 16, and the frame of its entry function alone needs` | `stack_bytes = 1024` |
| `mailbox_bytes = 16` | `[[process]] mailbox_bytes is 16, and the mailbox needs 28, for its largest message and the markers of 4 registrations` | `mailbox_bytes = 28` |
| `on_fault = "again"` | `[[process]] on_fault is not "restart", "restart-app" or "stop"` | `on_fault = "stop"` |
| `on_exit = "again"` | `[[process]] on_exit is not "restart" or "stop"` | `on_exit = "stop"` |

Two processes need two functions, or two names:

```toml
[[process]]

[[process]]
```

```sml
fun main () = Log.line "ready"
```

```text
smlmc build: try.toml:3:1: [[process]] has no key name, so its name is main, the last word of its entry, as is that of a class before it: add name = "NAME", and entry = "FUNCTION" where it starts at another
```

## Starting again after a mistake

A process that makes a mistake, such as a division by zero, stops, and the others go on. The project file can have
it started again:

```toml
[[process]]
entry = "main"

[[process]]
entry = "share"
on_fault = "restart"
on_exit = "restart"
restart_limit = 3
restart_window_ms = 60000
```

```sml
fun main ((), inbox) =
  ( Service.send (Services.share, 5)
  ; Log.line (Int.toString (Process.receive inbox))
  ; Service.send (Services.share, 0)
  ; Process.sleep (Time.fromSeconds 1)
  ; Service.send (Services.share, 4)
  ; Log.line (Int.toString (Process.receive inbox)) )

fun share ((), inbox) =
  ( Service.send (Services.main, 20 div Process.receive inbox)
  ; share ((), inbox) )
```

```text
4
5
```

The 0 stops `share`, and the 4 finds it at work again. `restart_limit` says how often it may be started again, and
`restart_window_ms` within how many thousandths of a second of its running.

| The line of this file that holds when you write none | What it sets |
|---|---|
| `on_fault = "stop"` | What follows a mistake. `"restart"` starts the process again, `"restart-app"` all processes of the program |
| `on_exit = "stop"` | What follows when its function has returned. `"restart"` starts it again |

- Each start within that time waits twice as long as the one before, at first a thousandth of a second.
- A process that is started again begins with its first function and an empty mailbox. It has forgotten all it knew.
- One restart more than the limit within that time stops the whole program. So a program that can only fail does not go on
  failing for ever.
- The two numbers belong together, and to a process that starts again. Where nothing starts again you
  need neither.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `restart_limit = 0` | `[[process]] restart_limit is not from 1 to 16` | `restart_limit = 1` |
| `restart_window_ms = 0` | `[[process]] restart_window_ms is not from 1 to 4294967295` | `restart_window_ms = 2000` |

Without the two numbers:

```toml
[[process]]
on_fault = "restart"
```

```sml
fun main () = Log.line "ready"
```

```text
smlmc build: try.toml:2:1: [[process]] on_fault is not "stop", and a class that restarts states how often, as in restart_limit = 3 and restart_window_ms = 60000
```

`smlmc` calls the processes of one `[[process]]` a class.

## Processes that the program starts

With `start = 0` no process of the table starts by itself. The program starts them, with `Process.spawn`, and `slots` says
how many there can be at once:

```toml
[[process]]
entry = "main"

[[process]]
entry = "spark"
start = 0
slots = 2
```

```sml
fun spark (n, inbox : int Process.mailbox) =
  ignore (Service.send (Services.main : int Service.service, n))

fun light n =
  case Process.spawn (spark, n) of
    Ok _ => ()
  | Err _ => Log.line ("no room for spark " ^ Int.toString n)

fun main ((), inbox) =
  ( light 1; light 2; light 3
  ; Log.line ("spark " ^ Int.toString (Process.receive inbox))
  ; Log.line ("spark " ^ Int.toString (Process.receive inbox)) )
```

```text
no room for spark 3
spark 1
spark 2
```

`slots` has to be there. Each of these places has its memory put aside from the start, whether a process runs in it or
not. None of them is started again after a mistake:

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `slots = 0` | `[[process]] slots is not from 1 to 65535` | `slots = 1` |
| `on_fault = "restart"` | `[[process]] on_fault is not "stop", and a class with start = 0 restarts no process` | `on_fault = "stop"` |

## Long messages

`[app]` has what holds for the program as a whole, and that is one key.

```toml
[app]
max_message_bytes = 128

[[process]]
entry = "main"

[[process]]
entry = "writer"
```

```sml
val long = "a message of more than sixty letters, which is the most without the line"

fun main ((), inbox) = Log.line (Process.receive inbox)

fun writer () =
  case Service.send (Services.main, long) of
    Ok _ => ()
  | Err _ => Log.line "too long"
```

```text
a message of more than sixty letters, which is the most without the line
```

| The line of this file that holds when you write none | What it sets |
|---|---|
| `max_message_bytes = 64` | The most bytes of one message between processes, up to 256. A text needs 4 bytes more than `String.size` counts |

Without the line `writer` says `too long`. Long messages also fill a mailbox sooner: see `mailbox_bytes`.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `max_message_bytes = 1000` | `[app] max_message_bytes is not from 1 to 256` | `max_message_bytes = 256` |
| `max_message_bytes = 2` | `a value of type string cannot be a message: its smallest value takes 4 bytes, more than the message limit of 2` | `max_message_bytes = 128` |

## Kept values

`[store]` has one line for each value that the program keeps without power. For [a
number](every-device.md#a-number-that-stays-without-power) the line says what it is until the program sets it. For
[bytes](every-device.md#bytes-that-stay-without-power) it says how many they are at most, from 1 to 234.

```toml
[store]
best = 3
name = { bytes = 12 }
```

```sml
fun main {best : Store.number, name : Store.bytes} =
  ( Log.line (Int.toString (Store.get best))
  ; Store.set (best, 12)
  ; Log.line (Int.toString (Store.get best))
  ; ignore (Store.write (name, String.toBytes "Ada"))
  ; Log.line (Int.toString (Bytes.length (Store.read name))) )
```

```text
3
12
3
```

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `best = "3"` | `[store] best is neither a whole number nor a number of bytes` | `best = 3` |
| `best = 3000000000` | `[store] best is not from -2147483648 to 2147483647` | `best = 3` |
| `name = { bytes = 240 }` | `[store] name bytes is not from 1 to 234` | `name = { bytes = 12 }` |
| `name = { bytes = 230 }` | `[store] name does not fit: a board keeps 244 bytes for a program` | `name = { bytes = 12 }` |
| `name = ""` | `[store] name is neither a whole number nor a number of bytes` | `name = { bytes = 12 }` |

## Bluetooth

On a board with Bluetooth the project file says what a phone finds: the board's name, and values that the phone may read
or write. A **service** is a group of such values, and a value is a **characteristic**.

```toml
[bluetooth]
name = "My lamp"

[bluetooth.service.lamp]
level = { bytes = 1, phone = ["read", "write"] }

[bluetooth.advertisement]
services = ["lamp"]
```

```sml
fun main { level : Bluetooth.characteristic } = Log.line "a phone can find me"
```

```text
a phone can find me
```

| The line of this file that holds when you write none | What it sets |
|---|---|
| `name = ""` | The name that a phone shows, up to 29 bytes. An empty one is the board's own |
| `services = []` | The services that a phone sees before it connects |

| The whole line | The same, shorter | What its last key says |
|---|---|---|
| `level = { bytes = 1, phone = ["read", "write"], first = [] }` | `level = { bytes = 1, phone = ["read", "write"] }` | The bytes that the value has at the start, as `[40]` |

`bytes`, the most bytes of the value, and `phone`, what a phone may do with it, have to be there. With `"notify"` a
phone is told of each change. Services and values also have numbers, which apps know them by. The build works them out
from the names, unless you write one:

| You may write in this file | What it sets |
|---|---|
| `level = { bytes = 1, phone = ["notify"], id = "2A19" }` | The number of a value, here Bluetooth's own for the charge of a battery |

The line `id = "180F"` below `[bluetooth.service.lamp]` does the same for the service. In the place of `lamp` stands
any name of yours.

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `services = ["lamb"]` | `[bluetooth.advertisement] services: "lamb" is no service of this file: write of "lamp"` | `services = ["lamp"]` |
| `level = 1` | `[bluetooth.service.lamp] level: of a service only id is stated so, and a characteristic is a table` | `level = { bytes = 1, phone = ["read"] }` |
| `level = { phone = ["read"] }` | `[bluetooth.service.lamp] level states no bytes, the most bytes of its value, which has no default` | `level = { bytes = 1, phone = ["read"] }` |
| `level = { bytes = 1 }` | `[bluetooth.service.lamp] level states no phone, what a phone may do with it, which has no default` | `level = { bytes = 1, phone = ["read"] }` |
| `level = { bytes = 21, phone = ["read"] }` | `[bluetooth.service.lamp] level bytes is not from 1 to 20` | `level = { bytes = 20, phone = ["read"] }` |
| `level = { bytes = 1, phone = ["see"] }` | `[bluetooth.service.lamp] level phone: "see" is nothing that a phone may do: write of "notify", "read" and "write" those that it may` | `level = { bytes = 1, phone = ["read"] }` |
| `level = { bytes = 1, phone = ["read"], first = 40 }` | `[bluetooth.service.lamp] level first is not an array of bytes, each a number from 0 to 255` | `level = { bytes = 1, phone = ["read"], first = [40] }` |
| `level = { bytes = 1, phone = ["read"], id = "7" }` | `[bluetooth.service.lamp] level id: "7" is no identifier: write the four hexadecimal digits of one of Bluetooth's own, as in "180F"` | `level = { bytes = 1, phone = ["read"], id = "2A19" }` |

A board can also send a few bytes to everybody around it, without a phone that connects:

```toml
[bluetooth.advertisement]
room = { bytes = 2 }
```

```sml
fun main { room : Bluetooth.advertisement } =
  ( ignore (Bluetooth.advertise (room, Bytes.buildHeap <<21:u8, 0:u8>>))
  ; Log.line "everybody can hear me" )
```

```text
everybody can hear me
```

| You may write in this file | What it sets |
|---|---|
| `room = { bytes = 10 }` | The most bytes. With one of the next keys there is room for more |
| `room = { bytes = 22, id = "180F" }` | The number that the bytes go out under, in the place of one that the build works out |
| `room = { bytes = 24, company = 65535 }` | A maker's number in its place, 0 to 65535 |

| You wrote in this file | The compiler says | Write |
|---|---|---|
| `room = { bytes = 24 }` | `[bluetooth.advertisement] room: the advertisement has 28 bytes for its list and its data, and the file needs 42` | `room = { bytes = 24, company = 65535 }` |
| `room = { bytes = 2, id = "180F", company = 65535 }` | `[bluetooth.advertisement] room company is stated beside id, and the data goes out under one of the two: remove the other` | `room = { bytes = 2, company = 65535 }` |

## What only the board can refuse

`smlmc` knows no board. It takes `led = "GP99"` and builds the program. The board refuses it when `smlm run` loads the
program, before the first step, and says which names it has. So it is with

- a contact that the board has not, or that cannot do what the program wants of it, such as measuring;
- two devices of different kinds on one contact, or two that share a part of the chip;
- a number that the chip cannot make, such as a `baud` that the micro:bit has not, or a strip that is too long;
- more memory than the board has.

Whether a part is really wired there, nobody can say before the program asks it.

## Not in this release

Tables and keys for several programs on one board, such as `[[route]]` and `weight`, `heartbeat_ms` of a process, and
`[sounds]`, for recorded sound, are refused in 0.1.
