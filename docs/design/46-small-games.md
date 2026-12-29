# 46 Small games: the things on the screen

## Decisions every reader needs

- **A game is a loop that the person writes, and its state is an ordinary value** that each turn hands to the next. There is no object that moves by itself, no event of a collision and no function that takes the program over.
- **One new call makes it a game: `Game.frame (game, things)`.** The screen then shows these things and no others, and the call waits for the rest of a thirtieth of a second. The program says what is there, never what to erase.
- **A thing is a picture and its place**, `(x, y, picture)`, in the order of `Screen.show`. A later thing lies over an earlier one, and the black dots of a thing are clear.
- **Only what changed is drawn.** The library compares the things with those of the last frame and draws anew the rectangles where one came, went, moved or changed. What stands still alone costs a comparison and no byte.
- **The library `game` has four functions**: `create`, `frame`, `touch` and `random`. `Screen`, `Button` and `Tone` do the rest as they are.
- **`Screen` gains a picture made of things at places, `Screen.scene`.** It is the one picture whose parts may lie over one another. Its meaning is still a function from a place to a color, and it is still sent in one pass with no copy of the glass.
- **Nothing is native.** By a model of an RP2040, the mean frame of each game that was counted takes less than a fifth of its thirtieth of a second with the kit's screen, wire included.
- **A picture that moves as a whole is no part of this.** On a small color screen the wire alone forbids it.

This section is a proposal. It is built after the owner's answers (tracker `game_library_names`, `game_led_matrices_as_screens`, `game_chance_source`), and section 44 changes first ("What section 44 gains").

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

**What today's libraries do already.** On the kit's screen a Snake on squares of 8 dots can be written with `Screen.show`. A ball that goes down one dot at a time cannot: `show` refuses it with `RowsOfEight`, and the program must build the strip of rows around the ball, find what else lies in it, and wipe where the ball was. That is the gap. The rest is there:

| Need | What serves it |
|---|---|
| A button that is held | `Button.down` |
| A press that counts once | `Button.down button andalso not held`, where `held` is what the last frame found, handed on with the rest of the state. Looks are a thirtieth of a second apart, longer than contacts bounce, and each press that a look finds counts once. One that begins and ends between two looks is missed. `Button.step` needs two looks and would lose quick presses at this rate |
| A score, "game over" | `Screen.text`, as a thing |
| A beep | `Tone.set (speaker, if hit then 880 else 0)` before the frame: the pitch lasts until the next turn sets it. While `frame` waits for a screen that does not answer, it goes on |
| A melody beside the game | A process of its own with `Tone.melody`, as the guide has it |
| The game's state | The arguments of the loop |

## Overview

### The first game

```toml
libraries = ["button", "game", "screen"]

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

fun play (game, left, right, place, (x, y), (dx, dy), score) =
  let
    val place = if Button.down left then Int.max (place - 3, 0) else place
    val place = if Button.down right then Int.min (place + 3, 104) else place
    val ball = (x, y, round)
    val bat = (place, 60, flat)
    val hit = dy > 0 andalso Game.touch (ball, bat)
    val score = if hit then score + 1 else score
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if hit then ~1 else dy
  in
    Game.frame (game, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);
    if y < 64 then play (game, left, right, place, (x + dx, y + dy), (dx, dy), score)
    else play (game, left, right, place, (2 * Game.random (game, 63), 0), (dx, 1), 0)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  let
    val screen = Screen.create oled
    val game = Game.create screen
  in
    play (game, left, right, 52, (60, 0), (2, 1), 0)
  end
```

Nothing in it wipes, waits, or answers something that is thrown away. The program compiles with today's compiler over a probe of the two libraries.

### The four functions

| Function | What it promises |
|---|---|
| `Game.create : Screen.screen -> game` | A game on a screen. Nothing is sent. From its first frame on, the game alone draws on that screen |
| `Game.frame : game * thing list -> unit` | The glass shows the scene of these things. Then the rest of the frame's time passes, for this process alone. A message meanwhile stays in the mailbox |
| `Game.touch : thing * thing -> bool` | Whether the rectangles of the two share a dot |
| `Game.random : game * int -> int` | By chance one of so many numbers, from 0 on. A count below 1 or above 32,768 is a fault |

`type thing = int * int * Screen.picture`. A place is any place: a thing may be partly or wholly off the glass.

**Time.** The first frame ends once it is drawn. Each later one ends a thirtieth of a second after the end before it, or once it is drawn where that is later. So there are at most thirty frames a second, but for what the reading of the clock is behind (section 12), and somewhat fewer, since a wait ends a little late. A late game runs slower and never jumps, since its state moves by frames; nothing is caught up, and a late frame is followed by a whole interval. The program looks at its buttons right after a frame's end, and what it makes of them is on the glass as soon as it is drawn. A slower thing counts frames: a snake that goes on at each fourth frame still sees each press. The rate is one number of the library until a program asks for another.

**Two screens.** A program can have a game on each. Their waits run at the same time, so one loop with two frames in a turn keeps the rate as long as both are drawn within it. A screen that does not answer stops both; two that must go on apart are two processes.

**The first frame and failure.** `frame` is a plain function in the sense of section 45. The first frame starts the screen, whatever an earlier program left on it, and sends the whole glass, also where there is no thing. Where the screen does not answer, `frame` says one line, tries again each second, and then does the same as at the first frame. The game stands still meanwhile. A failure is found by the next frame that sends something, and only where the chip can tell it: a one-color chip that lost its power says so, and a color chip says nothing (section 44).

**What the game keeps.** `game` holds the last frame's things, the time of its end and the row of chance. Section 37 has a library keep nothing, and this is a stated exception to it: the three belong to the glass and the clock and not to the game that is played, and handing them on would put a value in each turn that a person only carries. The state of the play stays with the program, and what is compared and what comes next by chance stay pure functions within.

**Chance.** The numbers follow from a fixed start, from the calls, and from how many frames have passed. So a game that goes on with its frames while it waits for a press, and uses chance after it, seldom begins alike, since a person seldom presses at the same thirtieth; and one that uses chance before anybody pressed begins alike at each start. The guide says both. No clock is read, so a run with the same presses at the same frames is the same run, in the evaluator and compiled.

### What section 44 gains

| Addition | Meaning |
|---|---|
| `Screen.scene : int * int * (int * int * picture) list -> picture` | A field of so many dots across and down, black, with pictures at places in it. A dot has the color of the last picture that has a dot there that is not black, and else it is black. What lies outside the field is not shown. `Screen.colors` of a scene colors the dots that it shows, its empty ones too, and not its parts |
| `Screen.same : picture * picture -> bool` | Where it says `true`, the two show the same dots. It may say `false` of two that do, and says `true` of two texts, boxes and typed pictures that were made alike |
| `Screen.rows : screen -> int` | On how many rows a picture of this screen must begin and end: 8 on a one-color chip, 1 on a color one |

Section 44 says that nothing lays one picture over another, and lists layers under "Never in this library". What it was right to refuse stays refused: a copy of the glass, a scene that is kept, an order of drawing that a person sees, and colors that mix. A scene is a picture like any other: a value, one color for each dot, sent once in one pass. The sentence there becomes "one color, found without a frame", with `scene` as the one function that overlaps. `scene` serves a program with no game too, for a text over a picture.

Black is clear because each other rule costs a word. A clear color of its own is a fourth value in `Screen.picture`; an outline that covers is a second picture. A thing that must hide what lies under it is drawn in a color that is not quite black; a one-color glass shows that as dark. PICO-8 has the same default.

### What changed

The library keeps the last frame's list. It walks both lists together, in order. Two things are the same where place and picture are. Where the two differ, a look one place further in each list tells a thing that came or went from one that changed. Two rectangles that touch are drawn as one, so a thing that moves a little is one window; each is widened to the rows that the screen takes, and what lies in it is the scene of all things there.

**Why that is right whatever the lists are**, as long as the glass held the last scene. The pairs that were found to be the same stand in both lists in one order. A dot outside every rectangle that is drawn anew lies in no other thing, old or new. So the same things cover it in the same order, and its color is what it was. Pairing badly costs bytes and never a wrong dot. So the walk may be as simple as it is: a snake that gains a head and loses its tail draws two squares, and a wall that loses a brick draws one.

A dot is given no color but its old one or its new one, so nothing flickers. A thing that moves far, or two things of one frame, can be seen to change one after the other within that frame.

### The five games

| Game | How it is made | What it needs beyond the above |
|---|---|---|
| Pong, Breakout | Things; the wall is a list from which a brick is filtered | Nothing |
| Snake | A list of places; a head is added and a tail dropped | Nothing |
| A runner that jumps | The man stands at one column; what comes at him moves; the ground is a box | Nothing on a still ground. A landscape that scrolls is out on both chips ("Costs") |
| Tetris | The fallen rows are one picture, made anew when a piece lands; the piece is a thing | Nothing; the making of the rows was not counted |

### The other screens

- **The T-Deck.** `Game.create (Screen.st7789 ...)` is the only line that differs, beside sizes and the light behind the glass. Its keyboard tells a key that was typed and not one that is held, so a game there steers with the trackball: each step of the ball changes a level, which a look at each frame finds. A ball that is rolled fast makes more steps than looks, and some are lost.
- **The micro:bit's LEDs and a panel.** Section 44 left LED matrices apart, since each has its own way to be filled. For a game that costs a second set of functions, or a second type of thing. The proposal is to make each a screen: `Screen.grid`, over the service of `Grid.scan`, and `Screen.panel`, over a `ColorLed.strip` and its width. `Screen.show` and `Game` then work on them, and `Screen.print` on the panel; a text on 25 LEDs stays `Grid.scroll`'s. What an `Ok` says there is less than on a chip that is asked: the picture was taken by the process that scans or by the strip. Section 44 states that before either is built, and what a scan that is started again shows. A function that no program names is in no image. `Screen.grid` alone keeps its 25 bits, since `Grid` takes whole pictures. Whether to do this is the owner's (tracker `game_led_matrices_as_screens`); the rest of the section stands without it.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| After a `frame`, each dot of the glass is the scene's, where the holder's duty of section 44 is kept, the game alone draws and the chip kept its power since the last frame that sent | The first frame sends the whole glass; then "What changed" | A thing taken for the same that is not; a rectangle that is not widened to the screen's rows | The stand-in chips' memory against `Screen.dot` of the whole scene after each of many frames of things that come, go, move and overlap by chance |
| A frame whose things are all found the same sends nothing | A pair that is the same draws nothing | A picture that is compared by where it lies in memory | Counting: a frame of the same things made anew sends no byte |
| No frame is shorter than its interval by more than the clock's reading is behind, and none catches up | The next end is stated from the last | An end that is added to the last end | A run with a slow turn in its midst, over the runner's clock |
| `Screen.same` never says `true` of two that differ | It compares every part that a dot follows from | A part that is left out | Pairs of pictures that differ in one part each, against `Screen.dot` |
| A program that draws no scene pays next to nothing | The drawing of a scene is reached through `Screen.scene` alone | A case for it in each function that draws | The images of section 44's examples, before and after |

## Failure handling

- **The screen**: "Failure" above. Starting again after an error, which section 44 asks of the holder, is the library's here; that nothing else draws on the screen stays the program's.
- **A list that grows without end**, as a snake can, meets the process's heap limit and is that process's fault.
- **A width or a place past an `int`** faults as any sum does; a game keeps its things near the glass.
- **Too much for one frame** is no failure: the game runs slower.

## Security

`game` is a program's own code over `Screen`, with no device, no kind, no instruction and no rule of its own. No byte from outside is read. The work of a frame is all paid from the fuel, the heap and the stack of the process that calls. It grows with the things, with the rectangles that changed, and with the parts of pictures met on the way, where a part that is used twice counts twice: so a scene of scenes can cost far more than its size in memory says. A text or a count that comes from outside is cut to a length before it becomes a thing, as section 44 asks. `Game.random` is for play: its numbers can be foretold, and the guide says that no key or code is made with them.

## What is native

Nothing. The dearest leg of a frame is the walk over things and pieces of pictures, and the dearest game that was counted leaves four fifths of its time. A sprite unit, a kernel that draws, or a frame in a driver would each be C in every port for a time that no program lacks. What would reopen it is a measured game of the kind above that misses its thirtieth of a second on a board of section 44's table.

**The wait needs nothing new.** `Process.sleep` takes a length, and no function gives the length between two instants, but an instant can be compared with another: so `frame` sleeps long while there is time and in thousandths at the end, a few wakes in a frame. The probe sleeps in thousandths alone, so its steps are the higher ones.

## Verification

Over the stand-in chips that section 44 has, in the evaluator and compiled.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Meaning of a scene | Every dot shown is `Screen.dot`'s, for parts of every kind over one another, a dark color over a white one, black ones, scenes within scenes, a scene that `colors` colored, on both chips | A black dot that covers; an order that is turned round |
| Frames | The first invariant, over lists by chance with a fixed seed | A walk that takes a thing after a gone one for the same; a rectangle of the new place alone |
| Cost | The steps, bytes and exchanges of each row of "Costs" | A text that is drawn anew at each frame |
| Time | Thirty intervals take no less than a second and no more than a tenth over it, on the runner's clock, and a late frame is followed by a whole interval | A next end counted from the last one |
| Beginning and failure | A first frame over a lit screen full of another picture, with things and with none, leaves the scene alone; so does a wire that is cut in a frame and put back, and a loss of power that the chip tells | A first frame that sends only its things; the list that is kept over an error |
| Images | A program with no scene grows by at most 200 bytes, and a one-color game carries no drawing for a color chip | A case that names both chips |
| By hand | The first game is played on the kit's screen, on the T-Deck and, where it is built, on the LEDs | None: a person plays |

## Costs

**How known.** A probe of both libraries, written for this section and not in the tree, over the runners' stand-in chips. Its frames were held against `Screen.dot` on the one-color chip: 60 frames of up to a dozen things by chance, no dot wrong, and a seeded error found. *Counted*: steps, bytes and exchanges, as a mean over 100 frames. *Modeled*: the drawing and the game's own turn without a device, on the model of a Cortex-M0+ at 125 MHz that section 44 uses. *Computed*: the wire at nine clocks a byte, and 0.21 ms for each exchange, section 44's measured figure. No frame was timed on a board. The programs steer the bat by the ball and not by buttons, whose reading is some steps more; the waits are in the steps and not in the modeled times. The figures are means: a frame in which much changes costs more.

On the SSD1306 at 400 kHz:

| One frame of | Steps | Bytes, exchanges | Turn and drawing, modeled | Wire and exchanges, computed | Whole | Share of a thirtieth |
|---|---|---|---|---|---|---|
| Three things that stand still | 305 | 0, 0 | 0.1 ms | 0 | 0.1 ms, without its short wakes | under 1% |
| The first game: a ball, a bat, a score | 5,820 | 51, 5.5 | 2.2 ms | 2.5 ms | 4.8 ms | 14% |
| A snake of 20 that goes on | 3,978 | 36, 6 | 1.7 ms | 2.3 ms | 4.0 ms | 12% |
| A runner: a man who jumps, two things that come, the ground, a score | 6,588 | 58, 7.4 | 2.6 ms | 3.1 ms | 5.8 ms | 17% |
| Breakout with up to 32 bricks | 7,837 | 56, 6 | 3.7 ms | 2.7 ms | 6.4 ms | 19% |
| The whole glass sent each time, three things | 9,916 | 1,068, 36 | 3.6 ms | 32.5 ms | 36 ms | 108%: 27 a second |

The last row is why the library compares: sending all is the simpler library, and it misses the rate with nothing left for the game. The first frame, and a new level that is one large thing, cost about as much: one frame that is late. Many things that change at once in one place can cost more, since each rectangle is sent for itself. A landscape that scrolls would be that at each frame. At 100 kHz, where a bus cannot go faster, the wire takes four times as long, and Breakout takes about 11 ms.

On the T-Deck's screen a Breakout of 40 bricks with a ball of 8 by 8 and a bat of 48 by 6 dots takes 17,793 steps, 716 bytes and 13.7 exchanges a frame. On the model of the RP2040 that is 8.4 ms of drawing; with 0.1 ms an exchange and under half a millisecond of wire, 10 ms. The T-Deck's own processor is not modeled and no frame was timed there. A whole glass takes 0.2 to 0.6 s (section 44), so a level is built once, in sight, and a ground that scrolls is out.

LEDs, modeled for the same processor, with each dot asked of a scene of three or four things: 109 to 133 steps and 0.04 to 0.05 ms a dot. The 25 of a micro:bit are 3,322 steps and 1.3 ms for the whole picture. The 2,048 of a panel are 223,816 steps and 81 ms before they are set, so a panel is drawn whole only at the first frame, and a game there lives from what changed: a ball and a bat that move are some 20 dots, about 1 ms. A panel on which everything moves, as `examples/flames`, is no work for this library.

**Memory.** The last frame's list stays live beside the new one, some tens of bytes a thing. The first game, the snake of 20 and the runner run in a heap of 2,048 bytes, and Breakout with 32 bricks in 3,072. There is no frame and no buffer. A program that does not name `game` reserves nothing for it.

**Image.** The first game is 12,332 bytes and a whole Snake 14,352. One way to build `scene` adds a case to each function that draws, and every program with a screen grew by 1,650 to 1,710 bytes; the other hands the drawing over with the scene, and they grew by 130 to 190, while the first game grew by some 3,800, since it then carried the drawing for a color chip. The section asks for the better figure of each, and plan row L4.1 shows a way or brings the question back.

## Stages

- **First**: the additions to `Screen`, the library `game`, its page and two examples, on the one-color screen.
- **Second**: the T-Deck. **Third**, if the owner takes it: the LEDs as screens.
- **When a program asks**: another rate; a frame that also answers messages; a map of tiles; a picture turned or mirrored; a best score that is kept (section 42).
- **Never in this library**: things that move by themselves, handlers of a collision, physics, a camera, a frame for a color screen.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| Who has the loop | The program | *A function that is handed a start, a step and a picture of a state*, as `universe` has it: a line shorter, and then devices, sound, a second screen and an end each need a further argument. *Sprites that move by themselves*: state in objects, which the program must ask about its own game |
| How the screen follows | The library compares | *The program names what changed*, as `stage` has it: the trail that is forgotten. *Everything is sent*: 27 frames a second and no time left. *A copy of the glass that is compared byte by byte*: a kilobyte on one chip, impossible on the other, and every byte computed at each frame |
| Where overlap is | A picture of `Screen` | *In `game`, by `Screen.dot`*: some hundred steps for each dot. *In `game`, over functions of `Screen` that put bytes*: a chip's order of bits in a library's signature |
| Overlap of two things | Rectangles | *Dots that are both lit*: dearer, seldom wanted at these sizes, and a program can ask `Screen.dot` |
| Just pressed | The program keeps what it found | *A function with a memory for each button*: the game would hold the buttons, and there would be two ways to ask one |
| One call or two | `frame` shows and waits | *A `show` and a `wait`*: the forgotten second call is a game that runs at the speed of its wire |
| Chance | In `game`, stirred by frames | *A library `random` with a state that is handed on*: one more value in each turn. *A source in the chip*: a new operation in every port. It is the better start for the same function when there is one (tracker `game_chance_source`) |

## Risks and open questions

1. **No frame was timed on a board.** The model held within four in a hundred for section 44's pictures, and the margin is five times. Plan row L4.3 measures. The probe's record is not filed yet (tracker `game_frames_unmeasured`).
2. **Drawing on the color chip was counted and not compared dot by dot.** The first test of "Verification" does.
3. **The two costs of the image** ("Costs") were each met by one probe and not both by one.
4. **The bounce of a button at a look each thirtieth** is taken to be over within that time, as Arduboy2 takes it [D7]. A worse button gives a press twice.
5. **The names, the LEDs and chance** wait for the owner (the three tracker items above).
