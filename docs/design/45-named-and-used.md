# 45 A part that is named and used

## Decisions every reader needs

- **A first program names its part and uses it**, as a first program names an LED and sets it. It has no answer to throw away, no mailbox that it does not use, and no step that makes the part ready.
- **An entry takes its devices alone.** `fun main {led : Pin.output} = ...` is the entry of any program that uses no mailbox. The build reads it as the pair with a mailbox that the program does not name, so nothing else of sections 12 and 13 changes.
- **A plain function is whole.** It takes the part from whatever state the part is in, does what its name says, and remembers nothing. What a part's readiness depends on stands in the part, never in the program, so no value says "started" that a loss of power makes untrue.
- **A plain function waits for a part that does not answer, and says once what to look at.** It is the library's function with a result, asked until it answers `Ok`, by one function that every part's library shares. When it returns, what was asked has happened.
- **Two sorts of function, told apart by their types.** One that returns what was asked waits. One that returns a `result` answers at once and leaves what follows to the program. The guide teaches the first, and gives the second one closing part on each page.
- **`Screen.print (screen, text)` makes the whole glass the text.** Every print states every setting and every dot, so a shorter text leaves nothing of a longer one, a screen that lost its power comes back with the next print, and what an earlier program left does not matter.
- **A part is its device under the part's name, or a value that its library makes of its devices.** `Dht11.sensor` is `Pulse.line`, and the language takes that as it is. A value is needed where a part has several wires, or where one function serves two chips. The function that makes it asks nothing of the part and cannot fail.
- **Who writes that function's call is the owner's question.** Recommended: nobody, the build applies it, and the first program is two lines. The other candidate is a visible line, `Screen.create wires`, which needs nothing from the build. By either answer `start` leaves the vocabulary of section 37 ("A part's type, and what makes it").
- **Nothing of this costs a program that does not use it**, in its image or in memory.

## Context and requirements

On 28 December 2026 the owner had a working "Hello!" on the kit's screen, from the first program of section 44's guide: an entry that takes `{wires : I2c.device}` and a mailbox, a `case` over `Screen.start (Screen.ssd1306 wires)`, an `ignore` around `Screen.show`, and a line for the error. The owner's words: "seems very convoluted and hard to understand", "like what's ignore, what's wire?". A version in which `Screen.find` or `Screen.turnOn` gave back a second value that was then printed on got "What is screen.find?", "why does Screen.turnOn takes text?" and "this makes no sense"; later the owner added that such a step "is probably ok, but it should be named better, e.g. Display.create screen". The program of "The program" got "yeah". The model is the LED: it is named in the project file and used, `Pin.set (led, true)`.

What the section must give:

1. One name for one thing, and no word that does not say what comes back.
2. No answer that is thrown away, and no mailbox in a program that uses none.
3. A failure that the program does not handle is read on the computer as a sentence that says what to look at, once and not at every call, and a wire that is pushed back in brings the part back.
4. The functions with results stay for a program that handles a failure itself, and the guide does not teach two ways to do one thing.
5. The same shape for every part's library, and nothing for a program that uses none of it.

The facts of the screen are section 44's: an SSD1306 keeps its picture and its settings while the board's chip restarts or another program is loaded; it loses both with its power; it tells nothing back but whether it is lit; and its setting up is some 25 bytes and a clear. The language has no state outside a process's values (section 4).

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

A beginner's next two programs are a count ("Questions for the owner" has it) and a sensor's reading:

```sml
fun follow (screen, climate) =
  ( Screen.print (screen, Int.toString (Dht11.celsius climate) ^ " C")
  ; follow (screen, climate) )

fun main {screen : Screen.oled, climate : Dht11.sensor} = follow (screen, climate)
```

### What `main` takes

An entry of a class that the project file starts takes `()` or the record of its devices, and returns `()`. Where it uses its mailbox, it takes the pair of that and the mailbox, which is section 12's form. The build reads the first form as the second with a mailbox that the program does not name: the class has the type of messages, the image, the memory and the refusals of `fun main ({led : Pin.output}, _) = ...`, and that form has no ring already (section 12, "Manifest"). So this is a rule of what a person writes and of nothing else. The form `unit -> t` of section 8, whose result the harnesses read, stays what its tracker item says (`interim_unit_entry`). A spawned class keeps the pair: its argument may itself be a pair, and where the second part's type is left open the build cannot tell an argument of two parts from an argument and a mailbox.

**What the diagnostics say.** The refusal of an entry of another type names the forms, the plainest first: `()`, a record of devices such as `{led : Pin.output}`, and either with its mailbox behind it, `({led : Pin.output}, inbox)`. A record with a field that is no device is refused with that field named. A program that uses a mailbox it did not take is told that the name is not declared, as for any name, and the guide's page on waiting shows the pair. Nothing else is refused: a project file that states `mailbox_bytes` for such a class gets the ring that it gets with `, _`.

### A plain call is whole

A function of section 37's vocabulary is handed a started part, the value that `start` gave. That value says only that the part answered once: after a loss of power it is untrue, and the holder's duty of section 44 is to start again.

A plain function leaves the part ready as part of its own work. What can be asked of the part, it asks: whether a motion sensor sleeps. What cannot be asked, it states again, where stating it twice changes nothing: every setting of a screen. A pause that the part's sheet asks for before a reading is inside the call, as the 60 thousandths of `Hcsr04.millimeters` are. So no call depends on an earlier one, and each library's page says what the call costs.

### A plain call waits, and says once why

One function, `Part.insist` of the library `part`, makes the plain function of every part from the one with a result and the library's `explain`: it asks; at the first `Err` of a run it says the sentence with `Log.line`; it sleeps a second, or the longer pause that the part's sheet asks for between two tries; and it asks again, until an `Ok`, whose value it returns. That the sentence was said is a value of the loop, so no state outlives the call. A part that stays away is one line on the computer, `main: no screen answers: look at its four wires, then at its address`, and a wire that is pushed back in ends the wait: the program goes on where it was, with every value it had.

This is the first of section 37's three ways to meet a refusal, waiting where waiting ends it, used for a cause outside the program. The second, answering, is the function with a result. They are apart by what a return means, which section 37 asks each function to state: `Screen.print` returns when the text is on the glass, and `Screen.show` returns an answer.

The wait has no end of its own: it ends when a person mends the wire. Meanwhile the process sleeps, takes no fuel, and does nothing else. A program that must blink, count or answer beside a part that may be away uses the functions with results, or gives the part a process (section 37, "When a library has a process").

### `Screen.print`

`Screen.print` takes a screen and a `string`, returns `()`, and shows the text and nothing else.

- **The letters** are `Screen.medium`, 8 by 16 dots: four lines of 16 characters on the kit's glass ("Questions for the owner"). A character is one cell, as in `Screen.text`, and the box where the font lacks it.
- **The place** is the whole glass. Lines run from the top, each from the left, and the rest is black.
- **A second line** begins at a newline in the text, in this function alone. **A number** is `Int.toString n`.
- **A shorter text after a longer one** leaves nothing of the longer, since every print writes every dot.
- **A text too long**: a line longer than the glass is wide goes on in the next line, at the character and not at the word, and what does not fit under the last line is not shown. Nothing is said about it: the person sees where the text stops. Print reads no more of a text than the glass holds.

A print is one pass: the bytes that end a command that a cut left open, every setting that the library relies on, the window, the 1,024 bytes of the glass, the command that lights it, and the question whether it is lit. So after a print the glass and the chip's settings are a function of the text alone. Nothing is asked first and nothing is decided on an answer: a screen that just got its power is dark until its memory is written, and one that is lit is given the settings that it has. `Screen.clear` is the same pass with a black glass, sent while the screen is dark, and it answers a `result`: it is what `Screen.start` does today.

### A part's type, and what makes it

**One device, one chip.** A library gives the kind that its part is wired as a second name, the part's: `type sensor = Pulse.line` in the signature of `Dht11`. The entry's field is then a device of that kind (section 13), with that kind's line in the project file and that kind's need in the image. The type says what the thing is, where `Pulse.line` says how it is wired, which the project file says already. A kind whose name says the part keeps it: a button is a `Pin.input`. Nothing is built for this.

**Several wires, or two chips.** The T-Deck's screen is a bus, a command line and a backlight: three devices. And a device carries no function, so a `print` over a device serves one chip, and a second chip would need a second name beside every function. Both need a value that the library makes of the devices, by one function for each part, the part's **maker**: for the kit's screen what `Screen.ssd1306` is today. A maker asks no device, waits for nothing and cannot fail; the first plain call does the asking. The value holds devices, so the rules of a device keep it in its process (section 13). Every function of the library takes it, plain or with a result, so nothing is left for `start` to give: what `start` did to the part is inside the whole calls, and for a screen's functions with results it is `Screen.clear`, which a program calls before its first `show` and after an error, where section 44's holder's duty has `start`. `start` leaves section 37's vocabulary, in `screen` and `mpu6050`, which have it, and in section 41's `keyboard` and `lora`.

**Who writes the maker's call** is the first question for the owner, and the two answers are these.

- *The build* (recommended). A field of an entry's record may have a type of a library that is no kind, where the library's signature has exactly one function from a device, or from a record of devices, to that type. The project file binds what that function takes: a line for a device, and for a record a table `[devices.screen]` with a line for each field. The image states a need for each device, as for any field. The process applies the function before its entry's body, at each start, as code of the library in its own fuel, stack and heap. `Screen.oled` and `Screen.tdeck` are one type of the library at two types that stand for their chips, as a kind is `Process.device` at the type that stands for it. Until a part needs it, nothing of this is built: `Screen.oled` is `I2c.device` for as long as the SSD1306 is the library's one chip, and no program changes when it becomes a made type.
- *The program*, in a line of its own: `val screen = Screen.create wires`. Every part's library has `create`, and the entry's field has the kind's type and a name of its own. The build learns nothing.

### The first programs

Each is whole but for its project file, which is the line that the part's page has today. They are written as the build's answer gives them.

| Part | What it needs |
|---|---|
| Kit screen ("The program") | `Screen.oled`, `Screen.print`, `Part.insist` |
| DHT11: `fun main {climate : Dht11.sensor} = Log.line (Int.toString (Dht11.celsius climate) ^ " C")` | `Dht11.sensor`; `Dht11.celsius` and `Dht11.percent`, whole numbers, each the two seconds that the sensor asks for and then `Dht11.read` through `Part.insist`. The same for `Dht22` |
| Distance | `Hcsr04.sensor`. `Hcsr04.millimeters` is plain as it is |
| Motion | `Mpu6050.sensor` as the part's type; `Mpu6050.acceleration` plain, which asks whether the sensor sleeps and wakes it; the function with a result is `Mpu6050.read`, whole as well |
| Button | Nothing new. `Button.down` is plain as it is, and a button has no failure that it can tell |
| T-Deck keyboard | `Keyboard.tdeck`; `Keyboard.key`, which states the mode for characters and then asks until a key was typed |
| T-Deck color screen: `fun main {screen : Screen.tdeck} = Screen.print (screen, "Hello!")` | A made part, and section 44's color stage; the backlight is lit by the print |

```sml
(* Distance *)
fun main {sonar : Hcsr04.sensor} =
  case Hcsr04.millimeters sonar of
    SOME distance => Log.line (Int.toString distance ^ " mm")
  | NONE => Log.line "nothing in range"
(* Motion *)
fun main {imu : Mpu6050.sensor} =
  let val {x, y, z} = Mpu6050.acceleration imu in
    Log.line (Int.toString x ^ " " ^ Int.toString y ^ " " ^ Int.toString z)
  end
(* A button that lights an LED while it is held *)
fun follow (button, led) =
  (Pin.set (led, Button.down button); Process.sleep (Time.fromMilliseconds 10); follow (button, led))
fun main {button : Pin.input, led : Pin.output} = follow (button, led)
(* The T-Deck's keyboard: each key that is typed, on the computer *)
fun echo keys = (Log.line (String.str (Keyboard.key keys)); echo keys)
fun main {keys : Keyboard.tdeck} = echo keys
```

Three of them are no shorter than their thing is. "Nothing in range" is a reading and no failure, and the sensor cannot tell it from a loose wire, so the distance stays an option and its program a `case`. A motion sensor measures three numbers at once, so its reading is a record. A button is read again and again, so its program is a loop.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| When a plain function returns, what was asked has happened | `Part.insist` returns only the value of an `Ok` | A return after an `Err` | "Waiting" |
| A part that stays away is said once, and a part that comes and goes at most once for each try | The mark that it was said is a value of the one loop, and two tries are a pause apart | A line at every try; a mark kept outside the call | "Waiting" |
| No plain call depends on an earlier one, and after a print the glass and the settings are a function of the text | A plain function is handed no value that says "started"; a print states every setting and every dot | Settings sent only to a dark screen; a print of the text's rectangle alone | "Whole", "Meaning" |
| An entry without a mailbox is its pair form | The build reads the one as the other, before anything is derived | A second path through typing or lowering | "The entry" |

## Interfaces

No interface of the runtime, the image or a kind changes. What this section changes in the text of others is edited first by the row that builds it (plan L3): section 12's and section 8's sentence on what an entry takes; section 37's vocabulary and its table of libraries, with `part` and the plain functions; section 44's first program, its table of "Showing" and its holder's duty; section 41's program for the keyboard; and the first program of each page of the guide.

## Failure handling

- **A part that does not answer, a bus that fails, a screen that is not lit**: one line, and a try each second until it answers. The sentences are `explain`'s of each library.
- **A part that loses its power between two calls**: the next call is whole, so nothing has to notice it. One that loses it in the midst of a print is found by the question at the print's end.
- **A process that ends in the midst of a print** leaves the glass as far as the pass came, and on I2C a command that may lack its values (section 44). The next print begins with the bytes that end it.
- **A text with no computer to read it**: the line goes the way of every line (section 39), which a product's firmware may take or not. The wait and the return do not depend on it. A program that must not wait uses the functions with results, and after an `Err` calls them again when it chooses.
- **The build** adds no diagnostic and rewords one, the entry's. A made part by the build's hand adds the refusals of a library whose type has no maker or two, each with the type named.

## Security

Nothing here is an instruction, a kind, a section of an image or a primitive. The entry's rule is one of typing, and the image of such a program is that of its pair form, which the verifier and the loader judge as before. `Part.insist`, `Screen.print` and a maker are a program's own code in its own fuel and memory, whoever writes the maker's call, and a made part is kept in its process by what keeps a device there. A plain call can hold only its own process, for as long as a part is away, and what it says is a line under section 39's bounds, a try apart. Print bounds the text by the glass before it makes a picture of it, so a text from a radio costs no more than a full glass.

## Verification

Over the stand-in chips of section 44 and the kinds' fakes, in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| The entry | Each example with `{...}` alone builds the image of its form with `, _`, byte for byte; a record with an `int` is refused with the field named, and an entry of another type with the three forms | An entry of this form that is given a ring |
| Meaning | For the empty text, a word, two lines, a line of 17 characters, five lines and a sign of two bytes: every dot of the stand-in is the page's, and after a longer text none of it is left; a text of ten thousand characters costs the steps of a full glass | A layout that walks the whole text; a print of the text's rectangle alone; a line that breaks after 17 |
| Whole | A print onto a stand-in that just got its power, one that is lit with other settings, turned and inverted and moving, and one whose last command was cut behind each byte leaves the memory and the settings of a print onto a new one | A print without its settings; one without its first bytes |
| Waiting | A stand-in that answers at the fourth try: one line was said, the tries are a second of logical time apart, and the print returns with the text shown. One that never answers: one line in a minute | A line at each try; a return after the first `Err` |
| Counting | The exchanges and bytes of a print; nothing of it lives in the heap after the return | A print made of a clear and a `show`, two glasses |
| What a program pays | A program that names `screen` and calls no `print` builds the image that it builds without this section; one that prints has no byte of `large`; the Hello's image is under its figure | A print that `show` reaches; one table of all fonts |
| Each part | The plain function of each library over its fake: away and back, asleep, and the pause before a reading | A plain reading from a sensor that sleeps |
| By eye, on the owner's screen | The Hello; a count printed as fast as it goes for a minute, with nothing that flickers; a wire pulled, one line, and pushed back; the supply pulled and put back | None: a person looks |

## Costs

| What | Cost | How known |
|---|---|---|
| A program that uses none of it | Nothing: unreached code is not emitted (section 37), and the entry's rule is typing | By construction; "What a program pays" |
| An entry without a mailbox | Nothing beside its pair form: the same image, and no ring in either | Section 12, "Manifest"; "The entry" |
| A part's type that is its kind | Nothing: a second name | A library with such a type builds with this tree's compiler, and its field is taken as a device; a sealed one is refused |
| The Hello's image | 9,576 bytes with `medium`, and 14,424 with `large`, against 12,396 of the guide's program, which shows `large` | A print written over the library's public functions, outside the tree, built with this tree's compiler. The finished one is held by the example's size report |
| One print | 1,024 bytes of dots, the settings and the command that lights it, in some 39 exchanges: about 39 ms, 25 a second. The guide's Hello takes a `start` with a black glass and a `show` of six large letters, about 46 ms | Computed from section 44's 36.5 ms for four lines of `medium` in 36 exchanges and three more of 0.9 ms. Not measured |
| A value that changes | 39 ms a print, where a field of eight characters through `show` takes 5.2 | Section 44, "Costs" |
| Memory of a print | The lines and their pictures while it runs, garbage at the return; the region of a `show`; the app's text queue (section 39), as any program that says a line | Not counted: "Counting" |
| A plain reading | The exchanges of the function with a result, and what makes it whole: for a motion sensor one exchange more at every reading, also through `Mpu6050.read`; for a keyboard one write for each key; for a DHT none | Read from each library's source and section 41; each library's row counts it |
| A print on the T-Deck's glass | 153,600 bytes, about 0.19 s | Section 44's computed figure |

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| Who makes the part ready | Each plain call, whole | *The program's start, or a `create` that sets the part up and waits*: a part that loses its power later is not served, so the calls would be whole all the same, and the setting up would be done twice. *A kind of device made by a library, set up by its driver*: C in every port for what the language can do, and a part is no unit of a chip (section 37). *A mark that it is started, in the device's place*: the same, and state that a loss of power makes untrue |
| What print sends | Every setting and every dot, each time | *Ask whether it is lit, and set up a dark screen only*: two exchanges of 39 saved, two paths, and a screen that another firmware or a program's own bytes left lit with other settings stays wrong until its power is taken. It is the way back if a glass shows the settings being stated ("Risks and open questions") |
| A failure that the program does not handle | Said once; waited out | *End the process at the library's line*: the report names a file and a line and no wire, the count that the program held is lost, and the line comes again at every restart. *Say it and return*: a hundred lines a second, and a text that is not there. *Leave repeats to the tool on the computer*: the board still sends them, and a program's own repeated lines would vanish |
| The letters and the place of print | One font; the whole glass from the top left | *The largest font in which the text fits*: a count that grows changes its size, and every font is in the image, 13 KB of dots. *A font as an argument*: a third thing to know in the first line. *The text's rectangle alone*: a shorter text leaves the longer one's end. *Centered*: a number moves by half a cell when it gains a digit |
| The mailbox | Left out where unused | *`_` kept*: a word that a first program has to explain. *Left out for spawned classes too*: an argument of two parts cannot be told from an argument and a mailbox |
| A part's type where it is one device | A second name of its kind | *Sealed*: it would keep a DHT11 out of an HC-SR04's function, and needs the build to look through a library's seal, which it refuses. *None*: `{wires : I2c.device}`, which the owner asked about |
| A word for the value that the functions take | None, or `create` by the owner's answer; never `start` | *`start` kept, giving a value with a result*: the answer that a first program throws away. *`start` kept beside `create`*: two words before the first reading |

## Risks and open questions

1. **Nobody has seen an SSD1306 take its settings again while it is lit.** That nothing shows is unverified: the sheet [F22] was not read for it and no glass was looked at. The by-eye test decides, and the way back is in "Alternatives considered" (tracker `screen_settings_restated_unseen`).
2. **`Screen.oled` is the SSD1306 alone.** A screen of 1.3 inches with an SH1106 is an OLED too, and its page's warning stays until that chip has a maker.
3. **A minus is `~`**, as `Int.toString` writes it (section 4), on the glass too, until the Basis has a function for a reading's text.
4. **The project file's line still states what the part's sheet knows**, `address = 0x3C, speed = 400000`, and the page gives it to copy. A library that states them for its part needs a made part to hang them on, and is not designed.

## Questions for the owner

**1. Is the value of a part made by a line of the program, or by the build?** (tracker `part_made_or_created`)

```sml
(* A: the build makes it. *)                (* B: the program makes it. *)
fun main {screen : Screen.oled} =           fun main {wires : I2c.device} =
  Screen.print (screen, "Hello!")             let val screen = Screen.create wires in
                                                Screen.print (screen, "Hello!")
                                              end
```

A count, which repeats, differs in its last line alone:

```sml
fun count (screen, n) =
  ( Screen.print (screen, Int.toString n)
  ; Process.sleep (Time.fromSeconds 1)
  ; count (screen, n + 1) )

fun main {screen : Screen.oled} = count (screen, 0)              (* A *)
fun main {wires : I2c.device} = count (Screen.create wires, 0)   (* B *)
```

In both, nothing answers a `result`: `create` asks nothing of the screen and cannot fail, and the first `print` waits and says the line. *What A costs the person*: nothing. *What A costs us*: for the kit's screen and every sensor nothing, since the part is its device; with the first part of several wires or the second chip, one rule of the build, a row of the plan of middle size, and one thing that whoever opens a library must know: the build calls its maker. *What B costs the person*: a line in every program with a part; two names for one thing, the wires and the screen; `I2c.device` in the first line; a `create` for a DHT11 that does nothing a person can see; `create` under a second name for a second chip, since one function takes one sort of wires; and for the T-Deck's screen three names in `main`. *What B costs us*: nothing in the build, ever, and it is what people know from other languages. By either answer `Screen.start` and `Mpu6050.start` go, and a program that handles a failure itself calls `Screen.clear` where it called `Screen.start`. Recommended: A. B's line is the step that the first complaint was about, under a better name.

**2. How large are the letters of `Screen.print`?** (`print_letters`) The same line, `Screen.print (screen, "Hello, world!")`, shows

```
A: Hello, world!        B: Hello, w
                           orld!
```

A is four lines of 16 characters, letters 16 dots high, some 3 mm on the kit's screen. B is two lines of 8, twice as large, the "Hello!" that was on the glass on 28 December. Recommended: A. A greeting, a label with its number and the three numbers of a motion sensor fit, and B stays one call away as `Screen.show` with `Screen.large`.

**3. What does a sensor's library call a reading?** (`plain_reading_names`)

```sml
Log.line (Int.toString (Dht11.celsius climate) ^ " C")                  (* A: the unit is the name; whole numbers *)
Log.line (Int.toString (Dht11.temperature climate div 1000) ^ " C")     (* B: the quantity is the name; thousandths *)
```

Recommended: A, and `read` for the function with a result in every sensor's library, as `Dht11.read` is, which renames one: `Mpu6050.acceleration` with a result becomes `Mpu6050.read`.
