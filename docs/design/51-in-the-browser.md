# 51 In the browser: a drawn board that runs a program

## Decisions every reader needs

- **The page is a board.** A visitor's program runs on the runtime itself, built by clang for WebAssembly, behind a port like any board's (section 14): `runtime/ports/page`. The drawn board has a table in C like every board's (section 13), with the contacts under the names that the real board prints, and the page starts a program as that board's ready-made firmware does (section 28): the same room for the program, the same policy, the same loader. So the project file of a program on the page is the one that the real board takes, and a refusal, a fault or a full heap comes out in the same place with the same words.
- **A part is a model on the far side of a contact.** The drivers above the pin are the ones that every port shares (`runtime/ports/pins`, `runtime/ports/bus`). Where a board's port has registers, the page's port has the bench: the parts that are on the contacts, each a small model in C that reads what the program drives and answers what the part would. A screen's model reads the bytes of its chip's own protocol, and a thermometer's answers with the pulses of its data sheet, so a library runs unchanged down to the wire.
- **The bench follows the program.** Each device that the loaded program holds gets the part that its kind and its library name, on the contact that the project file names. Nobody wires anything: change `led = "GP15"` to `"GP16"` and the light moves.
- **The picture is told numbers, and tells numbers back.** The engine runs in a worker. At most once for each frame that the screen draws, it says what an eye would see of each part: how bright, which colors, which dots. The page sends what a hand does: a press, a turn, a slider's value. The kinds of part and the numbers of each stand in one specification, `spec/page`, from which the port's C and the page's TypeScript get their tables. No code crosses, and the look of the page is laid over these messages.
- **The compiler in the page is `smlmc`'s own, and makes the same bytes.** It is the pure entry that `smlmc` is built on, as a WebAssembly module. An image that the page makes for a program is byte for byte the one that `smlmc` writes, the verifier judges it as it judges every image, and `make check-web` compares the two on every program of the tree. OCaml's `int` has 31 bits in that module and 63 in `smlmc`, so the compiler computes in 31 bits in both, and says so where a number does not fit ("The compiler's numbers").
- **Nothing leaves the browser, and nothing comes from elsewhere.** The page is a directory of static files. It loads no byte from another site, sets no cookie and counts no visitor. A shared program is text in the part of a link that no server is sent, and it is untrusted: shown as text, never run before the visitor presses Run, and compiled, verified and loaded as any other.
- **The guide is on the site, from the Markdown that the repository shows.** Each page of the guide is a file of `docs/` that reads well on GitHub, and the site's build makes an HTML page of it, with a title, a description and an address of its own ("The pages of the guide"). Such a page has no script unless it has a board, and reads whole without one.
- **The page has its own build, apart from the rest.** The owner allows any standard stack for a page, TypeScript, Tailwind or another, for the page alone (30 December 2026). This design takes TypeScript, HTML and CSS ("Costs"). They live in `web/`, and each package that they need is pinned by its hash. The core build, the host suites of `make gate`, a firmware and the download need no Node and none of the page's packages.

## Context and requirements

The owner, 30 December 2026: "We should also build an nice landing page and on-page board emulator where you can run programs", and of how: "we should compile it into wasm", by which the owner means both the compiler and the runtime. It belongs to the first public release, which is for hobbyists. The page's tone is the owner's sentence: "clean and slick, but don't make it look like typical ai/startup pages. Make it clean/playful/hobbist-focused". This section settles what runs and what the picture is told; the look is drawn over it, in the direction that "The landing page" records.

A visitor edits a small program, presses Run and sees it run on a drawn board, with nothing installed and with no server of ours. The requirements:

- the board's own names and the same project file as on the real board (section 13; the yardstick of choosing a pin without C);
- the parts of the first programs: a light, a button, a potentiometer, a strip of color LEDs, a panel of 64 by 32, a small screen, a thermometer with a slider, and what the program says;
- time that a person can watch, a program that never waits, and a tab that is hidden;
- a plain statement, on the page, of what is the same as on a real board and what is not;
- a program shared by its link, treated as untrusted input;
- errors at their line, in the words that `smlmc` and `smlm` use;
- keyboard and touch;
- a hostile program that cannot reach the page, the network or the visitor's machine;
- no third-party script, no tracking, and use without a network after the first visit;
- tests in our gate that compare the page with the native tools on the same programs.

Three facts of the tree shape the design.

- **The compiler's entry does no I/O.** `Cli.run` (`compiler/bin/cli.mli`) takes the arguments and one function that reads a file, and returns the files to write, the two texts and the status. `smlmc` is a small program around it that reads, writes and runs the verifier. The page is a second small program around the same entry.
- **The runtime builds for WebAssembly as it stands.** It is freestanding C23 with no static state, and clang's `wasm32` target compiles every source of the runtime's archive unchanged. A probe ran `examples/blink` in it under Node: the host tools' verdict on the image, the loader, the shared driver of output pins, and a level that changes every 250 ms ("Costs").
- **`smlm` on a host gives a program no board.** It loads an image with no table of devices, so `examples/blink` is refused there (`need_kind_unknown`). The gate's app runner (`runtime/test/app_runner.c`) prints a program's acts at its devices, but it gives each device a stand-in and reads no board's table. So the page's port has a native build of its own, and the module is compared with that. A program that holds no device is compared with `smlm` itself.

## Overview

### What runs where

Three things run in a visitor's browser, and each is alone with its job.

| Where | What | Made of |
|---|---|---|
| The page | The editor, the picture of the board, the controls, the console | TypeScript, HTML, CSS (`web/`) |
| The compiler's worker | One build: the two texts in, an image or a diagnostic out | The compiler's OCaml as a WebAssembly module |
| The board's worker | One engine with one program: verify, load, run; the bench | The runtime, the page's port, the parts' models: C as a WebAssembly module |

The page holds no fact about the language, the image or a device. It passes texts to the first worker, bytes to the second, and draws what the second says. A worker is the browser's own separation: it has no access to the page's document, and the page can end it at any moment.

### The compiler's numbers

`wasm_of_ocaml` makes the compiler's module, and OCaml's `int` has 31 bits there [X1]. A result that does not fit loses its high bits, and nothing says so. The compiler as it was would have made wrong images in a page, or refused right programs, by a rule that no reader of its code could see.

**The compiler has one arithmetic, of 31 bits, in every build.** One module, `checked_int`, stands in the place of OCaml's own integers in every file of the compiler, in `smlmc` as in the page's module. Each of its operations is exact, or stops the build. So a number that does not fit is found by the first native test that reaches it, and a page gets the image that `smlmc` makes or none.

**What can be greater has a type of its own width.** A word of an image is 32 bits. A count of bytes that a project file states, a position in bit data, a parameter of a device, a time, a sample of a sound and a cost that a loop multiplies are 64. A number of the program is of any size, as before. These widths are the same in both builds, so nothing is refused that was built before: a heap of 4 GiB in a project file and a bound of 2³¹ − 1 in a bit layout build in the page too.

**What holds it.** The module's names hide OCaml's own, those whose value differs between the two builds among them, so a file cannot reach past it by accident. A number written too wide in the source is an error of the build of the page's module. The two compilers are compared on every program of the tree ("Verification").

**What it costs.** An operation makes one or two comparisons more, which no build of an example shows ("Costs"). The digits of a number of any size are shorter, so a great decimal exponent costs more to read: 4,000 literals such as `1.0E~290` take 1.2 s natively, and took 0.8 s. Who writes a file of the compiler has one more question to answer, whether a number can pass 2³⁰, and is told by a test and not by a user when the answer was wrong.

**Deep and long programs.** The stack in a page is far shorter than a host's. What walks the blocks of a function, its instructions, or the calls between functions keeps its way in a list, so a long program takes memory there and no stack. What walks an expression recurses, as deep as the program nests; the parser bounds the nesting that is written, but a run of declarations, a long list, or functions that each end in the next are nested to the stages that follow (tracker `page_stack_walks`). Where the stack ends, the engine ends the build at once, no OCaml code of the module can catch it, and the caller says that the program is too deep and that nothing is written. Then the worker is thrown away, since the module was cut off at any point; so it is after any other error that leaves the module. A long build is held by the work that a build may take (section 8), which is counted and so the same on both sides, and by the page's own bound in time.

### The drawn board

**The Raspberry Pi Pico is drawn first.** It is the board that a hobbyist most likely has, and the one that the kit of the first programs is wired to (section 23; plan L4). Its table on the page lists what the Pico's own table lists (`runtime/ports/rp2/board_pico.c`): each contact as an output pin, an input pin, a PWM output and a strip; the three analog inputs; the pairs that carry I2C; the serial pins; the line of timed pulses; and the board's LED. The two tables are made from one list of contacts, so a contact cannot have one name there and another here, and no check compares them.

The second drawn board is the Interstate 75 W (section 35), whose socket takes the panel of 64 by 32: a panel is plugged into a socket that a Pico does not have, so on the page it comes with the board that has one. The third is the micro:bit V2 (section 36), which needs no part at all: its lights and buttons are its own. Each further board is a table from the board's own list, a row of what differs from the others in its build, and a picture.

**A board is a module of its own.** The site has one WebAssembly module for each drawn board, as a board has its own firmware: the same sources, with the board's table, its chip's blocks and the arena that its firmware promises a program. So no code asks at run time which board it is, and a visitor fetches a board only for a program that is for it. An example names its board. Choosing one of another board ends the board's worker, and the new board comes with the next Run. A link names the board of its program too: the board belongs to the program as the project file does, whose names of contacts are the board's.

**What the Interstate 75 W is on the page.** Its contacts are the board's own list, as the Pico's are: the connector's two, the three buttons, the color LED and the socket. The page draws the board as a sketch, not to its measures, and what it draws large is the panel. What the board has of its own has its part there: the panel, the LED, and two buttons, the first two that the program names. On the connector nothing is wired, so a device there has no part. The real board is experimental, and its ready-made firmware shows nothing on a panel yet (section 35); the example says both.

**What the micro:bit V2 is on the page.** Its contacts, its buttons A and B and the pins of its LEDs are the board's own list, which its firmware's table is made from too. The page draws the 25 LEDs and the two buttons larger than they are, because they are what a visitor plays with: on a phone each button lies under a thumb. The arena is that of the board's ready-made firmware without radio. On the edge connector nothing is wired, so a device there has no part. The accelerometer, the speaker, the microphone, the touch of the logo and the buses are not on the page's table, so a program that needs one is refused at load.

**What a program gets.** The page starts the program as the board's ready-made firmware does: an engine for one app in an arena of the size that the board's firmware has for it, a policy by which a request may name any entry of the table, the load, the start. That figure is the board's, stated once and read by both builds: the arena that the firmware promises a program (section 23, "The size of what stays"). The firmware on a board gives what its link leaves, which is that or a little more. So a program that fits the drawn Pico fits the Pico, and a heap whose size the project file leaves open fills here a little earlier than there.

**What the drawn board lacks.** No radio, no USB keyboard, no recorded sound and no values kept without power in the first version. Its table has no entry for them, so a program that needs one is refused at load with the words that a board without the part says.

### Parts

| Part | On | The model reads | The model answers | The picture is told |
|---|---|---|---|---|
| Light | An output pin or a PWM output | The level, or the wave | Nothing | How bright, as the share of the frame that the pin was high |
| Buzzer | A PWM output, under the library `tone` | The wave | Nothing | The pitch as it is now, or silence |
| Button | An input pin | The pull that the project file states | Its level: the pull's while up, the other while down; with no pull, the resistor is the button's own, to ground | Nothing: the hand tells it |
| Potentiometer | An analog input | Nothing | A voltage between ground and the supply | Nothing: the hand tells it |
| Strip of color LEDs | A strip's entry | The bytes that the driver sends, and how long the line rests behind them | Nothing | The color of each LED |
| Panel of 64 by 32 | The `HUB75` socket of a board that has one | The rows that the driver shows | Nothing | The color of each dot |
| Square of 25 LEDs | The five rows and five columns of the micro:bit V2, each an output pin | When each of the ten pins changes | Nothing | The light of each LED |
| Small screen | An I2C pair, at the address of an SSD1306 | The bytes of the chip's commands and data | An acknowledgment, as the chip gives | Each dot of the 128 by 64 |
| Thermometer | The line of timed pulses, under the library `dht11` or `dht22` | The start that the program drives | The pulses of the part's data sheet for the slider's two values | Nothing: the sliders tell it |
| What the program says | No contact: `Log.line` (section 39) | The app's queue of lines | Nothing | The lines, and how many were not kept |

**One rule places them.** After a load the engine knows each device that the program holds: its field, its kind, its contacts and what the project file states for it. The part is a function of these: an output pin or a PWM output is a light, but a PWM output under the library `tone` is a buzzer; an input pin is a button; an analog input is a potentiometer; a strip's entry is a strip of as many LEDs as the file states, and the entry of the panel's socket is the panel; the entries of the pins of a board's own LEDs, however many of them a program holds, are one square of LEDs; an I2C device at an address that a model has is that model; a pulse line under a library that a model has is that model. The table of this function is closed and stands in `spec/page`. The engine tells its host what it knows of each device by one call (section 14, "Health and the watchdog"), so the page reads no image for it.

**The library is the project file's.** No device tells its library: a library's type for a device is a second name of the kind (section 45), and an image has only the kind. So the board is told, with an image, which libraries its project file names. Where the file names no library that draws another part than the kind does, the kind gives the part. Where it names one alone, and the program holds one device of the kind, that device gets the library's part: a pulse line its thermometer, a PWM output its buzzer. Else nothing says which device is whose, and each of the kind is a contact with nothing on it. So a program with a buzzer and a lamp on a second PWM output shows neither, and says so; a lamp on an output pin is told apart by its kind.

**A device with no model is a contact with nothing on it.** The program runs, and the device answers as it does on a board where nothing is wired: an I2C address that does not acknowledge, a line that stays where its pull holds it. The page says which device has no part here, by the field's name. Nothing pretends.

**A light shows what an eye would see.** The port keeps how long each driven pin was high, and gives the share since it was last asked, which is once a frame. A light on a pin that a program switches a thousand times a second is dim, as it is on a desk, and so is one on a PWM output: brightness from a pin and from a wave are one number.

**The picture has a place for each part.** The build of the site draws every part in its place, and the page shows those that the bench has and leads a wire to each from each of the program's contacts. A board that has parts of its own shows those where it has them, and two of its buttons can be pressed at once. On the breadboard a button has one place, a light has one beside the board's own, and a potentiometer, a buzzer and a thermometer have one between them. The screen stands behind the breadboard and the strip lies before it, and the picture is higher by them where they are there. The screen is drawn larger than it is beside the board, since its dots at their true size are smaller than those of the visitor's own screen; the page says so. The strip lies in rows, each going back from the end of the one before, so the longest has its LEDs as large as a short one. A device whose part finds its place taken is named as one that has no part here, and its program runs. A press by a hand is told as at least 60 ms long, since a program looks at a button now and then and a tap can be shorter.

**A strip is read from its wire.** The driver of color LEDs is the board's own, and in the place of the chip's block that makes the signal stands the page's, which hands the frame's bytes to the model. Each LED takes its bytes and passes on the rest, so what is sent for more LEDs than the strip has is gone; it shows them once the line has rested for the latch time. The strip is as long as the project file states, and its LEDs take their bytes in the order that the file states or, where it states none, in the board's usual one: the page has the strip that the file describes, and cannot show that a visitor's own is another. A frame is out for as long as its bits and the latch take, about 1.2 ms for 30 LEDs. Until then the driver answers that it is busy, as on a board, and the program is told of the end at the first run behind it. The picture is told three bytes for an LED; one with a white part has its white in each. The page shows the hue that was sent, and the brightness by a root of the light: an eye finds an LED at a sixth of its light nearly as bright as at all of it, and a page that took the bytes for its own colors would show a strip at that light as dark.

**A panel is read from its list of transfers.** The driver of the panel is the board's own (section 34), and in the place of the chip's block that sends its list stands the page's. The model reads the words of the list that the hardware would send again and again, the colors at each clock, the row's address, the latch, and the time for which the row is lit, and gives each LED the share of a refresh for which each of its colors was lit. So a row or a color at the wrong line is wrong on the page as on the panel. A new picture is taken where the hardware would take it, at the end of a refresh, about 7 ms at most behind the program. The page shows each LED's light by the encoding of the visitor's screen, which is the true one for light, and a picture on a panel is made of all shades; a strip has the root instead, since few LEDs at a sixth of their light would seem dark there.

**The LEDs of a micro:bit are read from its ten pins.** The program lights one row at a time and goes from row to row, so at no moment is the picture on the pins. The model keeps for how long each LED had its row high and its column low, and tells the light a round at a time. A round ends where a row begins that has already been lit in it before another, so a picture whose rows all have their turns within 50 ms is told whole and once; and it ends after 50 ms at the latest, because what is further apart than that an eye sees apart. The light of an LED is its share of the round, and from an eighth on it is as bright as it gets: in a round of five rows none has more than a fifth, and a turn of the browser's timer is not exact. An LED that is lit for a third of its row's turn shows about half of the light, which an eye finds three quarters as bright. The rule follows the rows. A program that goes from column to column, and raises the rows anew at each, is shown one column at a time, which is wrong of it (tracker `page_leds_by_columns`). The ten pins are ten devices of the program and one part: the first of them tells the picture, the others tell nothing, and the page names the part once.

**A buzzer is drawn and is silent.** By its kind it is a PWM output, and as a light it would glow at half its brightness for every pitch alike, which is wrong of the part and tells nothing. The library `tone` makes nothing but pitches, so its name decides, by the rule that a thermometer needs anyway. The picture is told the pitch and shows it. The page does not sound it in the first version: a browser gives a page sound only after the visitor's own gesture, a page that beeps is not wanted by everybody, and the pitch once a frame is too coarse for a tune. The pitch is in the message, so sound can be laid over it.

**A model is a pure function** of what the program drove and what the visitor set, with the state that the part itself would keep (a screen's dots, its address pointer). It is C with no clock, no page and no state of its own that lies anywhere but with its caller, so a host test runs it with no browser.

**An exchange on a bus takes no time.** Its outcome is there when the program first looks. On a board it comes later by the time of the wires, less than a thousandth of a second for 32 bytes at 400 kHz, and the program waits for it. Here each such wait would be a turn of the worker, whose timer counts whole milliseconds at the least, and a full glass goes out in more than thirty exchanges: with the wires' time a game would be slower in the page than on the board. The cost is that a program which its bus alone holds back runs faster in the page. One that goes by the clock, as a game with its frames does, keeps its pace.

**A chip has one model, for the page and for the gate's runner.** The runner of the gate (`runtime/test/app_runner.c`) has parts of its own on a program's devices. Two models of one screen could differ, and then a game would be right in the gate and wrong on the page. So what a chip does with the bytes or the pulses of its data sheet is one source, a pure function as every model here, and both are built with it: the SSD1306 with its memory and its settings, and the answer of a DHT11 and of a DHT22 to a start, from a temperature and a humidity. What the runner adds stays the runner's and lies outside the model: a part that is unplugged or loses its power at a stated exchange, an answer that is cut short or damaged, a look at the glass by a byte that no chip has. A real part's ideal model has none of these, and the page none of the runner's.

The runner's button and its knob are no models. They are scripts, which count the reads of a program and answer the next value whatever the contact's pull is, so that a program's acts do not depend on time. The page's button and potentiometer are what a hand sets at a moment, below the driver of the pin. There is nothing of one in the other to share.

**The line of timed pulses** has the kind's own driver (section 43), and in the place of the chip's recorder stands the page's. It works out the reply when the turn begins, from the pulse and the slider's values of that moment: a sensor hears a pulse on its own wire alone, and a wire that nothing answers on stays high behind it. The turn then lasts on the page's clock as long as it would on a board, and until its end the driver answers that it is busy. The program is told of the end at the first run behind it, and a program that is stopped in a turn leaves none to the next. The pulse shows at no contact of the picture.

**Serial pins** carry bytes to nobody in the first version: a writer accepts and the bytes are shown in the console as bytes from that pin; a reader has no input. A part that talks over them is later work.

### Time

**The page's clock.** The port's `now` is the browser's monotonic clock in the worker, less the time that the board was paused, in microseconds. It never decreases, as section 14 requires.

**The loop** is section 14's: a bounded run, then a wait. A run is granted fuel for a few milliseconds of work. Between two runs the worker returns to the browser, which hands it the page's messages. When no process can run, the worker waits for the earlier of the wake time and a message. The port arms no alarm: a timer that falls due within a run is served at the next, so it is late by one run at most, which is the page's statement about timing.

**A program that never waits** takes each grant whole. The worker still returns between runs, so a press, Stop and Pause arrive, the lights are told, and the page stays as it was. The page shows that the program is busy. Scheduling among the program's processes is the engine's, by fuel, as on a board (section 11).

**A hidden tab pauses the board.** When the page is hidden the worker stops running and the clock stops; when it is shown again both go on, and a wait that had 200 ms left has 200 ms left. A real board does not pause, and the page says so. The reason is the visitor's battery, and that a browser gives a hidden page's timers no promptness that a design could state. The visitor's Pause is the same pause.

**The start of chance** (section 14) is the browser's, asked once as the engine is made; a test states it.

### The same, and not the same

The page prints this table beside the board, in these words or shorter ones.

| The same as on the real board | Not the same |
|---|---|
| The language, its results, floating point bit for bit, and its faults | Speed: the page is as fast as the visitor's computer, far faster than a board, and no figure of it says anything of a board |
| The project file, the names of the contacts, and every refusal of a load | Timing: a wait ends up to a few milliseconds late, and a hidden tab pauses everything |
| The fault when the memory runs out, and the memory a program can count on; a board may have a little more | Electricity: a contact is high or low, never in between; nothing is damaged by a wrong wire; a part needs no supply |
| The drivers above the pin, the libraries, and the bytes and pulses that a part is sent | Parts: only those of the table above, each an ideal one that never fails by itself, a thermometer answers however soon it is asked again, and what goes over a bus is there at once; a buzzer shows its pitch and makes no sound |
| Processes, messages, restarts, what a program says | What the drawn board lacks: radio, USB keyboard, recorded sound, values kept without power |

### One build, one run

**Run** takes the two texts of the editor, the project file and the program, which are called as the example is, `NAME.toml` and `NAME.sml`. A text that the visitor did not change has its image already, the one that ships. A change ends the program that runs, so the board never runs another text than the one that is shown.

1. The compiler's worker builds them: `smlmc build` with those two files and no other file to read; the libraries are the ones that ship inside the compiler (section 37). The answer is an image with the places of the project file's entries and the libraries that the file names, as the compiler read them, or a diagnostic with its places.
2. The board's worker judges the image as `smlm-verify` does, by the same function of the runtime (section 10, "Verification"), in a room of the module that is enough for every image that has a place on the board: the container reader, admission, the verifier's checks at build. This is the step that `smlmc` takes before it keeps an image, and a refusal here is a defect of the compiler, said as one.
3. The same worker ends the engine that ran before, makes a new one in a cleared arena, loads and starts. A refusal of the load is shown at the line of the project file's entry that it concerns.
4. The worker says which parts are on the bench, and the picture draws them. Then the loop runs.

Stop ends the engine and clears the bench's lights. A new Run never reuses an engine.

**The first example runs before the compiler arrives.** The examples' images are built by the release's `smlmc` when the site is built and ship beside their texts. The page shows its first example running as soon as the board's module is ready, and loads the compiler's module behind it. The site's build refuses an example whose shipped image is not the one that the page's compiler makes from the shipped texts.

### Errors

**One wording.** A diagnostic of the build is the text that `smlmc` prints, with its excerpt. The compiler's module gives the places beside the text, from where the text is made, so that the editor marks the line and the columns; nothing reads them back out of the words. A refusal of a load, a fault, a restart and a full heap are said in `smlm`'s words, from the sources that `smlm` says them with, at the line that the image's own table of places gives. Those sources write through a sink that their caller hands them, and tell it which line of the author's a line of words is about, so the board's module links them and no sentence is typed a second time in TypeScript.

**What the page itself says** is short and its own: that the compiler is loading, that the program is busy, that a text was changed, that the board is paused, that a device has no part here, that a link's program is not yet run, and the refusals of "Failure handling".

### A shared program

A link to a program holds the two texts, and which board they are for, in the fragment of the address, the part after `#`, which a browser sends to no server. The texts are written in the URL's alphabet, each by itself, and compressed where the browser has the means and the link gets shorter by it. A link without compression has room for the two longest texts, so every program within the bounds has a link. A link holds no image and no setting of a part.

**Share this program** makes the link of the two texts as they stand, shows it in a field and copies it. The copying is the browser's own command on what is selected, which a page that came over plain http has too; where the browser refuses it, the page says so and the visitor copies the link by hand. Making a link changes neither the page's address nor what the page keeps.

Opening such a link puts the texts in the editor, in a place of their own beside the examples, so that no text which the visitor has there is replaced, and runs nothing. The page says that the program came in a link and waits for Run. Reading is bounded: the fragment's length, the size of each text after decompression, which stops at the bound, and their encoding, which must be UTF-8. A fragment that fails any of these is dropped with one sentence, and the page opens as it does without a link, or stays as it is if it was open. A fragment that has not the form of a program at all is a place in the page, and nothing is said of it.

### Keyboard and touch

Every control is the browser's own kind of control, a button, a slider, a list, so it takes the focus, has a name that a screen reader says, and works by key. A drawn button is pressed while a pointer is down on it, by mouse, finger or pen alike, and while Space or Enter is held when it has the focus. Where the board prints a letter at each of its buttons, as A and B, the key of that letter presses its button while either has the focus, so two buttons are played without moving the focus between them; the page says these keys, and they are nobody's while a text has the focus. A knob and a thermometer are sliders. Run has a key of its own. The editor leaves the Tab key to the browser, so the keyboard is never caught in it, and the page says both keys. In the project file the caret points at a device as a pointer does. On a narrow screen the editor and the board are one above the other, Run stays in sight from the board to the end of the texts, what a finger touches is at least 44 points high and wide, and nothing needs a hover.

What the parts show is also text, in two places that a screen reader alone has. One says how each part is now, and is there to be read at any time. The other has what is new said aloud, no faster than a person can follow: a saying waits until the one before it has been read out, and only the page's own words, which answer something that the visitor did, come at once. What changes again and again, a blinking light, a game's screen, a program that writes without end, is said once with how often it changes, and again only when it has come to rest. What changes after a press or a turn is an answer to it and is said each time, also what lasted no longer than a tap. A screen is said to show a picture, not what is written on it. What the program and the board write is said as what stands below the board, so that it is not taken for the page's own word.

**A press before the page's code has come is kept.** The controls are in the page's text and are seen before the code that hears them, for seconds on a slow connection. One short script stands before the first control, keeps what is pressed and gives it to the page once it is open. Run is the exception: the first program begins by itself, and one that came in a link is to be read first. Until then the console says that the board is coming; and where the page's code does not come, or the browser cannot read it, the same script says that in its place.

### The player

**What runs programs in a page is one piece, the player**: the editor, Run, the drawn board with what a hand moves, and what the program says. Any page of the site can hold it, and the landing page is one that does. A page holds one, with one board at work, one compiler and one editor. So a page with many steps is a list of programs that are chosen one after another, and no page ever has two boards to run.

**The page's own text is the list.** Each program stands there colored, with its project file, its board and the libraries that it names, and the player reads what there is to choose from that. So nothing of a page is missing where no script runs. The page draws the boards that its programs are for and no other. The markup that the player looks for has one source in the site's build, and a page puts the parts of it where it wants them.

**A program's name is its place on the site.** At that place lies the image that the site was built with, and under that name the browser keeps what the reader made of the text. What stands behind the name's last slash is what the two files are called in a diagnostic. So each step of a tutorial keeps a text of its own, though all of them build one file. A link always has a dot in it and a name never has, so what is kept of one is not taken for the other, on whichever page it was kept.

**The page decides two things.** One is which program is shown, and when: until the first is chosen, nothing of a board is asked for. The other is when the compiler comes, which is most of what a visitor can load: behind the first program, where a page expects a change, or only once a text was changed. In both the images that ship run without it.

**What runs unasked is not the page's to decide.** A program that the site ships runs when it is chosen. The reader's own text and one that came in a link wait for Run, on every page. The way back from the reader's text to the shipped one, and to the reader's again, is the player's too.

### The landing page

One screen, with the emulator in it and running. What the page has beside the player is its own: the list to choose from, the link that a program is shared by, and the figures below.

1. **The name and two sentences**: a short program makes a board blink, read a sensor or draw; and a mistake stops one part of a program, says its line, and leaves the rest running.
2. **The emulator**, showing `examples/blink` on the drawn Pico as soon as it can: the two texts in an editor, Run and Stop, the board, the console. Beside it a short list of examples: a button and a light, a knob that dims a light, a tune on a buzzer beside a button that goes on working, a strip in the colors of the rainbow, the room's temperature on a small screen, a process that makes a mistake and is started again, a game on the small screen (section 50), and flames on a panel.
3. **Three things to try**, each one line, with the first example: move the light to another contact in the project file; make a mistake and see its line marked; share the program by its link.
4. **The boards** that somebody has run a program on, each with a small picture, what was tried on it in the words of `docs/tried.md`, and whether it is experimental. A drawn board whose real one is experimental, the Interstate 75 W among them, says so too.
5. **The same, and not the same**: the table above, in shorter words.
6. **Get it**: the download, the first hour with a board, the sections of the guide, the source and its license.
7. **Your data**: nothing leaves this page; no cookies; a shared link carries the program in the link itself.

**What it says of the release follows from one value**, the version that the runtime has (section 28): the sentence at the head of the page, whether there is a download and where, and the state of the repository whose sources the links lead to. Before the release that is what the repository holds today; in a release's site it is the release's own tag. The guide is on the site itself; the source is read at the repository, where it is kept. The landing page leads to a page of the guide as the guide's own pages do, by the name of its file, and the build refuses a name that is not in the sources that it builds from.

Below the first screen: the examples at length, and the language in a few short programs. The art is not this section's, but for its direction.

**The direction of the look** is the owner's, of 30 December 2026: clean and playful, for hobbyists, and not like a typical startup's page. Its model is the cover of a printed journal of the 1970s: flat yellow, red-orange and black; heavy condensed type; one slanted shape, repeated. The page takes the principles of such a cover, few flat colors, large type and one shape that repeats, and none of its marks: no title, emblem, lettering or picture of a journal that exists is copied or imitated.

### The pages of the guide

The reader programs already, in Python, JavaScript or for an Arduino, and may never have met a microcontroller (the owner, 1 January 2027). The guide has four sections, which stand in one bar at the head of every page: **Language**, **Boards**, **Tutorials** and **Reference**. Each section opens with a page that says what is in it, and one entrance, *Learn SML/M*, asks what the reader has and leads on: somebody who programs, somebody with a board, somebody new to all of it.

**One text, in two places.** A page is a file of `docs/`, in the Markdown that GitHub shows, with no mark of ours in it: no header of settings, no line that only the site understands. What the site needs beyond the text stands in one list of the build, a row for each page: its file, its address, its title and its description. A page is added by writing the file and the row.

**The Markdown is read by the build itself**, and it reads only the forms that our pages use: headings, paragraphs, lists, tables, blocks of code, pictures, links, and words in code or in bold. A form that it does not know ends the build with the file and the line, so nothing comes out otherwise than it was meant. A program is colored by what colors the landing page's.

**A link names a file, as on GitHub.** The build turns it into an address: of the page, where the file has one; of the file at the repository, in the state that the release follows, where it has none. A link to a file that is not there, or to a heading that its page lacks, ends the build. So no link of the site leads to a file's view at GitHub where the site has the page, and neither a writer nor the landing page types an address of the site. A heading's anchor is the one that GitHub gives it, so a link to a heading works in both places.

**An address is made to last.** It is words in lower case that say what the page is about, below the word of its section, and ends in a slash: `reference/numbers/`, `boards/pico-2/`. It holds no number of an order, no name of a file's kind and no version. People pass addresses on, so a page that is published keeps its address; where a text is parted or moves, the old address keeps a page that leads on.

**The site's own address stands in one place of the build**, since it may change with a domain. A link within the site is relative, and so are the addresses of its styles and pictures. Two things need the whole address and take it from there: the line by which a page names itself as the first address of its text, which also stands at GitHub, and the map of the site, `sitemap.xml`, which lists every page for a search engine. The build writes the domain of that address into a file `CNAME`, by which GitHub's static pages know for which domain they answer. The address is `https://sml-m.org/` (the owner, 1 January 2027); the site works below the repository's own address too.

**A page looks like the landing page**: its bar, its letters and its flat colors, which stay as they are where a browser asks for a dark page. On a wide screen the headings of the page stand beside the text, on a narrow one before it. A table or a block of code that is wider than the screen scrolls in its own box, and the page never does.

**A board in a page.** A page whose tutorial has programs holds the player. Each step is a program of its list. Where the reader scrolls to another step, the page offers it and replaces nothing by itself. Going on takes the next step's own text, and a control takes the reader's along. On a wide screen the player stays in sight beside the text, on a phone at the top. The board is loaded when the player comes into sight, and the compiler at the first change of a text. Such a page has the landing page's content policy.

**What each pin of a board can do is made from the board's own table in C.** Whoever asks where GP16 is gets the answer first on the board's page, at GitHub as on the site. So the tables and the two pictures, from above and turned over, stand in `docs/` as text and as files, and the build makes them anew from the table that the firmware has: where they differ, `make check-web` fails and says what the page has to be. A writer copies that and types none of it. What C does not know, a contact's place, its printed name and what the supplies are, stands once beside the drawing, from the maker's data sheet [H49, H67]. Each line that the page offers for a project file is built, and loaded over the same table. On the site the picture's contacts are links, each to a card that says what can be joined there, with the line for it. The card is shown by the address alone, so such a page has no script, and an address such as `boards/pico/#gp16` leads to one pin. These tables and pictures are the one thing made from a source that the repository keeps: nobody at GitHub could read them otherwise, and the check holds them. Another board needs its list of contacts, its two pictures, its page, and its rows in the check.

**Hosting.** The site's build writes one directory of static files, which any host that serves a directory unchanged can publish. Nothing in it needs a header that a static host cannot set, a server's code or a database, and every address that a browser follows within it is relative, so it works below a path as at a host's root. An address that ends in a slash is a directory with an `index.html`, which such a host gives. The owner publishes it; which host and which address are the owner's.

## Invariants

- **An image reaches an engine only through the verdict and the loader.** *Why it holds:* the board's module has one way in for bytes, and it judges before it loads. *What would break it:* a second entry that loads. *How checked:* the module's exports are a closed list that the build compares; a seeded build that skips the verdict fails the forbidden samples.
- **Every image that the page runs was made in the page or shipped with it, from text.** *Why:* a link carries text alone, and the page has no control that takes an image. *Checked:* a link that holds bytes which are no text is refused.
- **The page's compiler and `smlmc` make the same bytes and the same diagnostics.** *Why:* they are one source with one arithmetic, and `make check-web` compares them on every program of its corpus. *What would break it:* a difference between the two ways the source is built. *Checked:* the differential of "Verification".
- **The names on a picture are its board's table's.** *Why:* each picture's contacts are marked with printed names, and the site's build compares them with the board's table, one for one.
- **The page takes at most one message for each frame from the board's worker, of bounded size.** *Why:* a worker speaks only to answer, and answers once; the page asks at a frame, and not again before the answer. The worker keeps what changed until then. So no program floods the page, however fast it switches a pin or speaks.
- **The board's memory is fixed.** *Why:* the engine allocates nothing beyond its arena, the verdict has a room of its own that no image can exceed, the module's memory states its greatest size as its first size, and nothing grows it. An image larger than a program's place on the board has no room.
- **No request leaves the page's own host.** *Why:* the page's content policy allows only its own origin, and the build refuses a file that names another. The one exception asks for nothing until the visitor follows it: a link. The landing page has links to the project's own repository alone, and a page of the guide those to other sites that its Markdown has. *Checked:* by the build over the built directory, and by a test in browsers whose proxy is the test's own server, which answers for the site alone and lists what else the page or a worker asks for by HTTP. It does not see what a Mac's WebKit asks of this very machine, nor a way out that is not HTTP, such as WebRTC, which nothing of the page uses.
- **The board's clock never decreases, and does not move while the board is paused.**

## Interfaces

- **The compiler's module**: one call, `smlmc`'s words and a function that gives a file's bytes, and out the status, the two texts, the places of the diagnostics, the libraries that the project file names, and the files that `smlmc` would write, an image among them. It reads no file but those it is handed and writes none. Beside the call it holds the answer for a program that is too deep, which its caller gives, since the call cannot. It is one short file of OCaml over the `js_of_ocaml` library, with its types stated in TypeScript for the page's side; the comparison holds the two together.
- **The board's module**: room for an image, and for what the start is to know of its project file: the file's name and the places that `smlmc` wrote with the image; judge, load and start, told of the libraries that the file names; one run for a grant, with the reason and the wake time; a hand's value for a part, refused where the part takes none such; what the bench holds; what each part shows; the next lines said; and in `smlm`'s words what became of the program since the last call, the refusal of its load or each fault, once the lines that it said before are taken, with the line of the author's that each line of the words is about. The words are made as `smlm` makes them of a board: the port writes the report of a ready-made firmware (section 28) and reads it. More words than there is room for end in three dots. Its imports are the clock and nothing else. Every call takes and gives numbers, may come at any time but from within the clock, and answers. A light's first share, as a program's first wait, counts from the start of the program, wherever the clock is then. Asking for room ends the program that runs, since its engine reads the image where it lies; so new bytes never come under a running engine, and none are copied. A clock that goes back, or says what is no time, stands where it was.
- **`spec/page`**: the kinds of part, which kind, address, entry or library places each, what each shows and takes, with their bounds; what the start of a program answers; and the two workers' messages. Each message carries the number of the run or the build that it is about, and the page takes none of a number that is not its last, but for the two that are about the worker itself: that a program ended its stack, and that the browser cannot run the compiler. The page then ends that worker. After a program that ended the stack it makes a new one, to which a build that has no answer yet goes, and it says nothing of the older program. It generates the C and the TypeScript tables. Neither side types a number of the other's.
- **The link**: the form of the fragment, with its bounds, in `spec/page`.
- **The guide's list**: a row for each page, with its file, address, title and description. Two pages with one file, address, title or description, an address outside the four sections and the entrance, and a file that is not there end the build.
- **The build**: `make web` writes the site's directory; `make check-web` runs the page's tests, of which `make check-page-compiler` is the compiler's; `make fetch-web` fetches the page's packages, each against its pinned hash, and `make fetch-browsers` the browsers of the last test. None is part of `make gate`'s host suites, which build and test the port's C natively with no Node.

## Failure handling

| What happens | What the visitor is told | What the page does |
|---|---|---|
| The visitor changes a text | That it is changed and waits for Run; and where the browser keeps nothing for the page, that a reload loses it | Ends the program that runs |
| The program does not build | `smlmc`'s diagnostic, marked at its line | Runs nothing |
| The build runs longer than its bound, or is nested too deep for the module's stack | That the program is too large for the page, and that `smlmc` builds it | Ends the compiler's worker and makes a new one |
| The compiler fails otherwise | That this is a defect of the compiler | Ends the compiler's worker and makes a new one |
| The compiler's files do not come | That Run asks for them again | Runs nothing |
| The verdict refuses an image | That the compiler has a defect, with the rule | Runs nothing |
| An example's files do not come | That Run asks for them again | Runs nothing |
| The load refuses | `smlm`'s words, at the project file's line | Runs nothing |
| A process faults | `smlm`'s words, at the program's line | The engine goes on as the project file says (section 12) |
| The board's worker answers no more, or fails | That the board was reset | Ends the worker, makes a new one. One that never answered is waited for, since its files may be long in coming. Where another board answered before, the page can be asked again for this one's |
| A browser lacks what the compiler's module needs | That this browser runs the examples as they are, and what a newer one or the download adds | Runs shipped images; the editor is read-only |
| A browser lacks WebAssembly or scripts | The page's text, a picture, the download | Nothing runs |
| A link's fragment is refused | One sentence | Opens as without a link |

Nothing here is silent, and nothing shows a result that was not computed: a page that cannot build says so and never runs an older image under a newer text.

## Security

**Who is trusted with what.** The visitor's text, a link's text and every image are untrusted. The page's own files are trusted as the site that serves them is. The visitor's browser is the visitor's.

**A hostile program.** It is an image like any other, and what holds it on a board holds it here: the verifier, the loader, its quotas, fuel. Beyond that it is inside a WebAssembly module, which can touch nothing but its own memory and the imports it was given, and those are the clock alone. It can name no address, no file, no other tab and no part of the page. It cannot use the network: the module has no import that could, and the worker's own code makes no request after it has loaded. Time is bounded by the grant of each run and by the page's power to end the worker; memory by the fixed arena; what it says by the queue's bound and the console's.

**A hostile text.** The compiler takes untrusted source as it does on a host: bounded sizes, a diagnostic and no crash. The page adds a bound in time, and the worker's end as the remedy for a build that exceeds it or exhausts the stack.

**Text on the page.** Every text that did not come from the page's own files, a field's name, a line that a program said, a diagnostic's excerpt, a link's program, reaches the document as text and never as markup, through one function. The editor and the console show control characters, direction overrides and invisible format characters as visible marks, since a shared program is read before it is run. What the editor shows is drawn in the order of the text, whatever such a character asks for.

**The guide's pages** are our own text, but a text about a language is full of signs that mean something in HTML. Every letter of a page's Markdown, its title and its description goes into the HTML through the one function of the build that escapes, in a text and in an attribute alike; the Markdown has no way to write markup. A link leads to a file of the tree or to an `https:` address, and nothing else is taken for one. A page of the guide without a board has a policy that allows no script at all.

**The page's content policy** allows scripts, styles, workers, images, fonts and requests from the page's own origin alone, and nothing inline. It is stated in the document itself, since a static host sets no header. A browser takes a worker's policy from the header of the worker's own file, so a worker here has none. The workers alone compile WebAssembly, so the page's policy does not allow it, and in each of the three engines the page runs so. What holds a program in a worker is that its module has no import for a request, and that the worker's code makes none behind its own files. Whether another site may show the page in a frame is a header's matter and so the host's; the page keeps nothing that such a frame could misuse.

**What the page keeps.** The visitor's last texts, in the browser's storage for this site, so that a reload loses nothing: one for each program of a page, and one for each link whose program the visitor changed, under that link. What a link brought is kept only once the visitor changes it, and opening another link replaces none of them. The landing page at an address with no link has the program of the link that was changed last at hand beside the examples, not shown and not run. Their number has no bound but the browser's own, at which the page says that a text is not kept. Nothing else, and nothing is sent anywhere. A browser keeps one storage for an origin, so at an address such as `OWNER.github.io/REPOSITORY/` the owner's other pages at that host can read these texts too.

**The supply of the page's packages.** They are fetched only by the explicit step, each checked against its pinned hash, as every other input of the build is, by no package manager, so no script of theirs is run. The browsers of the test are tools and not inputs of the site: Playwright's installer brings the builds that its pinned release names, by a step of its own, and the tree has no hash of them. What ships to a visitor is the page's own code, the letters and the modules; the build tools ship nothing.

**What the page has of others.** The site has one text, `notices.txt`, which the page's foot names, with the license and the notices of every part that others hold in the modules, and with those in the Basis and the libraries. The build reads what those parts are from what the modules are linked from, by the table and the rules of the download (section 21, "The archive"): each board's module by its linker's map, the compiler's by dune's own description of its packages, and the runtime that `wasm_of_ocaml` links into it by the sources of its release, which have to be those of the installed one. JavaScript of the older runtime of `js_of_ocaml` is in the site only where the compiler needs a primitive of it, which it does not, and the build refuses a script that has some. A part with no row in the table, or terms in a source that no row grants, ends `make web`. The runtime holds more than its package's license says: the decoder of zstd and the reference code of BLAKE2, in C. A part that nothing in the page calls is listed all the same, since the runtime's sources are taken whole.

**What the LGPL asks of the site.** OCaml's library, menhirLib and the runtime of `wasm_of_ocaml` are under the LGPL, each with an exception for a program that is linked with it. The exception frees such a program from what clause 6 would ask, the source or the objects to link it again among it, on one condition: that the version linked is one publicly distributed, unmodified or itself under the LGPL. The compiler's module is such a program, and the site links the releases as they are. So the site owes no source; it gives the license, the notice and the address of each source all the same, as the download does. A change of ours to one of the three would have to be published before the site has it.

## Verification

Each check is paired with a seeded fault that it must catch.

| Check | Passes when | Seeded fault that it catches |
|---|---|---|
| The parts' models, on a host with no browser (`make gate`) | A screen's model shows the dots that the library's bytes mean; a thermometer's pulses read back as the slider's values; a light's share is the pin's; a strip shows what its bytes mean once its line has rested | A column drawn one to the right; a bit of the humidity exchanged; a temperature below zero without its sign; a screen that answers at every address; a share that counts changes instead of time; a wave whose period is taken for its high time; a knob that reaches half the supply; an LED's bytes taken in another order; a frame that follows before the line has rested |
| The rule that places the parts, on every program of the cases of `spec/page` (`make gate`) | Each device has the part that the specification derives | A rule with no look at the libraries |
| The LEDs of the micro:bit V2, on a host with no browser and through the page's own runner (`make gate`) | An LED has the light of its share of a round, and a dark one none; the pictures of `examples/snake_leds`, turned by both buttons, are one for one and in order those that the levels of the ten pins mean by a second computation; `examples/heart` ends in the picture that the end-to-end suite keeps of it | An LED one column to the right; rows and columns exchanged; the buttons A and B exchanged; an LED lit for a third of its turn taken for a whole one |
| A panel, on a host with no browser and through the page's own runner (`make gate`) | Each LED has the color that the program gave it, at the share of the time for which the driver lights it; the pictures of `examples/flames` are, one for one and in order, those that a second computation of the same fire gives | One row shifted; red and blue exchanged; the socket's name wrong in the table: the load is refused |
| The examples on the drawn board, natively, by the port's own runner (`make gate`) | Each example's acts at its devices are as its test states, under scripted presses and turns | A button that answers the pull's level when down; a strip one LED short |
| The compiler's module against `smlmc` (`make check-web`) | The same image bytes for every program of `examples/`, `bench/` and the compiler's end-to-end corpus, and for 200 generated programs under a fixed seed; the same diagnostic for every refused program | A carry between two digits dropped. One mended place put back: no image, and the words for a number too wide. The same with one operator let through: other bytes. A literal too wide for the module: no module |
| The board's module against the native build (`make check-web`) | The same lines of acts for the same images, inputs and clock, under Node | A level inverted at the port; a run that ignores its wake time |
| `smlm`'s words in the module (natively in `make gate`, and in `make check-web`) | Each fault of the compiler's end-to-end corpus is said byte for byte as `smlm` says it, and a refusal at its line of the project file; a name in them is escaped | One word changed |
| The verdict in the module | Every forbidden sample of the verifier's suites is refused with its rule | A build that loads without judging |
| Each example of the page, its worker and its page under Node | Under the same presses and turns the page is shown the lights, the pitches, the pictures and the words of the native build, in the same order | A press that is not heard; two buttons in each other's place; LEDs one column to the right; a module that is told of no library; a turn whose high bits are lost |
| A program that never waits | Each run comes back at its grant, and the program is stopped between two | A run that goes past its grant |
| The clock | It does not move across a pause, and never decreases | A clock that runs while hidden |
| Messages | One for a frame at most, under a program that switches a pin without rest and one that speaks without rest | A message for each change |
| A link | The two texts come back as they went in; an oversized, truncated or non-text fragment is refused, each case of `spec/page` by its own reason; links changed at random are refused or are the texts that they hold; the visitor's own texts stay; nothing runs before Run | A reader with no bound after decompression; a link's program taken for one that ships; one kept over another's |
| No foreign byte | The built directory names no other origin but in a link, on the landing page to the repository alone; in each engine every drive of the row "The page in a browser" asks for the site's own files alone, its policy refuses nothing, and before the compiler a first visit asks for the first screen of "Costs" and no more | A script tag that names another site, with the page's policy, which refuses it, and without, where the request is counted; a picture at the repository's address; a file asked for at the root of a host that has the site below a path; a worker, which has no policy, that asks another site |
| Keys and what is said | Under Node: the editor leaves every key but the one for Run to the browser; a minute of a blinking light and a moving screen is two sayings at most; a saying waits for the one before it; a tap's effect is said | An editor that keeps the Tab key; a saying that does not wait; a change said again and again; a share of one frame taken for a dimmed light; a short press unsaid |
| The page in a browser | In three browser engines: the first example's light changes; each example runs and is stopped; an edit and Run change the light; a mistake is marked at its line; a press and a slider arrive; the buttons A and B turn the snake, the one by a pointer and the other by its key; the three things to try do what the page says; a press before the page's code has come is kept, but one on Run is not; code that does not come is said; a link is made, and opened in a browser that has loaded nothing before it does not even ask for the board until Run; the keyboard alone does all of it; a second page, at another depth of the site, holds the player with one program of its own, asks for the compiler at the first change and not before, and keeps its text apart from the landing page's. In a window 1440 wide and in one 390 wide | An editor that keeps the Tab key; a press that is not kept; one on Run that is; two buttons in each other's place; a letter that presses nothing; a link's program that runs at once; a board that comes before Run; a compiler that comes before a change; a text of another page taken for a link's |
| What is said of the release | With another version the site differs in the page's text alone, and there in every word of the release | A link to a page that is not in the sources |
| A page of the guide | Each form of the Markdown comes out as the HTML that it means, with every sign of its text; a page has a title, a description, an address of its own in the map, and no script | A sign of HTML in a text, in a title and in an address; a form that the reader does not know; a link to a file, a page or a heading that is not there; two pages with one title; a file that is gone |
| The pins on a board's page | The page's tables and pictures are those of the board's table in C, its places those of the maker's pinout, and the board takes each line that the page has for a pin | A wave's counter, a serial line, the data and the clock of a bus exchanged in the table; a pin more, and one less; a line for a pin that the board has not |
| The guide in a browser | In three engines, 1440 and 390 wide: every page asks for the site's own files alone and is never wider than the window, and the landing page's bar leads to each section | A table with no box of its own |
| The shipped images | Each is what the page's compiler makes from the shipped texts | A stale image |
| The budget of bytes | The first screen, all that the first board's visitor can load, and what each other board adds are, by gzip, within "Costs"; a browser asks for no file of a board that was not chosen | A board's module, the first's and another's, as large as one that is built without optimization, and so the compiler's script; another board's module asked for at once |

The differentials run under Node, which runs the modules as a browser does. The browser test is the last and the smallest: it proves the wiring of the page, not the language.

**The three engines** are Playwright's Chromium and Firefox, and WebKit. On a Mac that is the system's own, the one of Safari, in a view that a script of JavaScript for Automation makes and to which it gives the system's events for keys and the pointer. Unlike Playwright's own WebKit the view needs nobody to be logged in at the Mac's screen. Two things of the view are stand-ins: a timer asks for its frames, since such a Mac has no display that would, and Tab goes to every control, which in Safari is a setting. Elsewhere WebKit is Playwright's. An engine that is not installed is said to be not run, with what installs it.

## Costs

All figures are of one machine, a 3.2 GHz Intel Xeon W-3245 under macOS 26.6: Homebrew clang 23.1.7 for `wasm32`, the board's modules at `-Os` and the probe's at `-O2`, `wasm-ld`, Node 26.13; OCaml 5.5.2 with `wasm_of_ocaml` 6.5.0 and Binaryen 133. The first three rows are of the board's module as the tree builds it (`make page-module`, `web/test/measure_module.mjs`). The compiler's rows are of its module as the tree builds it (records:measurements/2026-12-30-compiler-in-a-page.md@cfccc1f). The others are of a probe. What is not yet in the records repository is tracker `page_probe_figures_unrecorded`.

| What | Figure |
|---|---|
| The board's module: the runtime, the verdict, `smlm`'s words, the drivers of pins, PWM outputs, analog inputs, color LEDs, timed pulses and the I2C bus, the parts on those, the Pico's contacts | 212 KB; 92 KB by gzip, 79 KB by Brotli. The Interstate 75 W's: 199 KB; 88 KB by gzip, 76 KB by Brotli. The micro:bit V2's: 199 KB; 87 KB by gzip, 75 KB by Brotli |
| Its memory, all of it there from the start: a stack, the constants, the arena, room for an image, for its verdict, for the words, for the bench, for a strip's colors, and for two screens with the dots of one | 704 KiB. The Interstate 75 W's, whose arena is larger and whose panel has two frames: 960 KiB. The micro:bit V2's: 512 KiB |
| `flames` in headless Chromium, over five seconds: a frame of the page, and the page's own work in one, without what the browser's painting takes elsewhere | 16.7 ms, the longest 16.8 ms, with thirty pictures a second; 0.5 to 0.7 ms |
| Making the module, then judging, loading and starting `blink`, the median of 21 processes on a busy machine | 2.8 ms, then 4.5 ms |
| `richards`, 200 rounds: the module under Node against `smlm` | 2.16 s against 1.81 s, 1.20 times |
| `fannkuch`, 1,000 rounds | 3.89 s against 2.42 s, 1.61 times |
| The same in runs of 100,000 units of fuel, about a quarter of a millisecond each | No difference that the probe could see |
| The three dispatch strategies in the module, `richards` and `fannkuch` | `switch` 2.16 s and 3.89 s; computed goto 2.31 s and 4.23 s; tail calls 4.05 s and 6.79 s |
| The compiler's module | 2.14 MB; 584 KB by gzip, 469 KB by Brotli; ready in 30 to 46 ms under Node |
| `blink`, `thermometer` and `screen`, built in the module, the first build of each | 54 to 81 ms, 58 to 72 ms, 371 to 405 ms |
| The same by `smlmc` in its release build, with the arithmetic of 31 bits and before it | 72 ms, 73 ms, 277 ms; before it 72 ms, 73 ms, 276 ms |
| The longest programs that the compiler builds in a new worker of Chromium 159, Firefox 159 and the WebKit of Safari 26.6, in this order (records:measurements/2026-12-31-stack-in-three-browsers.md@4eb0c66) | A list: 2,718, 6,375 and 1,468 elements. Functions with a test each that end in the next: 2,500, 4,062 and 1,375. One `^` after another: 585, 984 and 273. Values at the top level: 21,000, 21,500 and 5,937. For more the answer is that the program is too deep; or, for a chain of functions and for `^` in Firefox, `smlmc`'s own limit of 4,096 instances and of 1,000 levels. A sequence of 2,000 calls builds in Chromium and WebKit, and one of 6,000 does not (records:measurements/2026-12-31-long-sequences-in-two-browsers.md@e9b7fc3). `smlmc` builds a list of 300,000 |

**The dispatch** of the board's module is `switch`, the fastest of the three there by the figures above.

**The module is built for its size.** A visitor waits for its bytes and seldom for its speed. `-Os` takes a seventh off what `-O2` makes by gzip; a program in it is as fast (`richards`) or a twentieth slower (`fannkuch`). `-Oz` takes 2 KB more off and makes both programs slower by two fifths or more.

**The budget** is of what a visitor loads, by gzip, since the visitor's wait is for that and not for what a host keeps. A board that was not chosen is not loaded, so it is not counted with the others: what a further board costs falls on whoever chooses it, and a new board takes nothing from the room of the first.

| What a visitor loads | At most | Now |
|---|---|---|
| The first screen, running its first example: the page with its editor, the first board's module, the first image | 300 KB | 218 KB |
| All that a visitor of the first board can load: the compiler's module, that board's other examples and the notices too | 1 MB | 910 KB |
| What the choice of another board adds, for each: its module and its examples' images | 110 KB | 90 KB, the Interstate 75 W; 109 KB, the micro:bit V2, a fifth of it the image of its game |

A page of the guide is a visit of its own: with the styles, the letters and its pictures it takes at most 100 KB. It adds nothing to what the landing page loads.

The site without the guide is 1,109 KB, all of which only a visitor of every board loads. Which files are another board's follows from the list of boards that the site is built from. `make check-web` holds each bound, and that the files of a board are not asked for before a program for it is chosen.

**A common path.** One Run is one build, one verdict, one load. One frame is one message. A press is one message and one store in the bench.

**Upkeep.** A new kind of part is a model, a row of `spec/page` and a drawing. A new board is its list of contacts, which it has already, a row of `spec/page`, a module and a picture. The page's packages are few and pinned, and are raised by hand with their hashes. Each release builds the site from the release's own sources, so the page never runs a compiler that the download does not have.

**The page's packages**, all for `web/` alone:

| Package | For | License | Ships to a visitor |
|---|---|---|---|
| TypeScript, the last release that is itself JavaScript, so that one archive serves every host | The check of the page's types, and its JavaScript, a file for each module | Apache-2.0 | No |
| Archivo, Big Shoulders and M PLUS 1 Code, cut to the letters of an English page | The look (`web/fonts/ORIGIN.md`) | OFL-1.1 | Yes, each with its license |
| Playwright | The page in browser engines, in a test | Apache-2.0 | No |
| `wasm_of_ocaml`, the `js_of_ocaml` library, Binaryen | The compiler's module | GPL-2.0-or-later for the tool; LGPL-2.1-or-later with a linking exception for the library and runtime that are linked in; Apache-2.0 | The linked library and runtime, with zstd's decoder (BSD-3-Clause, of its two) and BLAKE2 (Apache-2.0, of its three) in the runtime; `notices.txt` has the terms of each |
| LLVM's `wasm-ld` and compiler-rt builtins for `wasm32` | The board's module | Apache-2.0 with the LLVM exception | The builtins, as in every firmware |

**The editor** is the browser's own field for a text of many lines, whose letters are clear, over the same text drawn: its words, the line of a mistake, the signs that do not show. A phone's keyboard, undo, a screen reader and the Tab key work in it as in any page. Both layers have one font and break no line, so each letter lies on its own; a long line goes on to the side. One case is left: behind a character that turns the direction of the text the field obeys it and the drawing does not, so the caret may stand at another letter than it seems, and the page says so. A program of a page is a few dozen lines, and an editor's folding, search and many carets have no use there.

**Why no more.** The owner's leave covers a framework for the page's elements and one for its styles, Tailwind among them, and the design takes neither: the page is one editor, one picture and a few controls, its picture is drawn by hand, and what a style framework offers ready-made is the look that the owner does not want. Node's own test runner runs the differentials.

## Alternatives considered

- **An emulator of the chip**, running the real firmware. It would be the same below the pin as well. It is a second machine to keep, several megabytes, one for each chip family, and it shows a visitor nothing more: the program sees the board through the table either way. Rejected.
- **Devices written in TypeScript**, with the engine calling out for each operation. Then the page would hold facts about devices, the drivers above the pin would not run, and nothing could be tested without a browser. Rejected: the parts are C beside the port.
- **CodeMirror 6 for the editor.** It is a good editor, and more than a text of forty lines asks for. Its styles come as a style element that its code writes into the page (`style-mod` 4.1.2, `src/style-mod.js`:92-101), which the page's content policy refuses; the ways around are a shadow root of its own or a gap in the policy. It is at least eight packages to pin and raise by hand, and esbuild for each host to make a file of them, against two hundred lines of ours. Its view and its state alone are about 150 KB by gzip as they are published, before a tool makes them smaller, where all of the page's own code is 26 KB. Rejected.
- **A bench that the visitor wires.** A wire to the wrong contact teaches something, and costs an editor of wires, a second file to share and a way to be wrong before the first program runs. The bench follows the program; wiring by hand can be added over the same messages.
- **A ready-made generator for the guide's pages**, of the kind that makes the books of other languages. It brings a menu and a search on the first day. It is another tool to fetch and to follow, its own scripts and styles are written into its pages, which the content policy refuses, and the board, the colored programs and the tables from C would be added to it from outside. Rejected.
- **A library that reads Markdown**, such as `marked`. It reads every form of Markdown where our pages use few, takes markup as it stands, and makes HTML of a mistake where the build should refuse it. The reader of our own is about two hundred lines. Rejected.
- **The guide at the repository alone.** It costs nothing. Each click leads off the site to a page whose title is a file's name, no board can run there, and a search engine gets no title or description of ours. Rejected.
- **The compiler on a server.** It costs the owner money and care, has to be defended, and ends the page's use without a network. Rejected while the compiler can run in the page.
- **Examples only, with ready-built images and no compiler.** It is what the page does before the compiler's module has come and where a browser cannot run it. As the whole page it would not let a visitor change a program, which is the point.
- **OCaml's own bytecode runtime, built for WebAssembly with 64-bit words**, to run the compiler's unchanged bytecode. Nothing would change in the compiler. It needs a memory with addresses of 64 bits, which Safari has only since 27.3 of 14 December 2026 [X5], so the iPhones and Macs of most visitors would be told to update. It also needs a build of OCaml's runtime that nobody else keeps, and five to six times the time for a build before WebAssembly's own cost (natively `screen` takes 1.6 s as bytecode). Set aside.
- **Numbers mended where a test found them wrong, and no arithmetic that checks.** It would be the same edits with nothing to say which are missing: a wrong image, on some program, in the page alone. Rejected.
- **The arithmetic that checks in a test's build alone.** `smlmc` would then build programs that the page refuses, and a defect would show only where nobody can look into it. The check costs nothing that a measurement shows, so it ships.
- **`js_of_ocaml` in place of `wasm_of_ocaml`.** It builds the compiler whole as well, to 1.67 MB, 391 KB by Brotli, with an `int` of 32 bits. No gain.
- **The engine on the page's own thread.** A program that never waits would stop the page. Rejected.
- **One worker for both modules.** A build that must be ended would take the running board with it, and the board could not start before the compiler had come.
- **Tail calls or computed goto in the board's module.** Measured slower than `switch` there ("Costs").
- **Real time kept while hidden.** A hidden page's timers come late by amounts that no browser promises, so a program would see long gaps that no board has. Pausing is a plain difference that can be said.

## Risks and open questions

**A device whose library is not known.** The rule by the project file's libraries leaves a program with a buzzer and a second PWM output, or with a thermometer and a distance sensor, without those parts, and draws the library's part on a device that the program drives itself. A better rule needs the build to keep the name of a device's type (tracker `page_library_of_a_device`).

**What a browser must have.** The board's module needs WebAssembly alone. The compiler's module as `wasm_of_ocaml` builds it needs garbage collection, tail calls and exception handling in WebAssembly: Chrome 119, Firefox 122 and Safari 18.2 by the tool's statement [X1]; Chrome's own page gives 119 for garbage collection [X2], Firefox's notes give it in 120 and tail calls in 121 [X3], and Safari's notes give both in 18.2 [X4]. Exception handling was not read at a browser's own document (unverified). A browser below these runs the examples and is told what it lacks ("Failure handling").

**The depth of the module's stack** is the browser's to choose, and "Costs" has what three engines give. The least of them, WebKit's, is about that of a worker of Node with a stack of 0.5 MB, in which `make check-web` builds the examples, the measured programs and the shipped libraries. A worker that has built other programs already may take a deeper one, since an engine compiles the functions that are used much a second time; after a program that was too deep the new worker begins at the lower figure again. An image is the same from either. What a phone's browser gives is not measured (tracker `page_stack_walks`).

**Use without a network.** After a first visit the page works without one, from the browser's cache of the site's files, replaced whole by a new version. That is one more script, of a kind known for serving a stale page; it is the last item of the plan and can be left out.

**Where it is published:** at the repository's own static pages (section 20), under the domain `sml-m.org`. The address below the owner's name at GitHub leads on to it.

**Later.** Loading a real board from the page (tracker `loading_from_a_browser`) needs this section's compiler module and nothing else of it.
