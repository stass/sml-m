# 45 A part that is named and used

## Decisions every reader needs

- **A first program names its part and uses it**, as a first program names an LED and sets it: `fun main {screen : Screen.oled} = Screen.print (screen, "Hello!")`. It has no answer to throw away, no mailbox that it does not use, and no step that makes the part ready.
- **An entry takes its devices alone.** `fun main {led : Pin.output} = ...` means for a record of devices what `fun main () = ()` means today: the class has no mailbox, no type of messages and no ring.
- **A part that is one device is named by its library's type**, a second name of the kind that it is wired as: `Screen.oled` is `I2c.device`, `Dht11.sensor` is `Pulse.line`. The compiler takes that as it is. The name confers nothing: no check, no authority.
- **A part that needs a value made of its devices has a visible `create`**, as the T-Deck's color screen will. Nothing calls a library before `main`, and no library has a `create` that makes nothing.
- **Two layers, and the lower one is unchanged.** The checked layer is today's: `start`, and functions that make one attempt and answer a `result`. The plain layer stands on it: a plain function sets the part up where that is needed, waits for a part that does not answer, and says one line when it has to wait.
- **A plain function waits without end, which is right for a program of one part and wrong beside other work.** The page says so in its first part, and points at the checked layer.
- **`Screen.print (screen, text)` makes the whole glass the text.** It asks whether the screen is lit, starts a dark one, and shows a page of the glass's size. What it promises is what the chip was sent and what it answered.
- **Nothing of this costs a program that does not use it**, in its image or in memory.

## Context and requirements

On 28 December 2026 the owner had a working "Hello!" on the kit's screen, from the first program of section 44's guide: an entry that takes `{wires : I2c.device}` and a mailbox, a `case` over `Screen.start (Screen.ssd1306 wires)`, an `ignore` around `Screen.show`, and a line for the error. The owner's words: "seems very convoluted and hard to understand", "like what's ignore, what's wire?". A version in which `Screen.turnOn` gave back a second value got "why does Screen.turnOn takes text?" and "this makes no sense", and later: such a step "is probably ok, but it should be named better, e.g. Display.create screen". The two lines above got "yeah", and are this section's acceptance test. The model is the LED: it is named in the project file and used.

What the section must give: one name for one thing, and no word that does not say what comes back; no answer thrown away and no unused mailbox; a failure that the program does not handle read on the computer as a sentence that says what to look at, once and not at every call, with the part back when its wire is; the checked functions kept for a program that handles a failure itself, without two ways to do one thing in the guide; the same shape for every part's library; and nothing for a program that uses none of it. The facts of the screen are section 44's: an SSD1306 keeps its picture and its settings while the board's chip restarts or another program is loaded, loses both with its power, and tells nothing back but whether it is lit. The language has no state outside a process's values (section 4).

## Overview

### The program

```toml
libraries = ["screen"]

[devices]
screen = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
fun main {screen : Screen.oled} =
  Screen.print (screen, "Hello!")
```

A count is the same call in a loop, `Screen.print (screen, Int.toString n)`, with a sleep between two.

### What `main` takes

**The rule.** An entry of a class that the project file starts takes `()` or the record of its devices, and returns `()`. The class then has no mailbox: no type of messages and no ring, whatever other classes send. Or the entry takes the pair of that and its mailbox, which is section 12's form. The first form with `()` is accepted today and keeps its meaning (`compiler/lib/typing/process_entry.ml`); the section adds the record of devices in the place of `()`, and nothing else.

**What follows from "no mailbox"**, each as the build does it today for `fun main () = ()`: a program that names the class's service is refused; a project file that states `mailbox_bytes` or `registrations` for the class is refused, as an entry that takes no mailbox; and the image of a program with one such class is that of its pair form with `_`, byte for byte. The pair form with `_` is not the same thing in every program: its mailbox is one of `unit`, and it gets a ring where another class operates on messages of that type.

**What stays.** `unit -> t` with another result than `()`, which three harnesses read back, stays the stopgap that tracker `interim_unit_entry` says, for `()` alone and never for a record. An entry is an ordinary function at its other uses: a `main` that calls itself is applied as written. A spawned class keeps the pair: its argument comes through its ring (section 12, "Manifest"), so it has a mailbox whether it names it or not, and its argument may itself be a pair. `fun spark (given, _)` of `examples/sparks` stays as it is.

**The refusal of an entry teaches the forms of its class, and no others.** For a started class with no line of `[devices]`: `()` or `((), inbox)`. For a started class with devices: `{led : Pin.output}` or `({led : Pin.output}, inbox)`, and a field that is no device is named, with the type that a device has. For a spawned class: `(argument, inbox)` or `(argument, _)`, the argument sendable. For another result, in any class: the entry returns `()`. A program that uses a mailbox it did not take is told that the name is not declared, as for any name.

### A part's type

A library of a part gives the kind that the part is wired as a second name, the part's: `type oled = I2c.device` in the signature of `Screen`. The entry's field is then a device of that kind (section 13): that kind's line in the project file, that kind's need in the image, one device with one holder. The type says what the thing is, where `I2c.device` says how it is wired, which the project file says already. A kind whose name says the part keeps it: a button is a `Pin.input`.

The second name is a name and no more. The functions of two libraries take each other's parts where the kind is one, as they do today, and a program may still use `I2c` on the device itself. A sealed type would refuse both; the build does not look through a library's seal for a kind, and the section does not ask it to.

**A part that needs a value.** A part of several wires, or a library whose one function serves two chips, needs a value that is made of the devices, since a device carries no function. The program makes it in a line of its own, and the word is `create`: `val screen = Screen.create ...`. `create` asks nothing of the part and cannot fail, so it answers no `result`. No library of one device and one chip has one. The T-Deck's color screen is the first such part; its `create`, whether it shares `print`'s name, and how long its backlight stays lit, which ends with its holder (section 13), are section 44's color stage's and plan rows L2.4 and L2.5's to settle, and this section states no program for it.

### The two layers

**The checked layer is today's and stays.** `Screen.start`, `show` and `clear`; `Mpu6050.start` and its reading; `Dht11.read`; `Keyboard.start` and `Keyboard.read`; `Lora.start` with its region (section 41). A function of it makes one attempt, with the waits that the attempt needs, and returns what came of it. It is no promise of a quick answer: a `show` waits for each exchange and a `read` for a recording (section 37).

**A plain function** is written over that layer, in the same library. It sets the part up where that is needed, by the checked layer's own `start`: where the part can say that it is set up, the function asks, and where it cannot, the function starts it at every call and its page states the cost. Then it makes the checked attempt. At an `Err` it says the library's sentence for it with `Log.line`, once in the call, sleeps a second or the pause that the part asks for between two tries, and begins again at the setting up. It returns the value of the first `Ok`. So a person reads one line for a call that has to wait, as `main: no screen answers: look at its four wires, then at its address`; the line goes the way of every line (section 39), and a full queue or a computer that is not listening can lose it. When the part and its bus answer again, the call ends and the program goes on with every value it had.

The loop is each library's own, since what may be asked again differs: a whole glass may, a keyboard's character is gone. `dht11` and `dht22` have theirs in `dht`, which they share already. No library of retries is added.

**It waits without end.** That is right for a program whose one job is the part, and wrong beside other work: while a screen is away the same process reads no sensor, takes no message, and reaches no line that switches something off, and a reading that stays on a glass looks current. Each page says in its first part that the call waits for the part and that the next line does not run until it answers. A program with a second duty, a deadline or a reading that must not go stale uses the checked layer, or gives the part a process (section 37). The guide teaches one function for the task at hand, the plain one, and brings in the checked one where a program gains a need for it: two measurements shown together, a display that must go on without its sensor.

### `Screen.print`

`Screen.print : Screen.oled * string -> unit`. In one call it asks whether the screen is lit; starts one that is not, as `Screen.start` does it, with the settings, the memory made black while dark, the light and the question; and shows a page of the glass's size, as `Screen.show` does it: the window, 1,024 bytes, and the question whether the screen is lit.

**What it promises** is what the chip was sent and answered: when it returns, every exchange of the page was accepted and ended, and the chip, asked last, said that it is lit. That holds for a module that is wired right and keeps its power through the call, section 44's condition. A lit screen is sent no command that lights it, so one that lost its power in the midst of a page says at the end that it is dark, and the call begins again.

**What it does not promise.** A screen that something else left lit, another firmware before this one was installed or the program's own bytes, keeps those settings, and the page lies on the glass as they turn it, until the screen's power is taken once or a program calls `Screen.start`. The page says so under "When it does not work". What a command that was cut leaves is repaired as far as section 44's `start` repairs it, and no further. Nothing is promised of the instant at which the dots are seen.

**The page.**

- **The letters** are `Screen.medium`, 8 by 16 dots: four lines of 16 characters on the kit's glass ("Questions for the owner"). A character is one cell, as in `Screen.text`, and the box where the font lacks it. **The place** is the whole glass: lines from the top, each from the left, the rest black. So a shorter text leaves nothing of a longer one.
- **A second line** begins at a newline in the text, in this function alone. A line longer than the glass is wide goes on in the next line, at the character and not at the word, and what does not fit under the last line is not shown. Nothing is said about it.
- **The text is cut to what the glass holds, at a whole character, before a picture is made of it**, so the work is a full glass's whatever the text's length. The caller's text itself is kept for as long as the call waits, as its caller keeps it.

### The first programs

Each is whole but for its project file, which is the line that the part's page has today. A button's is today's without `, _`: a button has no failure that it can tell.

| Part | What it needs, and what the plain function is |
|---|---|
| Kit screen | `Screen.oled`, `Screen.print` |
| DHT11, DHT22 | `Dht11.sensor`. `Dht11.celsius` and `Dht11.percent` give a whole number, cut toward zero as the guide's program cuts it. Each waits the two seconds that the sensor asks for between two requests, once, and makes one `Dht11.read`; a try that fails waits the same two seconds and no more. What comes back is the last measurement that the sensor has, which after a long rest is an old one. Temperature and humidity of one measurement come together from `read` alone |
| Distance | `Hcsr04.sensor`. `Hcsr04.millimeters` is as it is and waits for nothing: `NONE` is an answer, and no echo and no sensor look the same |
| Motion | The part's type, and a plain reading that starts the sensor at every call, as `Mpu6050.start` does: who it is, a reset, awake, a fifth of a second. So a range that another program left cannot be read as this library's. A program that reads faster starts once and uses the checked reading. The two names below are free only with the owner's third answer: today `Mpu6050.sensor` is the started value and `Mpu6050.acceleration` the checked reading |
| T-Deck keyboard | `Keyboard.tdeck`. `Keyboard.key` starts the keyboard, which states its mode, and asks every 20 ms until a character comes; at an `Err` it starts again. It gives the next character that it got: one typed while nobody asked, or in an exchange that failed, is lost (section 41). `Keyboard.read` makes a character only of a byte from 1 to 127 and answers any other as its error, so `String.str` cannot fault on what the keyboard sent. What a program may send the keyboard is section 41's, unchanged |

```sml
fun main {climate : Dht11.sensor} = Log.line (Int.toString (Dht11.celsius climate) ^ " C")

fun main {sonar : Hcsr04.sensor} =
  case Hcsr04.millimeters sonar of
    SOME distance => Log.line (Int.toString distance ^ " mm")
  | NONE => Log.line "no echo"

fun main {imu : Mpu6050.sensor} =
  let val {x, y, z} = Mpu6050.acceleration imu in
    Log.line (Int.toString x ^ " " ^ Int.toString y ^ " " ^ Int.toString z)
  end

fun echo keys = (Log.line (String.str (Keyboard.key keys)); echo keys)
fun main {keys : Keyboard.tdeck} = echo keys
```

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| An entry that takes no mailbox has none | It is the build's one form for that, with a record where `()` stood | A reading of it as a pair with a mailbox of `unit` | "The entry" |
| A plain function returns only the value of an `Ok` of the checked layer, and says at most one line in a call | Its loop has no other way out, and the mark that the line was said is a value of that loop | A return after an `Err`; a line at every try | "Waiting" |
| A plain function reads nothing from a part that the checked layer has not started or found started | The setting up comes before every attempt | A motion reading after a sleep check alone | "Each part" |
| After a print returns, the page's bytes were sent to a chip that then said it is lit | Its last step is a `show`, whose last exchange is the question, and a lit screen is sent no command that lights it | A print that lights the screen at its end | "A cut" |

## Interfaces

No interface of the runtime, the image or a kind changes, and none of the checked layer. What this section changes in the text of others is edited first by the row that builds it (plan L3): section 12's and section 8's sentence on what an entry takes; section 37's vocabulary, with a part's type and the plain functions; section 44's first program and `Screen.print`; section 41's `Keyboard.key` and the check of a byte in `Keyboard.read`; and the first program of each page of the guide.

## Failure handling

- **A part that does not answer, a bus that fails, a screen that is not lit after its start**: one line in the call, and a try each second until the checked layer answers `Ok`. A bus that never lets go holds a plain call as it holds a checked one (tracker `bus_that_never_reports`).
- **A part that loses its power between two calls**: a screen is dark at the next print's question and is started; a motion sensor and a keyboard are started at every call.
- **A process that ends in the midst of a print** leaves what section 44 says a `show` or a `start` leaves, and the next print finds it lit or dark.
- **The build** adds no diagnostic and rewords one, the entry's, for each class.

## Security

Nothing here is an instruction, a kind, a section of an image or a primitive, and nothing runs before an entry. The entry's rule is one of typing; its image has the class without a mailbox that the verifier and the loader judge today. A second name of a kind is that kind: the device is bound, counted, held and ended as any (section 13), and the name gives no function a device that it could not take before. A plain function is a program's own code in its own fuel and memory. While it waits it holds its process and whatever only that process does, an output or a service among them, which is why it is for a program of one part. Bytes from the keyboard's processor are checked before they are a character. Print cuts a text at a whole character before it makes a picture, so a text from a radio costs a full glass's work.

## Verification

Over the stand-in chips of section 44 and the kinds' fakes, in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| The entry | `{...}` alone builds the image of its pair form with `, _` in a program of one class; beside a class that sends `unit` it has no ring; a service of it and a stated `mailbox_bytes` are refused; each class's refusal gives its forms; `fun main () = 7` and a spawned `(given, _)` build as before | The record form read as a pair with a mailbox of `unit` |
| Meaning | For the empty text, a word, two lines, a line of 16 characters and a newline, a line of 17, five lines, and a sign of two bytes in the last cell and behind it: every dot of the stand-in is the page's, and after a longer text none of it is left | A print of the text's rectangle alone; a line of 16 and a newline that breaks twice; a cut inside a character |
| A dark screen and a lit one | Onto a stand-in that just got its power, a print sends a start and a page; onto one that this library lit, the question and a page, and no setting | A print that starts a lit screen |
| A cut | A stand-in that loses its power and has it back behind each exchange of a print: the call does not return on that pass, and returns after one whole pass | A print that lights the screen at its end |
| Waiting | A stand-in that answers at the fourth try: one line was said, the tries are a second of logical time apart, and the print returns with the page shown. One that never answers: one line in a minute | A line at each try; a return after the first `Err` |
| Counting | The exchanges of a print onto a lit screen, 37; over a thousand prints of a count, the bytes allocated, the largest live heap and what stays after each, the last under a fixed figure | A print that starts at every call |
| What a program pays | A program that calls `show` and no `print` builds the image that it builds without this section; the Hello has no byte of `large` and is smaller than the guide's Hello of 12,396 bytes | A print that `show` reaches; one table of all fonts |
| Each part | DHT: one exchange a call, two seconds between any two, tries among them. Motion: a fake left at another range reads 1,000 for one g. Keyboard: a byte of 200 is no character and no fault; a key in a failed exchange is lost and the next is given | A second pause before a try; a reading without a start; a byte made a character unchecked |
| By eye, on the owner's screen | The Hello; the count for a minute; a wire pulled, one line, and pushed back; the supply pulled and put back | None: a person looks |

## Costs

| What | Cost | How known |
|---|---|---|
| A program that reaches none of it | Nothing: unreached code is not emitted (section 37), and the checked layer is unchanged | "What a program pays" |
| An entry without a mailbox | No ring, in any program | The build's form for `fun main () = ()` |
| One print onto a lit screen | 37 exchanges: the question, and a whole glass's 36. About 37 ms on a Pico WH at 400 kHz with nothing else on the bus; more than 92 ms, the bytes alone, on a bus that a part holds to 100 kHz | Computed: section 44's measured 36.5 ms for a whole glass of `medium`, and one exchange of 0.9 ms |
| A value that changes | A whole glass each time, where a field of eight characters through `show` is 5.2 ms. A count that must be fast, or a board on a battery, uses the field | Section 44, measured |
| The Hello's image | Less than the guide's 12,396 bytes, which carry `large`. A print written over the library's public functions outside the tree gave 9,576 | The second figure is of a stand-in for the finished function |
| A program that prints | The app's text queue, 512 bytes and its record (section 39), as any program that reaches `Log.line`; and what a print allocates, not counted | `spec/isa`; "Counting" |
| A plain motion reading | A start at every call: a fifth of a second and its three exchanges before the reading | The library's source |
| A plain DHT reading, and `Keyboard.key` | One exchange and two seconds, for one of the two numbers; one write at each call, and an exchange every 20 ms while no key comes | The library's source; section 41, not built |

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| A part's value | A second name for one device; a visible `create` where a value must be made | *The build calls a library's maker before `main`*: a function's type says nothing of what it does, so a call that nobody wrote could ask a bus, sleep or loop; a second function of that type would break programs that did not change; and it needs a form for a part's lines, its needs and its count in the project file and the image. *`create` in every library*: a line that makes nothing for a DHT11, and two names for one thing |
| When print sets the screen up | When the screen says that it is dark | *At every print*: the settings as `start` sends them begin by making the screen dark, for most of each page; without that, a lit screen is sent settings while it shows, which the sheet does not call harmless, and print would have a set-up of its own beside `start`'s. *At the first print of a program*: no value says which print is the first. *Before `main`*: nothing serves a later loss of power |
| A failure that the program does not handle | One line; waited out | *End the process at the library's line*: a file and a line and no wire, the program's values lost, and the line again at every restart. *Say it and return*: a line at every call, and a text that is not there |
| What an entry without a mailbox means | No mailbox | *The pair with a mailbox of `unit` that is not named*: `fun main () = ()` would change its meaning, and the class would get a ring where another class sends `unit` |
| The letters and the place of print | One font; the whole glass from the top left | *The largest font in which the text fits*: a count that grows changes its size, and every font is in the image. *A font as an argument*: a third thing to know in the first line. *Centered*: a number moves by half a cell when it gains a digit |
| The loop of a plain function | Each library's own | *One public function for all*: a keyboard's character and a failed setting are not asked again as a whole glass is |

## Risks and open questions

1. **A screen left lit with other settings shows the page as they turn it.** It is one power cut away from right, and its page says so. How often a person meets it, coming from another firmware, is not known.
2. **`Screen.oled` is the SSD1306 alone.** A screen of 1.3 inches with an SH1106 is an OLED too, and its page's warning stays.
3. **A second chip under `Screen.print`** cannot be a second name of a device. Whether the color screen shares the word through its `create` or has its own is section 44's color stage's to settle.
4. **A minus is `~`**, as `Int.toString` writes it (section 4), on the glass too. **No plain function has run on a board**, and the times of "Costs" are computed.

## Questions for the owner

**1. Is this right: a part of one device is named and used, and a part that must be made has a visible `create`?** (tracker `part_made_or_created`)

```sml
fun main {screen : Screen.oled} =                    (* the kit's screen, a DHT11, a keyboard: one device *)
  Screen.print (screen, "Hello!")

fun main {lcd : Spi.device, command : Pin.output, light : Pin.output} =       (* the T-Deck's color screen *)
  let val screen = Screen.create {bus = lcd, command = command, light = light} in ... end
```

The second program's words are settled with the color screen. Nothing is called before `main`, the build learns nothing, and no part of one device has a `create`. Recommended: yes.

**2. How large are the letters of `Screen.print`?** (`print_letters`) `Screen.print (screen, "Hello, world!")` shows

```
A: Hello, world!        B: Hello, w
                           orld!
```

A is four lines of 16 characters, letters 16 dots high, some 3 mm on the kit's screen. B is two lines of 8, twice as large, the "Hello!" that was on the glass on 28 December. Recommended: A; B stays one call away as `Screen.show` with `Screen.large`.

**3. What does a sensor's library call a reading?** (`plain_reading_names`)

```sml
Log.line (Int.toString (Dht11.celsius climate) ^ " C")                  (* A: the unit is the name; whole numbers *)
Log.line (Int.toString (Dht11.temperature climate div 1000) ^ " C")     (* B: the quantity is the name; thousandths *)
```

Recommended: A, with `read` for the checked reading in every sensor's library, as `Dht11.read` is. That frees `Mpu6050.acceleration` for the plain reading and `Mpu6050.sensor` for the part: the checked reading becomes `Mpu6050.read`, of the value that `Mpu6050.start` gives.
