# 45 A part that is named and used

## Decisions every reader needs

- **A first program makes its screen in one line and uses it**: `let val screen = Screen.create oled in Screen.print (screen, "Hello!") end`, in a `main` that takes `{oled : I2c.device}`. It has no answer to throw away and no mailbox that it does not use.
- **An entry takes its devices alone.** `fun main {led : Pin.output} = ...` means for a record of devices what `fun main () = ()` means for none: the class has no mailbox, no type of messages and no ring.
- **`create` is a line of the program, and it only makes the value.** It sends nothing, waits for nothing and cannot fail. Nothing calls a library before `main`, and the build learns nothing of it.
- **A screen is one type, whatever its chip and its wiring**, so one function shows a text on any: `fun show (screen, text) = Screen.print (screen, text)`. That is what the line is for.
- **A sensor is named by its library's type and has no `create`**: `fun main {climate : Dht11.sensor} = ...`. Its library serves one kind of part, so its functions take the device itself. The type is a second name of the kind that the part is wired as and confers nothing: no check, no authority.
- **Two layers over the same value.** The checked layer is today's: `start`, and functions that make one attempt and answer a `result`. The plain layer stands on it: a plain function sets the part up where that is needed, waits for a part that does not answer, and says one line when it has to wait.
- **A plain function waits without end, which is right for a program of one part and wrong beside other work.** The page says so in its first part, and points at the checked layer.
- **`Screen.print (screen, text)` makes the whole glass the text.** It shows a page of the glass's size, whose last exchange asks the screen whether it is lit, and starts one that is not. What it promises is what the chip was sent and what it answered.
- **A program that prints nothing has no byte of `print`.**

## Context and requirements

On 28 December 2026 the owner had a working "Hello!" on the kit's screen, from the first program of section 44's guide: an entry that takes `{wires : I2c.device}` and a mailbox, a `case` over `Screen.start (Screen.ssd1306 wires)`, an `ignore` around `Screen.show`, and a line for the error. The owner's words: "seems very convoluted and hard to understand", "like what's ignore, what's wire?". A version in which `Screen.turnOn` gave back a second value got "why does Screen.turnOn takes text?" and "this makes no sense", and later: such a step "is probably ok, but it should be named better, e.g. Display.create screen". A form in which the entry's type named the screen, `fun main {screen : Screen.oled} = Screen.print (screen, "Hello!")`, got "yeah", and then, of the two: "Actually I feel like B is better than A", the one with the visible line, "because what if you have multiple screens?" Of a device called `wires` the owner asked "what's wire?" and said "I don't like wires". The program below is this section's acceptance test. The model is the LED: it is named in the project file and used.

What the section must give: one name for one thing, and no word that does not say what comes back; no answer thrown away and no unused mailbox; a failure that the program does not handle read on the computer as a sentence that says what to look at, once and not at every call, with the part back when its wire is; the checked functions kept for a program that handles a failure itself, without two ways to do one thing in the guide; the same shape for every part's library; and nothing for a program that uses none of it. The facts of the screen are section 44's: an SSD1306 keeps its picture and its settings while the board's chip restarts or another program is loaded, loses both with its power, and tells nothing back but whether it is lit. The language has no state outside a process's values (section 4).

## Overview

### The program

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
fun main {oled : I2c.device} =
  let val screen = Screen.create oled in
    Screen.print (screen, "Hello!")
  end
```

A count is the same call in a loop, `Screen.print (screen, Int.toString n)`, with a sleep between two. Two screens are two lines of the project file, two devices of `main` and two calls of `create`.

### What `main` takes

**The rule.** An entry of a class that the project file starts takes `()` or the record of its devices, and returns `()`. The class then has no mailbox: no type of messages and no ring, whatever other classes send. Or the entry takes the pair of that and its mailbox, which is section 12's form.

**What follows from "no mailbox"**, for a record of devices as for `()`: a program that names the class's service is refused; a project file that states `mailbox_bytes` or `registrations` for the class is refused, as an entry that takes no mailbox; and the image of a program with one such class is that of its pair form with `_`, byte for byte, where the project file states nothing for a mailbox. The pair form with `_` is not the same thing in every program: its mailbox is one of `unit`, and it gets a ring where another class operates on messages of that type.

**What stays.** `unit -> t` with another result than `()`, which three harnesses read back, stays the stopgap that tracker `interim_unit_entry` says, for `()` alone and never for a record. An entry is an ordinary function at its other uses: a `main` that calls itself is applied as written. A spawned class keeps the pair: its argument comes through its ring (section 12, "Manifest"), so it has a mailbox whether it names it or not, and its argument may itself be a pair. `fun spark (given, _)` of `examples/sparks` stays as it is.

**The refusal of an entry teaches the forms of its class, and no others.** The forms are written as the first line of a `fun`, with the entry's own name. For a started class with no device: `()` or `((), inbox)`. For a started class with devices: `{led : Pin.output}` or `({led : Pin.output}, inbox)`, and a field that is no device is named with its type. A class has devices where its entry takes a record or a device, or where the project file has a line of `[devices]` that no started class's entry asks for. For a spawned class: `(argument, inbox)` or `(argument, _)`, the argument sendable. For another result, in any class: the entry returns `()`. A program that uses a mailbox it did not take is told that the name is not declared, as for any name.

### A screen is made

`Screen.create : I2c.device -> screen`, for the chip SSD1306. The entry names the kind that the part is wired as, as the project file does, and the program names the device for what it is, `oled`, or `left` and `right` where there are two. `create` makes a value of that device and no more, so it answers no `result`, and a program may call it where it likes and as often as it likes.

**What the line gives** is a value of one type for every screen. An OLED on I2C and a color screen on SPI with two more lines are different records of devices, and no function of a program could take both. `Screen.create` and `Screen.createColor` hide that, and every function of the library takes what they give. Two screens are two values, each with its own device, and neither knows of the other.

**One type before `start` and after it.** `print`, `start`, `show`, `clear`, `width` and `height` take a screen, and `start` gives a screen back. So a program goes from a text to pictures with the value that it has. What that gives up is that the build no longer refuses a `show` on a screen that nothing started; the `show` says so itself, with `Unexpected`, on each chip. An SSD1306 is asked, and one that an earlier program left lit takes the picture. An ST7789 tells nothing, so a screen whose mark knows of no start answers `Unexpected` and sends nothing (section 44, "The mark").

**A color screen is made by `Screen.createColor`**, of its glass and its two devices. The language has no overloading, so it is not `Screen.create` with another argument. The word says what a person sees, where the chip's would name a part that the owner of a T-Deck never chose. How long its backlight stays lit, which ends with its holder (section 13), is plan row L2.5's to settle. `Screen.print` takes such a screen already: it makes its page by the screen's own size and is tied to no chip. On a glass of 320 by 240 that page is 15 lines of 40 letters, some 0.6 s and a million steps for each print (section 44, "Costs"), so what a first program on it wants is larger letters, or a print that sends only the lines that changed; and since nothing on SPI says that a screen is dark, `print` starts one whose mark knows of no start, once, and cannot know that a started one lost its power (section 44, "The mark").

### A sensor is named by its type

The library of a sensor gives the kind that the sensor is wired as a second name, `sensor`: `type sensor = Pulse.line` in the signature of `Dht11`. The entry's field is then a device of that kind (section 13): that kind's line in the project file, that kind's need in the image, one device with one holder. The type says what the thing is, where `Pulse.line` says how it is wired, which the project file says already. The keyboard of the T-Deck is one kind of part too, and has its type, `Keyboard.tdeck`. A kind whose name says the part keeps it: a button is a `Pin.input`.

**It has no `create`,** since no function has to take two sorts of it: a line that makes nothing would be a second name for one thing. A screen has one because one `print` serves screens of several kinds, whose devices no function could take otherwise.

The second name is a name and no more. The functions of two libraries take each other's parts where the kind is one, and a program may still use `Pulse` on the device itself. A sealed type would refuse both; the build does not look through a library's seal for a kind, and the section does not ask it to.

### The two layers

**The checked layer is today's and stays.** `Screen.start`, `show` and `clear`; `Mpu6050.start` and `Mpu6050.read`; `Dht11.read`; `Keyboard.start` and `Keyboard.read`; `Lora.start` with its region (section 41). A function of it makes one attempt, with the waits that the attempt needs, and returns what came of it. It is no promise of a quick answer: a `show` waits for each exchange and a `read` for a recording (section 37).

**A plain function** is written over that layer, in the same library. It sets the part up where that is needed, by the checked layer's own `start`: where the part can say that it is set up, the function makes its attempt and starts the part where the answer is no, and where it cannot, the function starts it at every call and its page states the cost. Then it makes the checked attempt. At an `Err` it says the library's sentence for it with `Log.line`, once in the call, sleeps a second or the pause that the part asks for between two tries, and begins again at the setting up. It returns the value of the first `Ok`. So a person reads one line for a call that has to wait, as `main: no screen answers: look at its four wires, then at its address`; the line goes the way of every line (section 39), and a full queue or a computer that is not listening can lose it. When the part and its bus answer again, the call ends and the program goes on with every value it had.

The loop is a library's own where what may be asked again is its own to say, as for a whole glass. Parts on an I2C bus that differ in nothing but their checked reading share `Registers.wait`, and `dht11` and `dht22` share the one of `dht`, which leaves the sensor its pause before each try. No library of retries is added.

**It waits without end.** That is right for a program whose one job is the part, and wrong beside other work: while a screen is away the same process reads no sensor, takes no message, and reaches no line that switches something off, and a reading that stays on a glass looks current. Each page says in its first part that the call waits for the part and that the next line does not run until it answers. A program with a second duty, a deadline or a reading that must not go stale uses the checked layer, or gives the part a process (section 37). The guide teaches one function for the task at hand, the plain one, and brings in the checked one where a program gains a need for it: both numbers of one measurement, a display that must go on without its sensor.

### `Screen.print`

`Screen.print : screen * string -> unit`. In one call it shows a page of the glass's size, as `Screen.show` does it: the window, 1,024 bytes, and the question whether the screen is lit. Where the answer is no, it starts the screen as `Screen.start` does it, with the settings, the memory made black while dark, the light and the question, and shows the page again. It says nothing of that, since a screen that just got its power is no failure. At any other `Err`, or where the screen is dark after its start too, it says its line and waits. Every later try of the call begins with the start: after a failure nobody knows what the screen has kept, and a color screen that lost its power with its bus would never say so.

**No question of its own goes before the page.** The page ends with that question, so a lit screen is asked once in a print. A dark one gets a page that nobody sees, 36 exchanges, once for each time that it had no power. A question before the page would have to be a function of its own in the value of every screen, and would put 290 bytes into every program that starts and shows and never prints.

**What it promises** is what the chip was sent and answered: when it returns, every exchange of the page was accepted and ended, and the chip, asked last, said that it is lit. That holds for a module that is wired right, section 44's condition, and also where it loses its power in the midst and has it back: a chip that lost it before the word that lights it gets its settings again with that word, and the page writes its whole memory. A lit screen is sent no command that lights it, so one that lost its power in the midst of a page says at the end that it is dark, and is started.

**A window states the order of its bytes first.** A lit screen gets no start before a page, and two things could then spoil it. The screen can have been left, as its power leaves it, to keep to one row of eight, and would show a page's bytes one over the other. And it can still wait for the values of a window that was cut off, when an exchange failed or a process ended within it: it would take them from the next command, the window's own, which then moves the picture up or down for good. The command for the order repairs both, since a cut window waits for two values at the most, takes the two bytes of this command for them, and is stated anew right behind. Every `show` sends these two bytes too, 0.05 ms at 400 kHz. A longer command that a program sent itself and that was cut is not repaired by it; `start` does that (section 44, "The holder's duty").

**What it does not promise.** A screen that something else left lit, another firmware before this one was installed or the program's own bytes, keeps its other settings, and the page lies on the glass as they turn it, move it or invert it, until the screen's power is taken once or a program calls `Screen.start`. The page says so under "When it does not work". What a command that was cut leaves is repaired as far as section 44's `start` repairs it, and no further. Nothing is promised of the instant at which the dots are seen.

**The page.**

- **The letters** are `Screen.medium`, 8 by 16 dots: four lines of 16 characters on the kit's glass (the owner's choice). A character is one cell, as in `Screen.text`, and the box where the font lacks it. **The place** is the whole glass: lines from the top, each from the left, the rest black. So a shorter text leaves nothing of a longer one.
- **A second line** begins at a newline in the text, in this function alone. A line longer than the glass is wide goes on in the next line, at the character and not at the word, and what does not fit under the last line is not shown. Nothing is said about it.
- **The text is cut to what the glass holds, at a whole character, before a picture is made of it**, so the work is a full glass's whatever the text's length. The caller's text itself is kept for as long as the call waits, as its caller keeps it.

### The first programs

Each is whole but for its project file, which is the line that the part's page has today. A button's is today's without `, _`: a button has no failure that it can tell.

| Part | What it needs, and what the plain function is |
|---|---|
| Kit screen | `Screen.create`, `Screen.print` |
| DHT11, DHT22 | `Dht11.sensor`. `Dht11.celsius`, `Dht11.fahrenheit` and `Dht11.percent` give the nearest whole number, as a thermometer on a wall does; degrees Fahrenheit are made of the sensor's thousandths and not of the rounded Celsius. Each waits the two seconds that the sensor asks for between two requests, once, and makes one `Dht11.read`; a try that fails waits the same two seconds and no more. What comes back is the last measurement that the sensor has, which after a long rest is an old one. Temperature and humidity of one measurement come together from `read` alone, and a program that shows both by the plain calls waits the two seconds twice |
| Distance | `Hcsr04.sensor`. `Hcsr04.millimeters` is as it is and waits for nothing: `NONE` is an answer, and no echo and no sensor look the same |
| Motion | `Mpu6050.sensor`, and `Mpu6050.acceleration`, which starts the sensor at every call, as `Mpu6050.start` does: who it is, a reset, awake, a fifth of a second. So a range that another program left cannot be read as this library's. A program that reads faster starts once and uses the checked reading, `Mpu6050.read`, of the value that `start` gave, whose type is `Mpu6050.started`. `Lsm303agr`, the motion sensor of a micro:bit V2, has the same names, and its start takes a fiftieth of a second |
| Climate, light, clock | `Bme280.sensor` with `celsius`, `fahrenheit`, `percent` and `hectopascals`; `Veml7700.sensor` with `lux`; `Ds3231.clock` with `time`. Each is one checked `read`, which sets the part up itself, so there is no `start` and nothing to keep. A clock that was never set says so and is asked again each second: `Ds3231.set` in a program of its own gives it the time once |
| Character display | `Lcd.display` with `print`, which is one checked `show`, tried again as a print on a screen is. It has no `create`: the display tells nothing of its size and the library asks for none, so a long line is cut and does not go on in the next one |
| T-Deck keyboard | `Keyboard.tdeck`. `Keyboard.key` starts the keyboard, which states its mode, and asks every 20 ms until a character comes; at an `Err` it starts again. A character typed while nobody asked is the next one given, the later of two; one in an exchange that failed is lost (section 41). `Keyboard.read` makes a character only of a byte from 1 to 127 and answers any other as `NONE`, a press without a character, so `String.str` cannot fault on what the keyboard sent. What a program may send the keyboard is section 41's, unchanged |

```sml
fun main {climate : Dht11.sensor} = Log.line (Int.toString (Dht11.fahrenheit climate) ^ " F")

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
| A plain function takes nothing from a part that the checked layer has not started or found started | The setting up comes before the attempt, or, for a screen, the attempt itself says that it was missing, and comes again behind it | A motion reading after a sleep check alone | "Each part" |
| After a print returns, the page's bytes were sent to a chip that then said it is lit | Its last step is a `show`, whose last exchange is the question, and a lit screen is sent no command that lights it | A print that lights the screen at its end | "A cut" |
| A text on one screen changes no other | A screen's value holds its own device and nothing else, and the library holds nothing | A state of the library's own | "Several screens" |
| A screen that this library lit has the library's settings | They go out in one exchange with the word that lights it | A word that lights the screen without them | "A cut" |
| A command of the library's own that was cut off changes no page | A lit screen is sent windows and dots alone, and the first two bytes of a window end one that was cut | A window without them | "A cut" |

## Interfaces

No interface of the runtime, the image or a kind changes, and of the checked layer one thing: a screen is of one type before its start and after it. What this section changes in the text of others is edited first by the row that builds it (plan L3): section 12's and section 8's sentence on what an entry takes; section 37's vocabulary, with `create`, a sensor's type and the plain functions; section 44's first program, `Screen.create`, `Screen.print` and its one type of screen; section 41's `Keyboard.key` and the check of a byte in `Keyboard.read`; and the first program of each page of the guide.

## Failure handling

- **A part that does not answer, a bus that fails, a screen that is not lit after its start**: one line in the call, and a try each second until the checked layer answers `Ok`. A bus that never lets go holds a plain call as it holds a checked one (tracker `bus_that_never_reports`).
- **A part that loses its power between two calls**: a screen says at the end of the next print's page that it is dark, and is started; a motion sensor and a keyboard are started at every call.
- **A process that ends in the midst of a print** leaves what section 44 says a `show` or a `start` leaves, and the next print finds it lit or dark.
- **The build** adds no diagnostic and rewords one, the entry's, for each class.

## Security

Nothing here is an instruction, a kind, a section of an image or a primitive, and nothing runs before an entry. The entry's rule is one of typing; its image has the class without a mailbox that the verifier and the loader judge today. A second name of a kind is that kind, and a screen is a value made of devices that the program was handed: the device is bound, counted, held and ended as any (section 13), and neither the name nor the value gives a function a device that it could not take before. A plain function is a program's own code in its own fuel and memory. While it waits it holds its process and whatever only that process does, an output or a service among them, which is why it is for a program of one part. Bytes from the keyboard's processor are checked before they are a character. Print cuts a text at a whole character before it makes a picture, so a text from a radio costs a full glass's work, at most that of 64 signs behind ASCII ("Costs").

## Verification

Over the stand-in chips of section 44 and the kinds' fakes, in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| The entry | `{...}` alone builds the image of its pair form with `, _` in a program of one class; beside a class that sends `unit` it has no ring; a service of it and a stated `mailbox_bytes` are refused; each class's refusal gives its forms; `fun main () = 7` and a spawned `(given, _)` build as before | The record form read as a pair with a mailbox of `unit` |
| Meaning | For the empty text, a word, two lines, a line of 16 characters and a newline, a line of 17, five lines, and a sign of two bytes in the last cell and behind it: every dot of the stand-in is the page's, and after a longer text none of it is left | A print of the text's rectangle alone; a line of 16 and a newline that breaks twice; a cut inside a character |
| A dark screen and a lit one | Onto a stand-in that just got its power, a print sends its page, a start and the page; onto one that this library lit, the page and no setting | A print that starts a lit screen |
| Several screens | Two one-color stand-ins and a color one of another size in one program, shown through one function: each has its own text on a page of its own size, also after one lost its power and after the bus of one failed, behind which it is started again; a `show` on one that nothing started answers `Unexpected`, on each chip | A page of another glass's size; a color screen that was not started taken for lit |
| A cut | A stand-in that loses its power and has it back behind each exchange of a print, onto a lit screen and onto a dark one: the page is as it should be when the call returns, behind a start and a second page where it is dark at the end of the first. A lit screen that got the first bytes of a window and no more, and a print whose window failed: the page is as it should be | A print that lights the screen at its end; a window that does not state the order of its bytes; a word that lights the screen without its settings |
| Waiting | A stand-in that answers at the fourth try: one line was said, the tries are a second of logical time apart, and the print returns with the page shown. One that never answers: one line in a minute | A line at each try; a return after the first `Err` |
| Counting | The exchanges of a print onto a lit screen, 36, and onto a dark one, 110; over a thousand prints of a count, the bytes allocated, the largest live heap and what stays after each, the last under a fixed figure | A print that starts at every call |
| What a program pays | A program that calls `show` and no `print` has no code of it; the Hello has no byte of `large` | A print that `show` reaches; one table of all fonts |
| Each part | DHT: one exchange a call, two seconds between any two, tries among them. Motion: a fake left at another range reads 1,000 for one g. Keyboard: a byte of 200 is no character and no fault; a key in a failed exchange is lost and the next is given | A second pause before a try; a reading without a start; a byte made a character unchecked |
| By eye, on the owner's screen | The Hello; the count for a minute; a wire pulled, one line, and pushed back; the supply pulled and put back | None: a person looks |

## Costs

| What | Cost | How known |
|---|---|---|
| A program that starts and shows, and prints nothing | No code of `print`: unreached code is not emitted (section 37). On the one-color screen its image is some 90 to 150 bytes smaller than before this section, since what draws and what starts stand apart. On the color screen it is some 150 to 200 bytes larger, for the value that was not started and says so | The build, over the library's tests and the guide's programs |
| An entry without a mailbox | No ring, in any program | The build's form for `fun main () = ()` |
| One print onto a lit screen | 36 exchanges, those of a whole glass. About 37 ms on a Pico WH at 400 kHz with nothing else on the bus; more than 92 ms, the bytes alone, on a bus that a part holds to 100 kHz | Computed: section 44's measured 36.5 ms for a whole glass of `medium`, and two bytes |
| One print onto a dark screen | 110 exchanges, about 0.11 s at 400 kHz | Computed |
| A value that changes | A whole glass each time, where a field of eight characters through `show` is 5.2 ms. A count that must be fast, or a board on a battery, uses the field | Section 44, measured |
| The Hello's image | 9,256 bytes; that of a Hello that starts the screen, shows a line as wide as the glass in `large` and logs what fails, 12,524 | The build |
| The steps of one print | At most 6,200 for a count and 15,200 for a full glass of ASCII, whatever the text's length; 46,500 for a glass full of `°`, since each character behind the font's ASCII is looked up by itself | "Counting" |
| A program that prints | The app's text queue, 512 bytes and its record (section 39), as any program that reaches `Log.line`; and about 520 bytes of the heap in a print, of which nothing stays: a thousand prints of a count run in a heap space of 640 bytes, a stack of 640 and 64 of scratch | `spec/isa`; "Counting" |
| A plain motion reading | A start at every call: a fifth of a second and its three exchanges before the reading | The library's source |
| A plain DHT reading, and `Keyboard.key` | One exchange and two seconds, for one of the two numbers; one write at each call, and an exchange every 20 ms while no key comes | The library's source; section 41 |

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| How a screen comes to be | A visible `create` | *A second name of the device's kind in the entry*, `{screen : Screen.oled}`: a line less in the first program, and no function that takes two sorts of screen. *The build calls a library's maker before `main`*: a function's type says nothing of what it does, so a call that nobody wrote could ask a bus, sleep or loop; a second function of that type would break programs that did not change; and it needs a form for a part's lines, its needs and its count in the project file and the image. |
| How a sensor is named | By its library's type, a second name of its kind (the owner's choice) | *`create` in every library*: a line that makes nothing for a DHT11, and two names for one thing. *The kind's own name in the entry*, `Pulse.line`: how the sensor is wired, which the project file says already |
| The types of a screen | One | *One before `start` and one after it*, as it was: the build refuses a `show` too early, and a program that prints cannot go on to a picture with the screen that it has |
| When print sets the screen up | When the screen says, at the end of the page, that it is dark | *When it says so to a question before the page*: 290 bytes in every program that never prints, and one exchange more in each print; *At every print*: the settings as `start` sends them begin by making the screen dark, for most of each page; without that, a lit screen is sent settings while it shows, which the sheet does not call harmless, and print would have a set-up of its own beside `start`'s. *At the first print of a program*: no value says which print is the first. *Before `main`*: nothing serves a later loss of power |
| A failure that the program does not handle | One line; waited out | *End the process at the library's line*: a file and a line and no wire, the program's values lost, and the line again at every restart. *Say it and return*: a line at every call, and a text that is not there |
| What an entry without a mailbox means | No mailbox | *The pair with a mailbox of `unit` that is not named*: `fun main () = ()` would change its meaning, and the class would get a ring where another class sends `unit` |
| The letters and the place of print | One font; the whole glass from the top left | *The largest font in which the text fits*: a count that grows changes its size, and every font is in the image. *A font as an argument*: a third thing to know in the first line. *Centered*: a number moves by half a cell when it gains a digit |
| The loop of a plain function | Each library's own | *One public function for all*: a keyboard's character and a failed setting are not asked again as a whole glass is |

## Risks and open questions

1. **A screen left lit with other settings shows the page as they turn it.** It is one power cut away from right, and its page says so. How often a person meets it, coming from another firmware, is not known.
2. **`Screen.create` is the SSD1306 alone.** A screen of 1.3 inches with an SH1106 is an OLED too, and its page's warning stays.
3. **`Screen.create` names no chip**, and the next screen on two wires with another one needs another word. The color screen's is `Screen.createColor` ("A screen is made").
4. **A minus is `~`**, as `Int.toString` writes it (section 4), on the glass too. **Of the plain functions only `Screen.print` has run on a board**, a Hello and a count on a Pico WH with a kit's screen, and the times of "Costs" are computed.
