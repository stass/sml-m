# 46 Small games: a frame of things, and chance

## Decisions every reader needs

- **There is no library `game`.** A small game is a loop that the person writes over `Screen`, `Button`, `Tone` and `Random`, and its state is an ordinary value that each turn hands to the next. What a game needed and the libraries lacked was general, and each part lives where a program without a game finds it.
- **A library that is named for a use holds only what that use alone needs.** The name `game` stays free for such a thing, an engine for example, and nothing general goes into it ("Where each part lives").
- **`Screen.frame (screen, things)` is the one call that animates.** The glass then shows these things and no others, and the call waits for the rest of a thirtieth of a second. The program says what is there, never what to erase.
- **A thing is a picture and its place**, `(x, y, picture)`, in the order of `Screen.show`. A later thing lies over an earlier one, and the black dots of a thing are clear. Only a frame lays pictures over one another: a picture stays what section 44 has, with one source for each dot.
- **Only what changed is drawn.** The library compares the things with those of the last frame and draws anew the rectangles where one came, went, moved or changed. What stands still costs a comparison and no byte.
- **The last frame lives in the screen's mark** (section 44, "The mark"), which says what the library knows of the glass. There is no value to make beside the screen. Every function that sends leaves the mark saying what it knows, and only a frame makes the glass known as things, so `print`, `show` and `frame` are mixed on one value of a screen with no rule for the person to keep.
- **`Screen.overlap (a, b)`** says whether the rectangles of two things share a dot.
- **`Random.below n` is by chance one of `n` numbers, from 0 on.** It is a function of the Basis: no line of the project file, no device and no value to carry. Each firmware asks its chip once, as it starts, and hands the engine that start. Each process draws a row of its own, which follows from the start, the process's name and the count of its draws, so nothing that another process or app does changes a number or what a draw costs. On a host the start is the operating system's, it stands in the trace, and a replay draws the same numbers. It is not for secrets.
- **Nothing is native for a frame.** By a model of an RP2040, the mean frame of each game that was counted takes about a fifth of its thirtieth of a second at the most with the kit's screen, wire included. Chance is one instruction, and one word in the record of each process.
- **A picture that moves as a whole is no part of this.** On a small color screen the wire alone forbids it.

The games are part of 0.1, as the owner decided on 30 December 2026 (section 20, "Decisions recorded"); the games that the release shows, with their parts and names, are section 50's. The owner accepted on 29 December 2026 thirty frames a second with no number to state, LED matrices as screens, the work beside 0.1, `frame` as a function of `Screen` over the value of `Screen.create`, the names `Screen.overlap` and `Random.below`, and four bytes in the record of every process so that a program which draws declares nothing. The word that makes a color screen is asked apart (tracker `color_screen_names`).

## Context and requirements

The owner asked on 29 December 2026: "Maybe we should also add libraries/primitives/support for small games on mcus". The games that judge the design are Snake, two bats and a ball, a ball against a wall of bricks, a runner that jumps, and falling blocks. The screens are a kit's SSD1306 of 128 by 64 dots on I2C, the 5 by 5 LEDs of a micro:bit, a panel of 64 by 32 color LEDs, and the T-Deck's 320 by 240 color screen.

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

Nothing in it wipes, waits, or answers something that is thrown away, and nothing is made that the program does not use: the screen is the one value that the loop carries beside its buttons. It is a test program, character for character, played over the runners' stand-in chip.

### The functions

| Function | What it promises |
|---|---|
| `Screen.frame : screen * thing list -> unit` | The glass shows these things, one over the other in their order, and black where there is none. Then the rest of the frame's time passes, for this process alone. A message meanwhile stays in the mailbox |
| `Screen.overlap : thing * thing -> bool` | Whether the rectangles of the two share a dot. A thing with no width or no height shares none |
| `Random.below : int -> int` | By chance one of so many numbers, from 0 on, each as likely as any other. A count below 1 is a fault |

`type thing = int * int * picture`, a type of `Screen`. A place is any place: a thing may be partly or wholly off the glass.

**Time.** What is paced is the return of one `frame` after another on one screen. A frame that follows a frame there returns a thirtieth of a second after the return before it, or once it is drawn where that is later. Every other frame returns once it is drawn: the first of a screen, and one behind a `start`, a `print`, a `show`, a `clear` or an error, each of which drops the time with the things. So frames that follow one another return at most thirty times a second, but for what the reading of the clock is behind (section 12), and somewhat fewer, since a wait ends a little late. A late program runs slower and never jumps, since its state moves by frames; nothing is caught up, and a late frame is followed by a whole interval. The program looks at its buttons right after a frame's return, and what it makes of them is on the glass as soon as it is drawn. A slower thing counts frames: a snake that goes on at each fourth frame still sees each press. The rate is one number of the library until a program asks for another.

**Two screens.** Each screen has its own mark, and so its own last frame and its own time. They are paced apart, and in one loop either call can hold the other up: a wait in the first delays the drawing of the second, whose next return then moves with it. Nothing is promised of the rate of such a loop. Two screens that must each keep their rate, or of which one may stop answering, are two processes.

### Print, show and frame on one screen

The mark of section 44 has three readings, and a frame does what the reading asks:

| The mark says | Who left it so | What a frame does |
|---|---|---|
| Nothing is known of the glass | `Screen.create`; any error of the bus or the chip | Starts the screen, and then sends the whole glass |
| The screen was started and is lit, and what it shows is not known as things | A `start` that ended well; a `show`, a `clear` or a `print` that ended well on a started screen | Sends the whole glass once, with no start |
| The glass shows these things | A frame alone, once each of its exchanges has ended well, with the time of its return | Sends what changed |

So a program mixes the three as it reads. A game says `Screen.print (screen, "Game over")`, waits for a press and goes on with frames: the print lowers the mark, and the next frame sends the glass whole, some 41 ms for three things on the kit's screen and some 0.26 s for a wall of bricks on the T-Deck's ("Costs"), and returns once it is drawn. A `show` between two frames costs the same whole glass at the next frame, so what belongs to a moving picture is a thing of its frame, and a `show` there is for a program that has stopped animating. The first frame of a screen sends the whole glass too, behind a `start` as well: a start does not prove the glass black (section 44, "The mark"), and a frame of no things is how a moving picture empties it. The frame that follows is right in each case: no order of calls on one value of a screen leaves a dot that is not the last call's. That value is the one that `create` gave; a second `create` of the same device knows nothing of the first one's frames (section 44, "The holder's duty").

What a frame keeps is the list that it was handed and the time of its return, and both are dropped by the next call that lowers the mark, and replaced by the next frame. The list holds its pictures with all that they are made of, so one thing can keep a long text alive, and while a frame is drawn the kept list and the new one are both live. The mark reaches the list through the next step of the picture, a function that only a frame makes. A program that never calls `frame` has the mark and the way in for such a list at each exchange, and no code of comparing or of laying over (section 37, "Unused code is never emitted"); "Costs" has the figures.

**The things are kept until the next frame**, so they are values of the process's heap. A list that points into a region is refused at the call by the build, as every value is that a function keeps (section 5).

**This is section 37's one stated exception.** A library's function decides over a state that the program keeps. The mark is not a state of the program's play: it is what is known of the glass, and it belongs to the value that stands for the glass, as the devices do. Handing it on would put a value into each turn that a person only carries. What is compared stays a pure function within, from two lists to the rectangles to draw, which a test runs with no device.

**Failure.** `frame` is a plain function in the sense of section 45. Where the screen does not answer, it says one line, tries again each second, and each try begins with the start, as `Screen.print`'s does. The program stands still meanwhile. A failure is found by the next frame that sends something, and only where the chip can tell it: a one-color chip that lost its power says so, and a color chip says nothing (section 44).

### What changed

The library walks the kept list and the new one together, in order. Two things are the same where their places are equal and their pictures were made alike: it may take two for different that show the same dots, and never two for the same that differ. A text and a picture of dots are compared by the dots of their own cells, so what stands still costs its own size and never its font's. Where the lists differ, a look three places further in each tells things that came or went from one that changed. Two rectangles that touch are drawn as one, so a thing that moves a little is one window; each is first widened to the rows that the screen takes, eight on a one-color chip, and what is sent for it is all the things there, laid over one another.

**Why that is right whatever the lists are**, as long as the glass held the kept things. The pairs that were found to be the same stand in both lists in one order. A dot outside every rectangle that is drawn anew lies in no other thing, old or new. So the same things cover it in the same order, and its color is what it was. Pairing badly costs bytes and never a wrong dot. So the walk may be as simple as it is: a snake that gains a head and loses its tail draws two squares, and a wall that loses a brick draws one, or two neighbors where the ball struck both. More than three things that come or go together, side by side in the list, put the rest of it out of step, and all of the rest is drawn once.

A dot is given no color but its old one or its new one, so nothing flickers. A thing that moves far, or two things of one frame, can be seen to change one after the other within that frame.

**Where nothing is kept to compare with**, a frame sends the whole glass, in strips of 32 dots from the left, each with the things that lie there. A run of dots asks each thing of its rectangle whether it is at that place, so in one rectangle a glass full of things would ask all of them some thousands of times. In a strip it asks those that reach into the strip, wherever in the list they stand and whatever lies over or under them. That is a few for things that are small beside the glass; things as wide as the glass reach into every strip, and each run then asks all of them ("Costs"). No dot is black on the way to its color, and none is sent twice: the glass goes from the old picture to the new one strip by strip from the left, where a `print` or a `show` fills a one-color screen from the top. LEDs are handed over behind the last strip, so a person sees nothing of the strips there.

**Black is clear** because each other rule costs a word. A clear color of its own is a fourth value in `Screen.picture`; an outline that covers is a second picture. A thing that must hide what lies under it is drawn in a color that is not quite black; a one-color glass shows that as dark. PICO-8 has the same default [D6].

### Chance

`Random.below 6` is one of 0 to 5. It takes no device and no value, and a program that calls it has nothing to set up: the fault that people get stuck on, chance that is alike at each start, cannot be written.

**The chip is asked once, and each process has a row of its own.** As a firmware starts, its port reads its chip's source and hands the engine that start where the engine is made, beside the clock's rate. The engine keeps the start and never changes it. A process's row follows from three things: the start; the process's name, which is its app, its slot and which incarnation of the slot it is (section 12); and the count of its draws. So all that is kept for a process is that count, one word of its record, and no clock is read and no chip is asked again. The method is Threefry with two words of 32 bits and its usual twenty rounds [D13]: a keyed mixing of a counter, made for numbers that are asked for by their place in a row. It adds, turns and exclusive-ors words and nothing else, so it is short and quick on a core without a wide multiplication. The start and the name are its key and part of its counter, and the count is the rest: two names of one engine, or two counts, never hand it the same input. Its constants and vectors, its makers' own among them, are facts of `spec/isa`, beside the one instruction that draws, and are settled there before the engine or the evaluator has a line of it. `Random.below` is Basis code over the instruction: a pure function from draws to a number, which throws a draw away where keeping it would favor some numbers.

**Rows are apart.** What a process draws, and how many draws a call costs it, follows from the start, its name and its own count alone. No other process and no other app changes either, whatever the order of their turns. So no app tells another anything by drawing, the evaluator needs no event for a draw, and a program in which two processes draw gives each the same numbers under every schedule. A process that starts again in its slot draws another row.

| Chip, and its boards | What its maker's document offers | Read from |
|---|---|---|
| RP2040: Pico, KB2040, Feather DVI | One bit of the ring oscillator at each read of `ROSC.RANDOMBIT`, while the system clock runs from the crystal or the PLLs. "This does not meet the requirements of randomness for security systems". The maker's kit stirs such bits into a generator that it steps from then on | [H16] 2.17.5 and the register's table; [H18] `src/rp2_common/pico_rand/rand.c` |
| RP2350 | A block that gives 192 bits at a request. How long a request takes is not fixed, and is at times over a hundred times the mean | [H71] 12.12.1, 12.12.4 |
| nRF52833: micro:bit. nRF52840: the dongle, Bangle.js 2 | A generator from thermal noise, a byte at a time, "suitable for cryptographic purposes"; on the nRF52833 a byte typically takes 30 microseconds, or 120 with the correction of bias, after 128 for the start, and the time is "unpredictable" | [H87] 6.19; [H88] 6.21 |
| nRF54L15 | A generator in the unit CRACEN, listed as a "NIST SP 800-90B random number generator" | [H26] 7, the list of security features, and 7.8.1 |
| ESP32-S3: T-Deck | 32 bits at each read of `RNG_DATA_REG`, true while an analog converter or the clock `RC_FAST_CLK` is on, and else "pseudo-random numbers will be returned" | [H60] 25.3, 25.4 |
| Alif Ensemble | A generator in the secure part of the chip, which the application's processor asks by a service | [H44] 3.6.3.3 |
| A board under Zephyr | The entropy device of the board, where it has one; section 30 says by which call | [H37] `include/zephyr/drivers/entropy.h` |
| QEMU `mps3-an547` | None | |

The RP2350 and the two nRF52 chips name a time that is not fixed, and the RP2040 gives a bit at a read. That is why the chip is asked at the start, where a wait costs nobody a frame, and never in a call. How a port reads its source, within which bound, and which clocks it turns on for it, is its target's own section's to state: section 23 for the RP2040, section 35 for the RP2350, and section 30 for the boards under Zephyr. The nRF54L15's firmwares without Zephyr are all of the tests, and they state their start.

**A port asks within a stated time, and otherwise hands a stated start.** Each port bounds its attempt. A source that has not answered within the bound, one that reports a failure, and a port that has none all give the port's stated start, and the firmware starts as it would. Chance then begins alike, and the board's page says so of a port without a source. QEMU is such a port, and the Alif boards are until their port asks the service.

**The POSIX host, and a replayed run.** In real time `smlm` asks the operating system once as it starts, by `getentropy`, which it calls already for the number of a command (section 28), and the start stands in the trace's `init` record beside the clock's rate. Under a schedule the engine is made with the schedule's start and no source is asked. So a recorded run replays with the same numbers on every host, a test states its start as it states its clock, and each run in real time asks anew, as each start of a board does. The evaluator is handed a start in the same way, and each of its processes draws what the compiled one draws.

**It is not for secrets.** The method is no cipher. A program that knows it and has seen enough of its own numbers can work out the start, and with it the row of any process whose name it knows. That tells it nothing that another app did, and gives it no way to change what another draws. So no key and no code that somebody must not guess is made with these numbers. The guide says so where it shows the function, and what a radio needs for its pairing is its stack's own (section 31).

### The five games

| Game | How it is made | What it needs beyond the above |
|---|---|---|
| Two bats and a ball; a wall of bricks | Things; the wall is a list from which a brick is filtered | Nothing |
| Snake | A list of places; a head is added and a tail dropped; the food's place by chance | Nothing |
| A runner that jumps | The man stands at one column; what comes at him moves; the ground is a box | Nothing on a still ground. A landscape that scrolls is out on both chips ("Costs") |
| Falling blocks | The fallen rows are one picture, made anew when a piece lands; the piece is a thing | Nothing; the making of the rows was not counted |

### The other screens

- **The T-Deck.** The line that makes the screen is the only one that differs, beside sizes and the light behind the glass. Its keyboard tells a key that was typed and not one that is held, so a game there steers with the trackball: each step of the ball changes a level, which a look at each frame finds. A ball that is rolled fast makes more steps than looks, and some are lost.
- **The micro:bit's LEDs and a panel are screens**: `Screen.grid`, over the service of `Grid.scan`, and `Screen.panel`, over a `ColorLed.strip` and its width. `Screen.show` and `Screen.frame` then work on them, and `Screen.print` on the panel; a text on 25 LEDs stays `Grid.scroll`'s. A separate way to fill each would cost a game a second set of functions, or a second type of thing. What an `Ok` says there is less than on a chip that is asked: the picture was taken by the process that scans or by the strip, and nothing says that it is seen. A scan that started again shows nothing until it is told, so a frame on `Screen.grid` hands the scan its whole picture of 25 bits each time, an unchanged one too: that what stands still sends nothing holds for a glass that keeps its picture, and not there. On both, the rectangles that changed are put first and handed over together, so a frame is seen whole or not at all. Section 44, "LEDs as screens", states both. A function that no program names is in no image. `Screen.grid` alone keeps its 25 bits, since `Grid` takes whole pictures.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| After a `frame`, each dot of the glass is that of its things, where one value is used for the glass, the holder's duty of section 44 is kept and the chip kept its power since the last call that sent | The mark says that the glass shows the kept things only behind a frame whose every exchange ended well; otherwise the frame sends the glass whole; then "What changed" | A `start`, a `clear`, a `show` or a `print` that leaves the mark at things; a list that is kept before its last exchange has ended; a thing taken for the same that is not; a rectangle that is not widened to the screen's rows | The stand-in chips' memory against a model that asks `Screen.dot` of each thing in turn, after each of many frames of things that come, go, move and overlap by chance, with a `start`, a `show`, a `print` and a `clear` among them |
| On a glass that keeps its picture, a frame whose things are all found the same sends nothing | A pair that is the same draws nothing | A picture that is compared by where it lies in memory | Counting: a frame of the same things made anew sends no byte |
| Of two frames that follow one another on a screen, the second returns no sooner than its interval after the first, but for what the clock's reading is behind, and none catches up | The next return is stated from the last one | A return that is added to the one that was due | A run with a slow turn in its midst, over the runner's clock, by the times of the returns |
| A program that calls no `frame` pays the mark and one question at each exchange, and nothing else | Comparing and laying over are reached through `Screen.frame` alone, and only a frame puts a list, a picture or a time into the mark, all in one function that it makes | A case for things in each function that draws a kind of picture; a text kept by `print` | "Images and heaps" |
| A process draws the same numbers, at the same cost, from the same start, whatever other processes and apps do | Its row follows from the start, its name and its own count, and the start never changes | A count that processes share; a row stirred by the clock; a source read in a call | "Rows apart" |
| A recorded run replays with the same numbers | The start is an input of the engine and stands in the trace | An `init` record without the start | The replay of a recorded run on each host |
| The evaluator and the engine draw alike | One spec states the method and makes the vectors for both | A constant written in one of the two | The vectors, and the differential suite over a program that draws |

## Interfaces

Four things of the base change, each named here and stated where its facts live: one instruction that draws, with the method of a row, in `spec/isa`; one field of the trace's `init` record, the start, in `spec/trace`; the start among what a host hands the engine where it makes it (`include/smlmicro.h`); and one word, the count of its draws, in the engine's record of a process. No kind is added, no board's table changes, and no image states anything new. `screen` gains the two functions and the type of a thing, and its mark the reading of section 44.

## Failure handling

- **The screen**: "Failure" above. Starting again after an error, which section 44 asks of the holder, is the library's in a frame; that nothing else writes to the screen's device stays the program's.
- **A list that grows without end**, as a snake can, meets the process's heap limit and is that process's fault. What a frame takes of the stack does not grow with it, however many of its things change.
- **No place faults**, in `frame` and in `overlap` as in `show`: places are compared before anything is added (section 44), at both ends of `int` too.
- **Too much for one frame** is no failure: the program runs slower.
- **A count below 1** is a fault of `Random.below`, at the caller's line.
- **A chip whose source fails at the start**, does not answer within its port's bound, or is not there, gives the port's stated start, and the firmware starts as it would: chance that begins alike is no reason to keep a board dark, and a program that only blinks waits for no source.

## Security

A frame is a program's own code in `screen`, with no device, no kind, no instruction and no rule of its own. No byte from outside is read. The work of a frame is all paid from the fuel, the heap and the stack of the process that calls. It grows with the things, with the rectangles that changed, and with the parts of pictures met on the way. A text or a count that comes from outside is cut to a length before it becomes a thing, as section 44 asks.

Chance adds one instruction. It reads the engine's start and the name of the process that runs it, reads and writes the count of that process alone, takes no operand that an image chooses beyond the slot of its result, and has one price. So it is no way from one app to another: what an app draws, and what a draw costs it, is the same whatever the others do, and an app can make no other spend memory or fuel through it. What it does not give is stated under "It is not for secrets". The start reaches the trace, as every input of a run does, so a trace of a real-time run holds it; nothing is made secret by the start, so nothing is lost with it.

## What is native

**For a frame, nothing.** The dearest leg is the walk over things and pieces of pictures, and the dearest game that was counted leaves four fifths of its time. A sprite unit, a kernel that draws, or a frame in a driver would each be C in every port for a time that no program lacks. What would reopen it is a measured game of the kind above that misses its thirtieth of a second on a board of section 44's table.

**The wait needs nothing new.** `Process.sleep` takes a length, and no function gives the length between two instants, but an instant can be compared with another: so `frame` sleeps long while there is time and in thousandths at the end, a few wakes in a frame.

**For chance, one instruction, the start in the engine and a word for each process.** The language has no cell that outlives a call but one that a value holds (section 4), so a function that takes no value cannot keep a count in the program; and a row that a program holds is what the person would have to make and carry. "Alternatives considered" has what each other home costs.

## Verification

Frames over the stand-in chips that section 44 has, compiled, with one program of them and of `Screen.overlap` in the evaluator too; chance over an engine that is handed its start, in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Things over one another | Every dot of the stand-in's memory is the model's, for things of every kind of picture over one another, a dark color over a white one, black ones, things across each edge, on both chips | A black dot that covers; an order that is turned round |
| Frames | The first invariant, over lists by chance with a fixed start; pictures that differ in one part alone; a long list of which every thing moves at once | A walk that takes a thing after a gone one for the same; a rectangle of the new place alone; each part of a picture that is not compared |
| Mixing | After a `start`, a `print`, a `show` and a `clear` between frames, in every order of two, the next frame leaves its things alone on the glass; so does one behind a frame or a `show` of which an exchange failed | A `show` that leaves the mark at things, one that failed among them; a `start` that does; a first frame of its things alone |
| Cost | The steps, bytes and exchanges of each row of "Costs" | A text that is drawn anew at each frame; a first frame that asks every thing at each run of dots |
| Time | By the times of the returns on the runner's clock: thirty frames that follow one another take no less than a second and no more than a tenth over it; a late frame is followed by a whole interval; a frame behind a `print` or a `clear` returns once it is drawn | A next return counted from an instant before the last one; a frame behind a `print` that waits; one that never does |
| Beginning and failure | A first frame over a lit screen full of another picture, with things and with none, leaves the things alone; so does a wire that is cut in a frame and put back, a loss of power that the chip tells, and a start in whose midst the power was lost and came back (section 44, "The mark") | A first frame that sends only its things; a screen that lost its power and is not started |
| Images and heaps | A program with no frame grows by at most 240 bytes of image for each chip of a screen that it names. Its heap keeps the mark's storage, counted in bytes and objects with the folding of a ref into its value on and off, and no list, picture, time or text. Of a program with frames: a frame, a `print` or an error behind a frame frees the things before it, where the program holds them no longer; a thousand frames of the same things keep no more than two lists. A one-color program with frames carries no drawing for a color chip; a list of things in a region is refused by the build | A case that names both chips; a `print` that keeps its text; a mark that holds every list it was handed |
| The fitting to a count | `Random.below`'s fitting, run over draws that the test states: draws just inside and just outside the part that is thrown away, and several thrown away in a row; counts of 1, of the largest `int`, and one that throws a third away, the most that a count which is an `int` can. Beside it a short count of shares from a stated start, which proves nothing of the fitting | A remainder taken without throwing a draw away; a draw cut to 15 bits |
| Rows apart | One process's draws and their steps, with its start, its inputs and its turns held, are the same while another app, and another process of its own app, draw none, one and a thousand numbers; in the evaluator the same under two orders of turns; a process that starts again draws another row | One count for an engine; one count for an app |
| The same row everywhere | The spec's vectors, for several starts and names, in the evaluator and in the engine; a program that draws, in the differential suite | One constant changed in one of the two; a start that the engine ignores; a name without its incarnation |
| Replay | An engine that is made as another's `init` record says draws the same numbers. `smlm` hands a schedule's start to its engine and writes it again. A program that logs ten draws, recorded in real time on each host, replays with the same ten on every other, once a replay loads apps (tracker `trace_load_replay`) | An `init` record without the start |
| The start | With a source that the test plays: an answer is the engine's start; the same answer twice gives the same rows; a failure, and a source that never answers, give the port's stated start within the port's bound, and the firmware runs | A port that waits without a bound; a stated start though the source answered |
| Faults | `Random.below 0` and a negative count fault at the caller's line | A count of 0 that answers 0 |
| On a board | Ten starts of each board with a source log their first draws, for the record. Two of them may rightly agree, so only ten that are all alike fail | A port that hands its stated start |
| By hand | The first game is played on the kit's screen, on the T-Deck and on the LEDs | None: a person plays |

## Costs

**How the frames are known.** The library's own frames, over the runners' stand-in chips. *Counted*: steps, bytes and exchanges, as a mean over 100 frames behind the first ten, with the program's own turn and the waits; the test "Cost" holds them. *Modeled*: the turn and the drawing without a device and without the waits, on the model of a Cortex-M0+ at 125 MHz that section 44 uses. *Computed*: the wire at nine clocks a byte, the address of each exchange among the bytes, and 0.21 ms for each exchange, section 44's measured figure. Only frames on the T-Deck's screen were timed on a board. The programs steer the bat by the ball and not by buttons, whose reading is some steps more. The figures are means: a frame in which much changes costs more.

On the SSD1306 at 400 kHz:

| One frame of | Steps | Bytes, exchanges | Turn and drawing, modeled | Wire and exchanges, computed | Whole | Share of a thirtieth |
|---|---|---|---|---|---|---|
| Three things that stand still | 214 | 0, 0 | 0.1 ms | 0 | 0.1 ms, without its short wakes | under 1% |
| The first game: a ball, a bat, a score | 4,174 | 55, 5.0 | 1.8 ms | 2.4 ms | 4.2 ms | 13% |
| A snake of 20 that goes on | 4,342 | 36, 6 | 2.1 ms | 2.2 ms | 4.3 ms | 13% |
| A runner: a man who jumps, two things that come, the ground, a score | 4,840 | 60, 7.3 | 2.1 ms | 3.1 ms | 5.1 ms | 15% |
| A wall of up to 32 bricks | 8,746 | 60, 5.2 | 4.2 ms | 2.6 ms | 6.8 ms | 20% |
| The whole glass, three things, with a small `show` before it that made it so | 12,290 | 1,119, 47 | 5.0 ms, by the steps | 36.1 ms | 41 ms | 123%: 24 a second |

The last row is why the library compares: sending all is the simpler library, and it misses the rate with nothing left for the program. It is also what the frame behind a `print` or a `show` costs, once. A new level that is one large thing costs about as much: one frame that is late. Many things that change at once in one place can cost more, since each rectangle is sent for itself. A landscape that scrolls would be that at each frame. At 100 kHz, where a bus cannot go faster, the wire takes four times as long, and the wall of bricks takes about 12 ms.

On the T-Deck's screen a wall of 40 bricks with a ball of 8 by 8 and a bat of 48 by 6 dots takes 15,880 steps, 719 bytes and 13.6 exchanges a frame. On the model of the RP2040 that is 7.9 ms of drawing; with 0.1 ms an exchange and under half a millisecond of wire, 10 ms. Measured on a T-Deck Plus (`records:measurements/2026-12-31-drawing-on-a-t-deck.md@8bf9630`): 5.2 ms where the ball and the bat of such a wall move, 5.9 where a brick goes too, a sixth of a frame's time, and 0.7 where nothing moves.

**The whole glass is what a game there avoids.** In one color it takes 0.10 to 0.16 s and as a `print` 0.11, measured there. So a ground that scrolls is out, and a level is built once, in sight. A first frame, and one behind a `print` or a `show`, is the whole glass with its things:

| One frame with nothing kept, a small `show` before it | Steps | Bytes, exchanges | Whole, computed |
|---|---|---|---|
| On the kit's screen: 32 bricks, a ball, a bat | 76,319 | 1,119, 47 | 0.07 s |
| On the T-Deck's: 40 bricks, a ball, a bat | 705,826 | 153,849, 656 | 0.26 s |
| The same within a border of three boxes, over it | 862,512 | 153,849, 656 | 0.30 s |
| The same on a ground of one color | 992,854 | 153,849, 656 | 0.33 s |
| 15 lines of 40 letters, a thing each, and nothing else | 2,716,009 | 153,849, 656 | 0.73 s |
| The wall under a page of 15 such lines in one picture | 4,292,184 | 153,849, 656 | 1.1 s |

Steps, bytes and exchanges are counted as above, as a mean of two such frames. The T-Deck's times are computed at 0.23 microseconds a step and 0.15 ms an exchange, which the two whole glasses of the record give that lie farthest apart; the one of a box in one color comes out within the range that was measured. Of the frames in strips the wall's was timed there, 0.263 to 0.265 s (`records:measurements/2026-12-31-a-faster-installation-on-a-t-deck.md@9217a3d`). Lines as wide as the glass are cheaper as one picture, by `Screen.above`, than as a thing each (tracker `wide_things_ask_in_every_strip`). The last row is slow for another reason: white words over bricks in a color are colors over one another, dot by dot, as below. Words over black, or over white, cost nothing of the kind.

**Colors over one another are dear on a color chip.** Where two things that are not black and white alone lie over one another, each dot of the upper one is looked at by itself, and then what is under it:

| One frame of, on the T-Deck's screen | Steps | Bytes, exchanges | Turn and drawing, modeled for the RP2040 | Whole, on a T-Deck |
|---|---|---|---|---|
| Two letters of `medium` in a color, 16 by 16 dots, over a box of as many in another, both moved by a dot | 58,045 | 555, 8 | 28.8 ms | 15.7 ms |

That is some 210 steps for each of 272 dots, and on the modeled processor nearly the whole frame. So a game in colors keeps such things few or small: a thing over black costs nothing of the kind, nor does a box over anything, nor do things that are all black and white. What would make it cheaper is in the tracker (`colors_over_one_another_dear`).

**On LEDs**, counted as the frames above, with the call that hands the picture over and without the work of whoever takes it; the dots of the 25 are computed. The time is computed, at the 0.36 microseconds a step that the model of the RP2040 gives for drawing dots; neither was timed on a board, and the boards that have such LEDs have other processors.

| One frame of | Steps | Dots put | Handed over | Turn and drawing, computed |
|---|---|---|---|---|
| 25 LEDs: three things that stand still | 237 | 0 | Once | 0.1 ms |
| A dot and a bar of three that both move | 3,696 | 5 to 10 | Once | 1.3 ms |
| All 25, three things, with a small `show` before it that made it so | 2,411 | 26 | Twice | 0.9 ms |
| A panel of 64 by 32: three things that stand still | 216 | 0 | Not | 0.1 ms |
| A ball, a bat and a score, all but the score moving | 5,171 | 53 | Once | 1.9 ms |
| The whole panel, three things, with a small `show` before it | 43,091 | 2,112 | Twice | 16 ms |

A picture of 25 LEDs that changed is written out for `Grid` in some 1,900 steps, half of the second row. The whole panel goes a run of dots at a time, down each column for as long as the same things lie there, which is a fifth of the steps that asking each thing for each dot takes. It is drawn so at a frame that finds no things kept, once; a game there lives from what changed. A panel on which everything moves, as `examples/flames`, is no work for a frame.

**What a program without a frame pays.**

| What | Figure | How known |
|---|---|---|
| Memory | The mark: two words of the screen's value, or a cell of its own where the compiler does not fold it in (section 6). One says which reading, and the other is the next step of a moving picture, a function that only a frame makes and that holds the list and the time. No list, no time, no text, no buffer. A small screen takes 60 bytes of the heap and a color one of 8 by 8 dots 96, those words among them, in three objects, and 16 of them say how it takes what is drawn (section 44, "LEDs as screens"); with refs kept apart it is one object of 8 bytes more. "Hello!" runs in a heap of 480 bytes on the kit's screen and of 1,760 on the T-Deck's | Counted, each form |
| Image, the mark and the way in for things over one another | At most 240 bytes for each chip of a screen that the program names, held by a test of seven programs; 16 of them say how the chip takes what is drawn, and 16 are the words for LEDs in the sentence for a screen that is not lit. Each chip's exchange asks whether it sends a picture or is handed what lays things over one another, and what a picture leaves known is settled once in each chip's drawing. "Hello!" grows by 196 bytes on either screen, `examples/screen` by 204, `examples/fan` by 216, the T-Deck's count in two colors by 220 and its test picture by 196; a program with two small screens and one in color by 472. What lays things over one another is one piece of code for either chip: it finds how far along a run the same things lie there, and puts each piece by the chip's own function, which the exchange hands it. So a one-color program with frames has nothing of the color chip's. A case in each function that draws cost every program with a screen 1,650 to 1,710 bytes, and the drawing of each chip handed over with the things cost the first game 3,800 | Counted; the last two in a probe |
| Steps | Some three in a hundred of a picture at the most, for that question at each exchange, and two to five for the mark at each call | Counted, by the bounds of the counting tests |

**What a program with frames pays.** The kept list stays live beside the new one, with all that its pictures are made of: some tens of bytes for a thing of the games above, and as much as a program puts into one thing, with no bound from the library. The first game, the snake of 20 and the runner run in a heap of 2,048 bytes, and the wall of 32 bricks in 3,072. There is no copy of the glass and no buffer; a frame with nothing kept takes some hundreds of bytes for the list of its strips and the sizes of its things. The first frame of a screen, and one behind a `start`, a `print`, a `show` or a `clear`, sends the whole glass: the last row of the table above on the kit's screen, and the table of whole glasses on the T-Deck's. The first game is 14,460 bytes of image.

**Chance.** A firmware: 118 to 238 bytes of code for the instruction, its method and the count (118 on the nRF54L15, 174 on the RP2040, 238 on the Alif E7's M55 core, `RelWithDebInfo` archives of clang 23.1; the interpreter's loop is as long as without it), 4 bytes for the start in the port's structure, which the engine keeps, and 8 in each app's record of its processes; and, not built, its port's read at the start, bounded by the port and typically some hundreds of microseconds where a chip makes bytes one at a time (the table of "Chance"). Each process, whether it draws or not: one word of the engine's record of it, 4 bytes, for the count of its draws; on a 32-bit core it lies where the record had 4 bytes of padding, so the record stays at 112. A program that draws: 36 bytes of its image for a first call of `Random.below` (716 against 680 for a program that says one number), and for each draw the instruction at its price, provisional until a board measures it (tracker `chance_step_cycles`), which holds the working out of its row from the start and its name, and a few steps that fit it to the count. A program that does not draw: nothing in its image, byte for byte, and that one word for each of its processes. The form in which only a program that draws has the word is in "Alternatives considered", with what it costs.

## Stages

- **First**: the mark, `Screen.frame` and `Screen.overlap` on the one-color screen; `Random.below`; the page `docs/language/games.md` and two examples.
- **Second**: the T-Deck. **Third**: the LEDs as screens.
- **When a program asks**: another rate; a frame that also answers messages; a picture of things over one another that `show` takes at a place; a map of tiles; a picture turned or mirrored; a best score that is kept (section 42); a row that a program starts from a number of its own, for a pattern that must be the same on every board.
- **Never in `screen`**: things that move by themselves, handlers of a collision, physics, a camera, a frame for a color screen. The first four are a game's alone ("Where each part lives").

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| A library for games | None | *`game` with `create`, `frame`, `touch` and `random`*: a line that makes a value, and four functions of which none is a game's alone |
| Where the last frame lives | In the screen's mark | *A value of its own, made from the screen*: a line and an argument that a person only carries. *A screen that `frame` gives back*: an answer that each turn must take up, and a loop that forgets it draws over a glass that it no longer knows. *A list that the program hands in again*: the same, with two lists. The mark costs every screen two words and some tens of bytes of image, which is the price of this row |
| What `print` remembers | Nothing: it sends its whole page, and starts a color screen only where the mark knows of no start | *The last text, to send only the lines that changed*: a first "Hello!" would carry the comparing and keep its text, for a program that prints once. A value that changes is a `show` of its field, or a frame of one text, which sends that rectangle alone |
| Who has the loop | The program | *A function that is handed a start, a step and a picture of a state*, as `universe` has it: a line shorter, and then devices, sound, a second screen and an end each need a further argument. *Sprites that move by themselves*: state in objects, which the program must ask about its own game |
| How the screen follows | The library compares | *The program names what changed*, as `stage` has it: the trail that is forgotten. *Everything is sent*: 27 frames a second and no time left. *A copy of the glass that is compared byte by byte*: a kilobyte on one chip, impossible on the other, and every byte computed at each frame |
| A frame with nothing kept | The whole glass in strips, each with the things that lie there | *The whole glass at once*: the time grows with the things times the runs of dots, 1.16 s for the T-Deck's wall, measured (the record of "Costs"), a wait at each new game; one large thing costs up to 4 ms less so on the kit's screen, which strips give eight exchanges more. *Areas cut in height too*, 32 by 64 dots: half the steps for lines as wide as the glass, and half as many again for a glass of one color, with more exchanges for every frame there. *Black first, and then each thing over those before it*: 0.21 s for that wall, computed, and the glass is seen black for 0.1 s of it; a page of words over the wall takes twice as long as in strips, since a wide thing asks for all that lies under it, and many things over one another are drawn as often as there are things over them. *Black first, and then the rectangles of the things, joined as in any other frame*: a border around the wall joins all of it into the whole glass at once |
| A picture of things over one another | Not offered; `frame` alone lays over | *`Screen.scene`, a picture that `show` takes*: with `frame` in `screen` nothing needs it, and section 44's pictures keep one source for each dot, with no rule for a scene within a scene or for `colors` of one. It comes back when a program asks ("Stages") |
| The name for two things that meet | `Screen.overlap` | *`Screen.touch`*: on a screen the word means a finger, and section 44 keeps touch as a part of its own. *`collide`*: a word of physics for a comparison of two rectangles |
| Overlap of two things | Rectangles | *Dots that are both lit*: dearer, seldom wanted at these sizes, and a program can ask `Screen.dot` |
| Just pressed | The program keeps what it found | *A function with a memory for each button*: a second way to ask one button, and a state behind it |
| One call or two | `frame` shows and waits | *A `show` and a `wait`*: the forgotten second call is a program that runs at the speed of its wire |
| Where chance comes from | The chip, once, at the firmware's start; a function of the Basis | *A row that the program starts from a number*, `Random.start 7` and `Random.below (dice, 63)`: no instruction and the same on every board, but alike at each start, which is what people get stuck on, and a line and an argument more. *A device*, `dice = "CHANCE"` in the project file and `Random.below (dice, 63)`: no instruction, memory only where it is named, one holder and so one row for each, all by section 13 as it is; it costs each program that wants a die a line, a field of `main` and an argument, and a board's table an entry that nobody finds printed on the board. It is the next best, and the one to take should the word for each process be too much. *The chip at each draw*: the RP2350 and the nRF52 chips name a time that is not fixed, and the RP2040 gives a bit at a read |
| Whose a row is, and where its count lives | Each process's own; one word in the engine's record of the process | *One row for an engine*: one app's draws move what another draws and how many draws a call costs it, which is a way between apps that have no route, and spent fuel that another chose; and the evaluator, which runs a process up to its next act that others see, would hand two processes each other's numbers. *One row for an app*: closes the first and not the second, unless every draw becomes an act that the evaluator schedules. *The word only in a program that draws*: the build writes into the image which classes draw, the loader reserves by it, and a rule of admission refuses an image whose code draws without it; a fact of the image and a rule more, to save 4 bytes a process. *In the port*: a generator written for each port, and a call into it for each draw. *In frames, stirred by their count*, so that a game which waits for a press seldom begins alike: a program without a screen has no frames, and a row in a screen's mark would be chance that belongs to a glass |

## Risks and open questions

1. **No frame on the kit's screen was timed on a board**; the T-Deck's were. The model held within four in a hundred for section 44's pictures, and the margin is five times. Plan row L4.3 measures (tracker `game_frames_unmeasured`).
2. **The bounce of a button at a look each thirtieth** is taken to be over within that time, as Arduboy2 takes it [D7]. A worse button gives a press twice.
3. **A row comes round** after 2^32 draws of one process, which at a thousand draws a second is seven weeks. A program that draws so much for so long meets its first numbers again; nothing else happens.
4. **No port's source was read on a board.** The table of "Chance" is the makers' documents. Whether the Alif port can ask its service without code under Alif's license, which clocks the T-Deck's port must turn on, and what bound each port's attempt needs, are not verified; each is its port's row to settle (tracker `chance_sources_untried`).
5. **A color screen that loses its power alone stays dark** until `Screen.start` or a new start of the program, in a frame as in a `print` (section 44, "The mark").
