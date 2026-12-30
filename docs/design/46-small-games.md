# 46 Small games: a frame of things, and chance

## Decisions every reader needs

- **There is no library `game`.** A small game is a loop that the person writes over `Screen`, `Button`, `Tone` and `Random`, and its state is an ordinary value that each turn hands to the next. What a game needed and the libraries lacked was general, and each part lives where a program without a game finds it.
- **A library that is named for a use holds only what that use alone needs.** The name `game` stays free for such a thing, an engine for example, and nothing general goes into it ("Where each part lives").
- **`Screen.frame (screen, things)` is the one call that animates.** The glass then shows these things and no others, and the call waits for the rest of a thirtieth of a second. The program says what is there, never what to erase.
- **A thing is a picture and its place**, `(x, y, picture)`, in the order of `Screen.show`. A later thing lies over an earlier one, and the black dots of a thing are clear. Only a frame lays pictures over one another: a picture stays what section 44 has, with one source for each dot.
- **Only what changed is drawn.** The library compares the things with those of the last frame and draws anew the rectangles where one came, went, moved or changed. What stands still costs a comparison and no byte.
- **The last frame lives in the screen's mark** (section 44, "The mark"), which says what the library knows of the glass. There is no value to make beside the screen. Every function that sends leaves the mark saying what it knows, so `print`, `show` and `frame` are mixed on one screen with no rule for the person to keep.
- **`Screen.overlap (a, b)`** says whether the rectangles of two things share a dot.
- **`Random.below n` is by chance one of `n` numbers, from 0 on.** It is a function of the Basis: no line of the project file, no device and no value to carry. Each firmware asks its chip once, as it starts, and hands the engine that start; on a host the start is the operating system's, it stands in the trace, and a replay draws the same numbers. It is not for secrets.
- **Nothing is native for a frame.** By a model of an RP2040, the mean frame of each game that was counted takes less than a fifth of its thirtieth of a second with the kit's screen, wire included. Chance is one instruction.
- **A picture that moves as a whole is no part of this.** On a small color screen the wire alone forbids it.

The owner accepted on 29 December 2026 thirty frames a second with no number to state, LED matrices as screens, the work beside 0.1, and `frame` as a function of `Screen` over the value of `Screen.create`. Two things wait for the owner: the name `Screen.overlap`, and `Random.below` with where chance comes from (tracker `overlap_and_chance_names`). The word that makes a color screen is asked apart (tracker `color_screen_names`).

## Context and requirements

The owner asked on 29 December 2026: "Maybe we should also add libraries/primitives/support for small games on mcus". The games that judge the design are Snake, Pong, Breakout, a runner that jumps, and Tetris. The screens are a kit's SSD1306 of 128 by 64 dots on I2C, the 5 by 5 LEDs of a micro:bit, a panel of 64 by 32 color LEDs, and the T-Deck's 320 by 240 color screen.

**What others give** (read, not run; sources in Appendix C):

| System | What makes the first game short | What it costs or leaves |
|---|---|---|
| MakeCode Arcade [D5] | A sprite is made, `controller.moveSprite` moves it, `onOverlap` calls a handler. Its first tutorial is a whole game in fewer than ten statements beside its pictures | The loop is hidden, state lies in objects and in globals that handlers change |
| PICO-8 [D6] | `_update` and `_draw`, 30 times a second; `btn` for held and `btnp` for just pressed, which also repeats; black is clear in a sprite | The whole screen is drawn anew each frame: clear, then draw |
| Arduboy2 [D7] | `nextFrame`, `pollButtons`, `justPressed`, `collide` over a frame of 1,024 bytes | All of it is sent at each frame. The seed is best taken after a wait of no fixed length, such as for a press |
| CircuitPython `stage` [D8] | Layers of tiles and sprites; `tick` waits for the frame | The program says with `render_sprites` which sprites to draw anew; tiles are 16 by 16 dots |
| MicroPython `framebuf` [D9] | `blit` with a clear color | No clock, no buttons, no overlap: each program writes them |
| Playdate [D10] | `update` 30 times a second; `buttonJustPressed`; changed rectangles are found by the system | A scene of objects that stay |
| Racket's `universe` [D11] | A state, a function to the next state at each tick, and a function from a state to a picture | A framework: it calls the program |

What most of them share is a clock, pictures at places, held and just-pressed buttons, and chance. The last row has the shape that this language makes natural. Ours is that shape with the loop left in the program.

**What people get stuck on**, from the same manuals and from forums [D12]: a screen sent whole over I2C is slow; a `delay` in the loop loses presses; a press that is held counts at each frame; what is drawn is wiped by a clear in the wrong place, or leaves a trail where none was made; chance is the same at each start.

**What the libraries do without this section.** On the kit's screen a Snake on squares of 8 dots can be written with `Screen.show`. A ball that goes down one dot at a time cannot: `show` refuses it with `RowsOfEight`, and the program must build the strip of rows around the ball, find what else lies in it, and wipe where the ball was. And no program can get a number that its chip did not foresee: `examples/candle` and `examples/flames` carry a row of their own that starts alike each time. Those are the two gaps. The rest is there:

| Need | What serves it |
|---|---|
| A button that is held | `Button.down` |
| A press that counts once | `Button.down button andalso not held`, where `held` is what the last frame found, handed on with the rest of the state. Looks are a thirtieth of a second apart, longer than contacts bounce, and each press that a look finds counts once. One that begins and ends between two looks is missed. `Button.step` needs two looks and would lose quick presses at this rate |
| A score, "game over" | `Screen.text`, as a thing; or `Screen.print` between two games ("Print, show and frame on one screen") |
| A beep | `Tone.set (speaker, if hit then 880 else 0)` before the frame: the pitch lasts until the next turn sets it. While `frame` waits for a screen that does not answer, it goes on |
| A melody beside the game | A process of its own with `Tone.melody`, as the guide has it |
| The game's state | The arguments of the loop |

### Where each part lives

A library `game` with a function for each of these needs was considered ("Alternatives considered"). The owner, on seeing its four functions explained: "none of it seems to be game specific". So each lives where a program that is no game looks for it:

| What a game needs | Where it lives | Who else uses it |
|---|---|---|
| A value for the last frame, made in a line of its own | Nowhere: the value of `Screen.create` carries it | |
| Things shown, and a thirtieth of a second kept | `Screen.frame` | A clock with a hand, a gauge, a face that blinks, a menu with a bar that moves |
| Whether two things share a dot | `Screen.overlap` | A pointer over a button of a menu |
| A number by chance | `Random.below`, in the Basis | A die, a candle that flickers, a wait of uneven length before a retry |

**The rule**, in the owner's words: "If we do make a game lib, it should be for things that are only game specific like a game engine". So a library that is named for a use holds only what that use alone needs; what a second kind of program would call belongs to the library of the part or the behavior that it is about, or to the Basis (section 37, "The layers"). Nothing is put into `game` to keep a first game's list of libraries short.

What would be a game's alone, should such a library be wanted: things that stay from frame to frame and are moved by the library at speeds of their own; what happens when two of them meet, said once and not asked in each turn; a map of tiles with a view that follows; and a loop that the library owns. The first three are what "Stages" keeps out of `screen`. None is designed here.

## Overview

### The first game

```toml
libraries = ["button", "screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
left = { at = "GP14", pull = "up" }
right = { at = "GP15", pull = "up" }
```

```sml
(* Keep the ball in the air.  Two buttons move the bat. *)
val white = Color.rgb (255, 255, 255)
val round = Screen.picture ["0110", "1111", "1111", "0110"]
val flat = Screen.box (24, 3, white)

fun play (screen, left, right, place, (x, y), (dx, dy), score) =
  let
    val place = if Button.down left then Int.max (place - 3, 0) else place
    val place = if Button.down right then Int.min (place + 3, 104) else place
    val ball = (x, y, round)
    val bat = (place, 60, flat)
    val hit = dy > 0 andalso Screen.overlap (ball, bat)
    val score = if hit then score + 1 else score
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if hit then ~1 else dy
  in
    Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);
    if y < 64 then play (screen, left, right, place, (x + dx, y + dy), (dx, dy), score)
    else play (screen, left, right, place, (2 * Random.below 63, 0), (dx, 1), 0)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  play (Screen.create oled, left, right, 52, (60, 0), (2, 1), 0)
```

Nothing in it wipes, waits, or answers something that is thrown away, and nothing is made that the program does not use: the screen is the one value that the loop carries beside its buttons. The program builds with the compiler of this tree over stand-ins for the three functions that are not built.

### The functions

| Function | What it promises |
|---|---|
| `Screen.frame : screen * thing list -> unit` | The glass shows these things, one over the other in their order, and black where there is none. Then the rest of the frame's time passes, for this process alone. A message meanwhile stays in the mailbox |
| `Screen.overlap : thing * thing -> bool` | Whether the rectangles of the two share a dot. A thing with no width or no height shares none |
| `Random.below : int -> int` | By chance one of so many numbers, from 0 on, each as likely as any other. A count below 1 is a fault |

`type thing = int * int * picture`, a type of `Screen`. A place is any place: a thing may be partly or wholly off the glass.

**Time.** A frame that follows another on its screen ends a thirtieth of a second after the end before it, or once it is drawn where that is later. Any other frame, the first of a screen among them, ends once it is drawn. So there are at most thirty frames a second, but for what the reading of the clock is behind (section 12), and somewhat fewer, since a wait ends a little late. A late program runs slower and never jumps, since its state moves by frames; nothing is caught up, and a late frame is followed by a whole interval. The program looks at its buttons right after a frame's end, and what it makes of them is on the glass as soon as it is drawn. A slower thing counts frames: a snake that goes on at each fourth frame still sees each press. The rate is one number of the library until a program asks for another.

**Two screens.** Each screen has its own mark, and so its own last frame and its own time. Their waits run at the same time, so one loop with a frame on each in a turn keeps the rate as long as both are drawn within it. A screen that does not answer stops both; two that must go on apart are two processes.

### Print, show and frame on one screen

The mark of section 44 has three readings, and a frame does what the reading asks:

| The mark says | Who left it so | What a frame does |
|---|---|---|
| Nothing is known of the glass | `Screen.create`; any error of the bus or the chip | Starts the screen, which leaves the glass black, and sends its things |
| The screen is lit, and what it shows is not known as things | A `show` or a `print` that ended well on a started screen | Sends the whole glass once, with no start |
| The glass shows these things | A frame, with the time of its end; a `start` or a `clear` that ended well, with no things, since the glass is then black | Sends what changed |

So a program mixes the three as it reads. A game says `Screen.print (screen, "Game over")`, waits for a press and goes on with frames: the print lowers the mark, and the next frame sends the glass whole, some 36 ms on the kit's screen and 0.2 to 0.6 s on the T-Deck's, and ends once it is drawn. A `show` between two frames costs the same whole glass at the next frame, so what belongs to a moving picture is a thing of its frame, and a `show` there is for a program that has stopped animating. The frame that follows is right in either case: no order of calls leaves a dot that is not the last call's.

What a frame keeps is the list that it was handed and the time of its end, and both are dropped by the next call that lowers the mark. A program that never calls `frame` has the mark alone, and no code of comparing or of laying over (section 37, "Unused code is never emitted"); "Costs" has the figures.

**The things are kept until the next frame**, so they are values of the process's heap. A list that points into a region is refused at the call by the build, as every value is that a function keeps (section 5).

**This is section 37's one stated exception.** A library's function decides over a state that the program keeps. The mark is not a state of the program's play: it is what is known of the glass, and it belongs to the value that stands for the glass, as the devices do. Handing it on would put a value into each turn that a person only carries. What is compared stays a pure function within, from two lists to the rectangles to draw, which a test runs with no device.

**Failure.** `frame` is a plain function in the sense of section 45. Where the screen does not answer, it says one line, tries again each second, and each try begins with the start, as `Screen.print`'s does. The program stands still meanwhile. A failure is found by the next frame that sends something, and only where the chip can tell it: a one-color chip that lost its power says so, and a color chip says nothing (section 44).

### What changed

The library walks the kept list and the new one together, in order. Two things are the same where their places are equal and their pictures were made alike: it may take two for different that show the same dots, and never two for the same that differ. Where the lists differ, a look one place further in each tells a thing that came or went from one that changed. Two rectangles that touch are drawn as one, so a thing that moves a little is one window; each is widened to the rows that the screen takes, eight on a one-color chip, and what is sent for it is all the things there, laid over one another.

**Why that is right whatever the lists are**, as long as the glass held the kept things. The pairs that were found to be the same stand in both lists in one order. A dot outside every rectangle that is drawn anew lies in no other thing, old or new. So the same things cover it in the same order, and its color is what it was. Pairing badly costs bytes and never a wrong dot. So the walk may be as simple as it is: a snake that gains a head and loses its tail draws two squares, and a wall that loses a brick draws one.

A dot is given no color but its old one or its new one, so nothing flickers. A thing that moves far, or two things of one frame, can be seen to change one after the other within that frame.

**Black is clear** because each other rule costs a word. A clear color of its own is a fourth value in `Screen.picture`; an outline that covers is a second picture. A thing that must hide what lies under it is drawn in a color that is not quite black; a one-color glass shows that as dark. PICO-8 has the same default [D6].

### Chance

`Random.below 6` is one of 0 to 5. It takes no device and no value, and a program that calls it has nothing to set up: the fault that people get stuck on, chance that is alike at each start, cannot be written.

**The chip is asked once.** As a firmware starts, its port reads its chip's source and hands the engine that start where the engine is made, beside the clock's rate. From then on the engine's row is arithmetic over its own two words: no clock is read and no chip is asked again. The method and its constants are facts of `spec/isa`, beside the one instruction that draws; `Random.below` is Basis code over it, which throws a draw away where keeping it would favor some numbers.

| Chip, and its boards | What its maker's document offers | Read from |
|---|---|---|
| RP2040: Pico, KB2040, Feather DVI | One bit of the ring oscillator at each read of `ROSC.RANDOMBIT`, while the system clock runs from the crystal or the PLLs. "This does not meet the requirements of randomness for security systems". The maker's kit stirs such bits into a generator that it steps from then on | [H16] 2.17.5 and the register's table; [H18] `src/rp2_common/pico_rand/rand.c` |
| RP2350 | A block that gives 192 bits at a request. How long a request takes is not fixed, and is at times over a hundred times the mean | [H71] 12.12.1, 12.12.4 |
| nRF52833: micro:bit. nRF52840: the dongle, Bangle.js 2 | A generator from thermal noise, a byte at a time, "suitable for cryptographic purposes"; on the nRF52833 a byte typically takes 30 microseconds, or 120 with the correction of bias, after 128 for the start, and the time is "unpredictable" | [H87] 6.19; [H88] 6.21 |
| nRF54L15 | A generator in the unit CRACEN, listed as a "NIST SP 800-90B random number generator" | [H26] 7, the list of security features, and 7.8.1 |
| ESP32-S3: T-Deck | 32 bits at each read of `RNG_DATA_REG`, true while an analog converter or the clock `RC_FAST_CLK` is on, and else "pseudo-random numbers will be returned" | [H60] 25.3, 25.4 |
| Alif Ensemble | A generator in the secure part of the chip, which the application's processor asks by a service | [H44] 3.6.3.3 |
| A board under Zephyr | The entropy device of the board, by `entropy_get_entropy`, where the board has one | [H37] `include/zephyr/drivers/entropy.h` |
| QEMU `mps3-an547` | None | |

The RP2350 and the two nRF52 chips name a time that is not fixed, and the RP2040 gives a bit at a read. That is why the chip is asked at the start, where a wait costs nobody a frame, and never in a call. How a port reads its source, and which clocks it turns on for it, is its target's own section's to state when it is built.

**A port without a source hands a stated start**, and chance there begins alike each time. The board's page says so. QEMU is such a port, and the Alif boards are until their port asks the service.

**The POSIX host, and a replayed run.** In real time `smlm` takes the start from the operating system's source, once, and the start stands in the trace's `init` record beside the clock's rate. Under a schedule the engine is made with the schedule's start and no source is asked. So a recorded run replays with the same numbers on every host, a test states its start as it states its clock, and two runs in real time differ, as two starts of a board do. The evaluator is handed a start in the same way, and draws what the compiled program draws.

**One row serves an engine**, as one clock does. Processes draw from it in the order in which they run, which is the same under one schedule. So a program in which two processes draw gets numbers that depend on their turns, as its clock readings do.

**It is not for secrets.** The numbers can be foretold by whoever knows the method and has seen a few of them, and one app's draws move the row for the others. No key, no code that somebody must not guess, and nothing that must be fair between two apps is made with them. The guide says so where it shows the function, and what a radio needs for its pairing is its stack's own (section 31).

### The five games

| Game | How it is made | What it needs beyond the above |
|---|---|---|
| Pong, Breakout | Things; the wall is a list from which a brick is filtered | Nothing |
| Snake | A list of places; a head is added and a tail dropped; the food's place by chance | Nothing |
| A runner that jumps | The man stands at one column; what comes at him moves; the ground is a box | Nothing on a still ground. A landscape that scrolls is out on both chips ("Costs") |
| Tetris | The fallen rows are one picture, made anew when a piece lands; the piece is a thing | Nothing; the making of the rows was not counted |

### The other screens

- **The T-Deck.** The line that makes the screen is the only one that differs, beside sizes and the light behind the glass. Its keyboard tells a key that was typed and not one that is held, so a game there steers with the trackball: each step of the ball changes a level, which a look at each frame finds. A ball that is rolled fast makes more steps than looks, and some are lost.
- **The micro:bit's LEDs and a panel are screens**: `Screen.grid`, over the service of `Grid.scan`, and `Screen.panel`, over a `ColorLed.strip` and its width. `Screen.show` and `Screen.frame` then work on them, and `Screen.print` on the panel; a text on 25 LEDs stays `Grid.scroll`'s. A separate way to fill each would cost a game a second set of functions, or a second type of thing. What an `Ok` says there is less than on a chip that is asked: the picture was taken by the process that scans or by the strip. Section 44 states that before either is built, and what a scan that is started again shows. A function that no program names is in no image. `Screen.grid` alone keeps its 25 bits, since `Grid` takes whole pictures.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| After a `frame`, each dot of the glass is that of its things, where the holder's duty of section 44 is kept and the chip kept its power since the last call that sent | The mark says that the glass shows the kept things only where the last call that sent was a frame, a `start` or a `clear`; otherwise the frame sends the glass whole; then "What changed" | A `show` or a `print` that leaves the mark at things; a thing taken for the same that is not; a rectangle that is not widened to the screen's rows | The stand-in chips' memory against a model that asks `Screen.dot` of each thing in turn, after each of many frames of things that come, go, move and overlap by chance, with a `show`, a `print` and a `clear` among them |
| A frame whose things are all found the same sends nothing | A pair that is the same draws nothing | A picture that is compared by where it lies in memory | Counting: a frame of the same things made anew sends no byte |
| No frame is shorter than its interval by more than the clock's reading is behind, and none catches up | The next end is stated from the last | An end that is added to the last end | A run with a slow turn in its midst, over the runner's clock |
| A program that calls no `frame` pays the mark and nothing else | Comparing and laying over are reached through `Screen.frame` alone | A case for things in each function that draws; a list kept by `print` | The images and heaps of section 44's examples, before and after |
| A run with the same start and the same schedule draws the same numbers | The row is arithmetic over the start, and the start is an input of the engine | A source read in a call; a row stirred by the clock | The replay of a recorded run on each host |
| The evaluator and the engine draw alike | One spec states the method and makes the vectors for both | A constant written in one of the two | The vectors, and the differential suite over a program that draws |

## Interfaces

Three things of the base change, each named here and stated where its facts live: one instruction that draws, with the method of the row, in `spec/isa`; one field of the trace's `init` record, the start, in `spec/trace`; and the start among what a host hands the engine where it makes it (`include/smlmicro.h`). No kind is added and no board's table changes. `screen` gains the two functions and the type of a thing, and its mark the reading of section 44.

## Failure handling

- **The screen**: "Failure" above. Starting again after an error, which section 44 asks of the holder, is the library's in a frame; that nothing else writes to the screen's device stays the program's.
- **A list that grows without end**, as a snake can, meets the process's heap limit and is that process's fault.
- **A width or a place past an `int`** faults as any sum does; a program keeps its things near the glass.
- **Too much for one frame** is no failure: the program runs slower.
- **A count below 1** is a fault of `Random.below`, at the caller's line.
- **A chip whose source fails at the start**, or has none, gives the port's stated start, and the firmware starts as it would: chance that begins alike is no reason to keep a board dark.

## Security

A frame is a program's own code in `screen`, with no device, no kind, no instruction and no rule of its own. No byte from outside is read. The work of a frame is all paid from the fuel, the heap and the stack of the process that calls. It grows with the things, with the rectangles that changed, and with the parts of pictures met on the way. A text or a count that comes from outside is cut to a length before it becomes a thing, as section 44 asks.

Chance adds one instruction, which reads and writes two words of the engine and nothing of any app, takes no operand that an image chooses beyond the slot of its result, and has one price. What an app can do to another through it is stated under "It is not for secrets": see that others drew, know what comes next, and move the row. It can make no other app spend memory or fuel. The start reaches the trace, as every input of a run does, so a trace of a real-time run holds it; nothing is made secret by the start, so nothing is lost with it.

## What is native

**For a frame, nothing.** The dearest leg is the walk over things and pieces of pictures, and the dearest game that was counted leaves four fifths of its time. A sprite unit, a kernel that draws, or a frame in a driver would each be C in every port for a time that no program lacks. What would reopen it is a measured game of the kind above that misses its thirtieth of a second on a board of section 44's table.

**The wait needs nothing new.** `Process.sleep` takes a length, and no function gives the length between two instants, but an instant can be compared with another: so `frame` sleeps long while there is time and in thousandths at the end, a few wakes in a frame.

**For chance, one instruction and two words of the engine.** The language has no cell that outlives a call but one that a value holds (section 4), so a function that takes no value cannot keep a row in the program; and a row that a program holds is what the person would have to make and carry. "Alternatives considered" has what each other home costs.

## Verification

Frames over the stand-in chips that section 44 has, chance over an engine that is handed its start, each in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Things over one another | Every dot of the stand-in's memory is the model's, for things of every kind of picture over one another, a dark color over a white one, black ones, things across each edge, on both chips | A black dot that covers; an order that is turned round |
| Frames | The first invariant, over lists by chance with a fixed start | A walk that takes a thing after a gone one for the same; a rectangle of the new place alone |
| Mixing | After a `print`, a `show` and a `clear` between frames, in every order of two, the next frame leaves its things alone on the glass; after a `start` or a `clear` it sends its things and no whole glass | A `show` that leaves the mark at things; a `start` that leaves it at lit |
| Cost | The steps, bytes and exchanges of each row of "Costs" | A text that is drawn anew at each frame |
| Time | Thirty intervals take no less than a second and no more than a tenth over it, on the runner's clock; a late frame is followed by a whole interval; a frame behind a `print` ends once it is drawn | A next end counted from the last one; a time that a `print` did not drop |
| Beginning and failure | A first frame over a lit screen full of another picture, with things and with none, leaves the things alone; so does a wire that is cut in a frame and put back, and a loss of power that the chip tells | A first frame that trusts what it finds; the things that are kept over an error |
| Images and heaps | A program with no frame grows by at most 200 bytes of image and keeps no object that it did not keep; a one-color program with frames carries no drawing for a color chip; a list of things in a region is refused by the build | A case that names both chips; a `print` that keeps its text |
| Even chance | From a stated start, 60,000 draws below 6, below 63 and below 1,000 give each number its share within a stated margin, and a count of 1 gives 0 | A draw cut to 15 bits; a remainder taken without throwing a draw away |
| The same row everywhere | The spec's vectors in the evaluator and in the engine; a program that draws, in the differential suite; two engines made with one start draw alike, and with two starts apart | One constant changed in one of the two; a start that the engine ignores |
| Replay | A program that logs ten draws, recorded in real time on each host, replays with the same ten on every other; two real-time runs differ | An `init` record without the start |
| Faults | `Random.below 0` and a negative count fault at the caller's line | A count of 0 that answers 0 |
| On a board | Ten starts of each board with a source log ten first draws that are not all alike; a board without one logs the same, as its page says | A port that hands its stated start though its chip has a source |
| By hand | The first game is played on the kit's screen, on the T-Deck and on the LEDs | None: a person plays |

## Costs

**How the frames are known.** A probe of frames as a library of their own over `screen`, written for this section and not in the tree, over the runners' stand-in chips. Its frames were held against `Screen.dot` on the one-color chip: 60 frames of up to a dozen things by chance, no dot wrong, and a seeded error found. *Counted*: steps, bytes and exchanges, as a mean over 100 frames. *Modeled*: the drawing and the program's own turn without a device, on the model of a Cortex-M0+ at 125 MHz that section 44 uses. *Computed*: the wire at nine clocks a byte, and 0.21 ms for each exchange, section 44's measured figure. No frame was timed on a board. The programs steer the bat by the ball and not by buttons, whose reading is some steps more; the waits are in the steps and not in the modeled times. The figures are means: a frame in which much changes costs more. The mark was not in the probe; reading and setting it is some steps a frame.

On the SSD1306 at 400 kHz:

| One frame of | Steps | Bytes, exchanges | Turn and drawing, modeled | Wire and exchanges, computed | Whole | Share of a thirtieth |
|---|---|---|---|---|---|---|
| Three things that stand still | 305 | 0, 0 | 0.1 ms | 0 | 0.1 ms, without its short wakes | under 1% |
| The first game: a ball, a bat, a score | 5,820 | 51, 5.5 | 2.2 ms | 2.5 ms | 4.8 ms | 14% |
| A snake of 20 that goes on | 3,978 | 36, 6 | 1.7 ms | 2.3 ms | 4.0 ms | 12% |
| A runner: a man who jumps, two things that come, the ground, a score | 6,588 | 58, 7.4 | 2.6 ms | 3.1 ms | 5.8 ms | 17% |
| Breakout with up to 32 bricks | 7,837 | 56, 6 | 3.7 ms | 2.7 ms | 6.4 ms | 19% |
| The whole glass sent each time, three things | 9,916 | 1,068, 36 | 3.6 ms | 32.5 ms | 36 ms | 108%: 27 a second |

The last row is why the library compares: sending all is the simpler library, and it misses the rate with nothing left for the program. It is also what the frame behind a `print` or a `show` costs, once. A new level that is one large thing costs about as much: one frame that is late. Many things that change at once in one place can cost more, since each rectangle is sent for itself. A landscape that scrolls would be that at each frame. At 100 kHz, where a bus cannot go faster, the wire takes four times as long, and Breakout takes about 11 ms.

On the T-Deck's screen a Breakout of 40 bricks with a ball of 8 by 8 and a bat of 48 by 6 dots takes 17,793 steps, 716 bytes and 13.7 exchanges a frame. On the model of the RP2040 that is 8.4 ms of drawing; with 0.1 ms an exchange and under half a millisecond of wire, 10 ms. The T-Deck's own processor is not modeled and no frame was timed there. A whole glass takes 0.2 to 0.6 s (section 44), so a level is built once, in sight, a frame behind a `print` is that long, and a ground that scrolls is out.

LEDs, modeled for the same processor, with each dot asked of three or four things: 109 to 133 steps and 0.04 to 0.05 ms a dot. The 25 of a micro:bit are 3,322 steps and 1.3 ms for the whole picture. The 2,048 of a panel are 223,816 steps and 81 ms before they are set, so a panel is drawn whole only at a frame that finds no things kept, and a game there lives from what changed: a ball and a bat that move are some 20 dots, about 1 ms. A panel on which everything moves, as `examples/flames`, is no work for a frame.

**What a program without a frame pays.**

| What | Figure | How known |
|---|---|---|
| Memory | The mark: one word of the screen's value, or a cell of its own where the compiler does not fold it in (section 6). No list, no time, no buffer | By construction; the cell was not measured |
| Image, the mark | 12 bytes: the kit screen's "Hello!" went from 9,116 to 9,128 | A trial that built images and ran none (tracker `color_screen_print_starts_again`) |
| Image, the drawing of things over one another | Nothing, where it is reached through `frame` alone. The probe had two ways. A case in each function that draws cost every program with a screen 1,650 to 1,710 bytes. Handing the drawing over with the things cost them 130 to 190, and the first game 3,800 more, since it then carried the drawing for a color chip | Counted in the probe. The section asks for at most 200 bytes and no color drawing in a one-color program; plan row L4.1 shows a way, which `frame` inside `screen` makes easier than a library beside it had it, or brings the question back with its figures |

**What a program with frames pays.** The kept list stays live beside the new one, some tens of bytes a thing. The first game, the snake of 20 and the runner run in a heap of 2,048 bytes, and Breakout with 32 bricks in 3,072. There is no copy of the glass and no buffer. In the probe the first game was 12,332 bytes of image and a whole Snake 14,352, each with a row of chance of its own.

**Chance**, none of it built or measured. A firmware: the instruction's code, the two words of the row in the engine's own memory, and its port's read at the start, at most some hundreds of microseconds where a chip makes bytes one at a time (the table of "Chance"). A program that draws: the call, and for each draw the instruction at its price and a few steps that fit it to the count. A program that does not draw: nothing in its image and nothing in its memory.

## Stages

- **First**: the mark, `Screen.frame` and `Screen.overlap` on the one-color screen; `Random.below`; the page `docs/language/games.md` and two examples.
- **Second**: the T-Deck. **Third**: the LEDs as screens.
- **When a program asks**: another rate; a frame that also answers messages; a picture of things over one another that `show` takes at a place; a map of tiles; a picture turned or mirrored; a best score that is kept (section 42); a row that a program starts from a number of its own, for a pattern that must be the same on every board.
- **Never in `screen`**: things that move by themselves, handlers of a collision, physics, a camera, a frame for a color screen. The first four are a game's alone ("Where each part lives").

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| A library for games | None | *`game` with `create`, `frame`, `touch` and `random`*: a line that makes a value, and four functions of which none is a game's alone |
| Where the last frame lives | In the screen's mark | *A value of its own, made from the screen*: a line and an argument that a person only carries. *A screen that `frame` gives back*: an answer that each turn must take up, and a loop that forgets it draws over a glass that it no longer knows. *A list that the program hands in again*: the same, with two lists. The mark costs every screen a word and 12 bytes of image, which is the price of this row |
| What `print` remembers | Nothing: it sends its whole page, and starts a color screen only where the mark knows of no start | *The last text, to send only the lines that changed*: a first "Hello!" would carry the comparing and keep its text, for a program that prints once. A value that changes is a `show` of its field, or a frame of one text, which sends that rectangle alone |
| Who has the loop | The program | *A function that is handed a start, a step and a picture of a state*, as `universe` has it: a line shorter, and then devices, sound, a second screen and an end each need a further argument. *Sprites that move by themselves*: state in objects, which the program must ask about its own game |
| How the screen follows | The library compares | *The program names what changed*, as `stage` has it: the trail that is forgotten. *Everything is sent*: 27 frames a second and no time left. *A copy of the glass that is compared byte by byte*: a kilobyte on one chip, impossible on the other, and every byte computed at each frame |
| A picture of things over one another | Not offered; `frame` alone lays over | *`Screen.scene`, a picture that `show` takes*: with `frame` in `screen` nothing needs it, and section 44's pictures keep one source for each dot, with no rule for a scene within a scene or for `colors` of one. It comes back when a program asks ("Stages") |
| The name for two things that meet | `Screen.overlap` | *`Screen.touch`*: on a screen the word means a finger, and section 44 keeps touch as a part of its own. *`collide`*: a word of physics for a comparison of two rectangles |
| Overlap of two things | Rectangles | *Dots that are both lit*: dearer, seldom wanted at these sizes, and a program can ask `Screen.dot` |
| Just pressed | The program keeps what it found | *A function with a memory for each button*: a second way to ask one button, and a state behind it |
| One call or two | `frame` shows and waits | *A `show` and a `wait`*: the forgotten second call is a program that runs at the speed of its wire |
| Where chance comes from | The chip, once, at the firmware's start; a function of the Basis | *A row that the program starts from a number*, `Random.start 7` and `Random.below (dice, 63)`: no instruction and the same on every board, but alike at each start, which is what people get stuck on, and a line and an argument more. *A device*, `dice = "CHANCE"` in the project file and `Random.below (dice, 63)`: no instruction, memory only where it is named, one holder and so one row for each, all by section 13 as it is; it costs each program that wants a die a line, a field of `main` and an argument, and a board's table an entry that nobody finds printed on the board. *The chip at each draw*: the RP2350 and the nRF52 chips name a time that is not fixed, and the RP2040 gives a bit at a read. *A row for each process*: a word in every process's record, whether it draws or not |
| Where the row lives | In the engine | *In the port*: a generator written for each port, and a call into it for each draw. *In frames, stirred by their count*, so that a game which waits for a press seldom begins alike: a program without a screen has no frames, and a row in a screen's mark would be chance that belongs to a glass |

## Risks and open questions

1. **No frame was timed on a board.** The model held within four in a hundred for section 44's pictures, and the margin is five times. Plan row L4.3 measures. The probe's record is not filed (tracker `game_frames_unmeasured`).
2. **Drawing on the color chip was counted and not compared dot by dot.** The first test of "Verification" does.
3. **The two costs of the image** ("Costs") were each met by one probe and not both by one, and the probe had no mark.
4. **The bounce of a button at a look each thirtieth** is taken to be over within that time, as Arduboy2 takes it [D7]. A worse button gives a press twice.
5. **The name `Screen.overlap`, and chance as one instruction fed by the chip**, wait for the owner (tracker `overlap_and_chance_names`). Frames stand without either.
6. **No port's source was read on a board.** The table of "Chance" is the makers' documents. Whether the Alif port can ask its service without code under Alif's license, which operating-system call each host has, and which clocks the T-Deck's port must turn on, are not verified; each is its port's row to settle.
7. **A color screen that loses its power alone stays dark** until `Screen.start` or a new start of the program, in a frame as in a `print` (section 44, "The mark").
