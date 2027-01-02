# 50 The first games: six, each on a part that a person has

## Decisions every reader needs

- **Six games come with the first release.** Each is a program of `examples/` that a newcomer reads to the end, and each is proven on one real part: *Gaps* and *Rocks* and *Bends* on a Pico with the kit's small screen, *Snake* and *Roll* on the micro:bit's 25 LEDs, and *Wall* on the T-Deck's color screen. *Bends* has a second form in color on a panel of 64 by 32 LEDs, whose board is experimental in the first release, so that form follows it.
- **Each is drawn as our own, and has a name of its own.** No program, page or document of the project carries a character, a level, a graphic or a sound of a game that exists. A page may name an old game where that helps a reader to find or to picture ours, as in "an Asteroids-style game" (the owner, 1 January 2027), and never as if ours were that game. The example itself keeps the name that is ours.
- **A picture of lines is a picture of dots.** `Screen.lines (width, height, paths)` makes, once, the kind of picture that `Screen.picture` makes from typed rows. A ship that turns is sixteen such pictures of turned points. A rock is a path that closes. A road that bends is two paths with a point for each row. No kind of picture is added and nothing is drawn while a picture is sent, so a program that names no line has no byte and no step of it.
- **A short tune beside the play is a row of pitches, one for each frame.** `Tone.next (speaker, pitches)` sounds the first and gives back the rest. The game keeps the rest with its state, so no second process, no message and no clock of the library's own is needed.
- **Nothing here is a game's alone**, so there is still no library `game` (section 46, "Where each part lives"). A line serves a clock's hand and a gauge's needle, and a row of pitches serves any loop with a beat.
- **The two dearest games keep their rate on the kit's screen, by the model.** The racer with 24 rows of road returns thirty frames a second and with 32 rows twenty-seven. The ship among rocks returns thirty with eleven rocks adrift. No frame was timed on a board ("Costs").
- **A list of things keeps its order from one frame to the next.** The same rocks in the opposite order cost the probe twice the steps and twice the bytes, and it fell to eighteen frames a second; they cost `examples/rocks` a quarter more. Each game's counting test holds its figure, and the guide's page says it.
- **A picture turned or mirrored is shown here and waits.** None of the six needs it: the ship turns by its points.
- **Three parts lack something general that a game brings out**: the micro:bit has no sound and its motion sensor no library, and the T-Deck's speaker is section 49's, by which *Wall* sounds. Each is its own row of the plan, and no game hides it.

The list, the names and the two functions are the owner's decisions of 30 December 2026.

## Context and requirements

The owner, on 30 December 2026, of the first public release: "I would add games to the initial list -- let's implement some cool classic ones [a racer and a ship among rocks are named] -- come up with a good list of cool games that use minimal keys/kbd". And earlier, of where their parts belong: "If we do make a game lib, it should be for things that are only game specific like a game engine" (section 46). The first release is for hobbyists, and a first program is plain, so a game is also a text that a newcomer reads.

**The parts.**

| Part | Screen | Keys | Sound | What moving a picture costs |
|---|---|---|---|---|
| A Pico with the kit's screen | 128 by 64 dots of one color, an SSD1306 on I2C at 400 kHz | Two to four buttons, wired | A buzzer on a PWM pin, by `Tone` | 22.5 microseconds for each byte on the wire and 0.21 ms for each exchange (section 44, "Costs"). The whole glass is 1,024 bytes in 36 exchanges, 32 to 41 ms: thirty-one frames a second at the best, with nothing left |
| An Interstate 75 W with a panel | 64 by 32 color LEDs | The board's buttons `A` and `B` (section 35) | None on the board | The picture lies in memory and each dot is one `ColorLed.set` (section 34) |
| A micro:bit V2 | 5 by 5 LEDs | `A` and `B`; a motion sensor | A speaker, which no program reaches (tracker `microbit_waves_and_analog`) | 25 dots, handed whole to the process that scans (section 46) |
| A T-Deck | 320 by 240 dots of color, an ST7789 on SPI | A trackball; a keyboard that tells a key typed and none held (section 46) | A speaker on I2S, which is section 49's | A whole glass is 0.1 s and more, so only small parts move (section 46, "Costs") |

**What a game must give**, in the owner's words and the first release's: fun within a minute; few keys; a program short enough to read; its rate on the part it is shown on; and no need of the library that a second kind of program would not call.

**What the figures rest on.** Section 46's counted frames and section 44's measured exchanges. A fire on the panel, whose steps were counted and whose cycles were measured on a Cortex-M33 (`records:measurements/2026-12-26-flames-for-a-panel.md@e4541ba`). And a probe written for this section, over the stand-in chip of the runners and the model of a Cortex-M0+ that section 44 uses ("Costs"). Section 16's rule holds for every figure: a time is one board's, labeled, and none is a promise shared by all.

## The candidates

Sixteen, in the order of delight for effort. Steps and bytes are for one frame on the kit's screen unless the row names another part. *Counted* figures are section 46's, the probe's or the example's own; the others are estimates from them, and are marked so.

| | Kind, and a name of our own | Fun within a minute | Keys | What changes in a frame | Bytes on the wire | Steps | Sound | Lines of program | Parts |
|---|---|---|---|---|---|---|---|---|---|
| 1 | A flier that must pass through gaps in walls that come at it. *Gaps* | One key, a fall at once, and one more try | 1 | The flier and two walls, two dots each | 169, counted ("Costs") | 9,332, counted | A beep at a gap, a fall of pitches at the end | 61 | Kit; panel |
| 2 | A snake that grows as it eats. *Snake* | Everybody knows it; the 25 LEDs are enough | 2: turn left, turn right | A head comes and a tail goes | 36, counted (section 46); none on LEDs | 4,342, counted; 2,544 for the 25 LEDs with the process that lights them, counted | A beep for each bite | 45 | micro:bit; kit; panel |
| 3 | A bat, a ball and a wall of bricks. *Wall* | A wall to break, in color | 2, or the trackball | The ball, the bat, at times a brick | 56, counted; 394 on the T-Deck ("Costs") | 7,837, counted; 10,157 on the T-Deck | A pop for each brick, a click at the bat and a tick at a side, a tune for a lost ball and for a broken wall | 109 | T-Deck; kit; panel |
| 4 | A runner who jumps what comes at him. *Hop* | One key and a score that climbs | 1 | The runner, two things that come | 58, counted | 6,588, counted | A beep for a jump | 40 | Kit |
| 5 | Two bats and a ball, for two people. *Rally* | Two people at one board | 4, two each | The ball and two bats | About 60, estimated from the first game's 51 | About 6,000, estimated | A beep at each bat | 40 | Kit |
| 6 | Who presses first when the LEDs light. *Quick* | A duel in ten seconds | 2, one each | All 25 LEDs, once | None | Under 3,500, estimated | None needed | 25 | micro:bit |
| 7 | A marble that is rolled by tilting the board to where a light waits. *Roll* | The board itself is the handle | None: the motion sensor | All 25 LEDs | None | 1,160 and one reading of the sensor, counted | A beep at the light, once the board has sound | 35, and the sensor's library | micro:bit |
| 8 | A racer whose road runs to the horizon and bends. *Bends* | Speed, on a glass of one color | 2 | Every row of the road | 421 to 553, counted by the probe; none on the panel | 31,642 to 37,581, counted; 8,963 on the panel | A hum that rises with the speed | 70 | Kit; panel |
| 9 | A ship among rocks: it turns, pushes and shoots, and a rock that is hit breaks in two. *Rocks* | A ship that turns and drifts | 4 | The ship, the shots, the rocks | 120, counted; 187 with eleven rocks ("Costs") | 13,184, counted; 29,377 with eleven rocks | A beep for a shot, a low one for a rock | 121 | Kit; T-Deck |
| 10 | A row of lights and tones that grows and must be repeated. *Echo* | The sound is the game | 4 | One of four fields | Under 100 at a change, estimated | About 1,000, estimated | Four pitches | 40 | Kit with four buttons |
| 11 | Ranks of raiders that march down on a gun. *Ranks* | A march that quickens | 3 | The ranks as one picture, twice a second; a shot; the gun | About 400 at a step of the ranks, estimated | About 15,000 at such a step, estimated | A beat that quickens | 90 | Kit |
| 12 | A craft that must be set down softly on a ground of lines. *Set Down* | A push against a fall | 3 | The craft | About 40, estimated | About 5,000, estimated | A hum while it pushes | 60 | Kit |
| 13 | A flier in a cave that scrolls. *Cave* | A cave that never ends | 1 | The whole glass | 1,024 on the kit, which leaves no time (section 46, "Costs"); none on the panel | About 20,000 on the panel, estimated | A hum | 45 | Panel alone |
| 14 | Blocks that fall and fill rows. *Rows* | Known to all | 3 or 4 | The piece; the fallen rows when a piece lands | 40 to 150, estimated; the making of the rows was not counted (section 46) | Not counted | A beep for a row | 100 | Kit; panel |
| 15 | Lanes of traffic to cross. *Cross* | Near misses | 4 | Eight to ten things in each frame | 300 to 400, estimated | About 25,000, estimated | A beep for a crossing | 80 | Kit |
| 16 | A maze with dots to eat and chasers. *Chase* | The most play | 4 | Five things; the maze stands | About 100, estimated | About 12,000, estimated | A beat | 150 | Kit; T-Deck |

The first seven need nothing that sections 44 and 46 do not have. The racer and the ship are in the middle because each needs a picture of lines, and they are in the release because the owner named their kinds and because they are the two that put the design at risk.

## The six

This section is the list of the games: each example that moves things on a screen and leaves something to chance is named here, and each that is named here is in `examples/` and on the guide's page, by the same name and with a picture ("Verification", "The list").

| Game | Its example | Part and keys | How it plays | What it needs beyond sections 44 and 46 |
|---|---|---|---|---|
| *Gaps* | `examples/gaps` | The kit's screen, one button, the buzzer | The flier falls, and a press lifts it. Walls come from the right, each with a gap, and the score is the walls passed. | Nothing |
| *Snake* | `examples/snake_leds`; `examples/snake` on the kit's screen with two buttons | The micro:bit, `A` and `B` | The snake goes on by itself. `A` turns it left and `B` right, a bite makes it longer, and it ends at its own tail. The apple blinks, since an LED has one color. | `Screen.grid` (plan row L4.5) |
| *Wall* | `examples/wall` | The T-Deck, the trackball | The ball brings down a wall of forty colored bricks. The bat follows the ball of the board, and where a ball strikes it says which way that ball goes on. A ball that passes the bat is lost, and a game has three. | Nothing: the first game of section 46 with a wall |
| *Rocks* | `examples/rocks` | The kit's screen, four buttons, the buzzer | The ship turns left and right, pushes, drifts on, and shoots. A rock that is hit breaks into two smaller ones, and a wave ends when none is left. The next one is faster. | `Screen.lines`; `Tone.next` |
| *Bends* | `examples/bends`, on the kit's screen | The kit's screen, two buttons, the buzzer; in color on the panel with the board's `A` and `B` | The road runs to the horizon and bends. The car drifts to the outside of a bend, the two buttons steer against it, and the score is the way made before a car ahead is hit. | `Screen.lines` on the kit's screen; nothing on the panel |
| *Roll* | `examples/roll` | The micro:bit, tilted | One LED is the marble, and it rolls to the edge that is lowest. Another LED waits, and each time the marble reaches it the next one must be reached sooner. | The motion sensor as a library, `lsm303agr` (section 37) |

*Quick* is the one to take in *Roll*'s place if the sensor's library is not wanted for the release: it needs the LEDs and the two buttons alone. *Hop* and *Rally* need nothing either, and are the next two.

The first game of section 46, a ball that a bat keeps in the air, stays the guide's first: `examples/catch` is what the page builds up to. It is on the page's list and is none of the six.

## The additions

### A picture of lines

```sml
(* A ship that points up, in a picture of 9 by 9 dots. *)
val ship = Screen.lines (9, 9, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])
```

`Screen.lines : int * int * (int * int) list list -> picture` takes a width, a height and paths. A path is a list of points, and the picture has a white dot wherever a straight line from a point to the next one passes, both ends among them, on black. That is all of it:

| Argument | Answer |
|---|---|
| A path of one point | A dot |
| A path of no point, and no path | Nothing: a black picture |
| A point outside the picture | The line is drawn as far as the picture reaches, and nothing wraps |
| A negative width or height | 0, as `Screen.box` has it |

Of the dots beside a line, the nearest is white, and of two as near, the lower one or the one to the right. That is a rule of the place alone, so a line has the same dots from either end. A line has a dot for each place along its longer side, and only the places inside the picture are gone through, so a point far outside costs nothing.

What it gives is a picture of dots, the same that `Screen.picture` gives, so every rule of section 44 holds of it with no word added: `Screen.dot` answers for it, `Screen.colors` gives it an ink and a paper, a one-color glass takes it on rows of eight, and in a frame its black is clear, so a ship lies over a rock.

**The ship turns by its points**, and the program has its sixteen pictures from its start on:

```sml
(* Sixteen headings, a sixteenth of a turn apart: the sine of each, times 256. *)
val sines = Vector.fromList [0, 98, 181, 237, 256, 237, 181, 98, 0, ~98, ~181, ~237, ~256, ~237, ~181, ~98]
fun sine heading = Vector.sub (sines, heading mod 16)
fun cosine heading = sine (heading + 4)

(* A point turned by a heading about the middle of the picture. *)
fun turn heading (x, y) =
  ( 4 + (x * cosine heading - y * sine heading + 128) div 256
  , 4 + (x * sine heading + y * cosine heading + 128) div 256 )

val ships = Vector.tabulate (16, fn heading =>
  Screen.lines (9, 9, [List.map (turn heading) [(0, ~4), (3, 3), (0, 1), (~3, 3), (0, ~4)]]))
```

In the frame the ship is the thing `(x - 4, y - 4, Vector.sub (ships, heading))`. A rock is the same with eight corners. Nothing is computed for a line while the game runs.

**The road is drawn by rows**, anew in each frame, with a point of each edge for each row below the horizon:

```sml
(* In a row, the middle of the road, which a bend moves more the farther the row lies, and
   half of the road's width. *)
fun middle (bend, row) = 64 + bend * (31 - row) * (31 - row) div 80
fun half row = 3 + 2 * row

fun road bend =
  let fun edge side = List.tabulate (32, fn row => (middle (bend, row) + side * half row, row))
  in Screen.lines (128, 32, [edge ~1, edge 1]) end
```

The road is the thing `(0, 32, road bend)`, the cars ahead and the player's car are things over it, and `Screen.frame` sends the rows that changed. The marks of the road's middle are more paths of the same picture. The bend is so slight from row to row that the example gives an edge points in eight rows alone, with straight lines between them: no dot is more than one place off, for 2,300 steps less a frame.

Section 44 has words for a road by rows already: a row is boxes beside each other, one dot high, and the road is the rows above each other. On a color glass that is the way ("The road on a color glass"). On the one-color glass each byte is eight rows of a column, so every byte of the road is joined from eight pictures: the probe's road of such rows took 258,502 steps and 123 ms of drawing a frame, seven frames a second with its wire. The same road as lines takes 20 ms.

**Why a maker and not a kind.** A picture that kept its paths and drew them while it is sent would be a seventh kind in every function that puts a picture, on both chips. Section 46 counted what a case in each of those functions cost every program with a screen, for things over one another: 1,650 to 1,710 bytes of image. A maker is reached by the program that names it and by no other (section 37, "Unused code is never emitted").

**It is a function that a top-level value may call**, as `Screen.picture` is: `val ship = Screen.lines (...)` is how a person writes it. The build then makes the picture, and the image has its bytes alone, as it has those of a typed one. Build-time evaluation refuses an array (section 4), so the maker has none. It keeps the bytes that have a white dot in a list, in their order, open at the byte of the last dot. A line goes from dot to dot, so in a picture of a few outlines the next byte is a step or two from there, and nothing is sorted; the black between is copied in whole pieces at the end. For a road, which a game makes in each frame, that is less work than an array and less heap. For a ship, which is made once, it is somewhat more work, and for a picture full of lines much more ("Costs", "The makers").

**Who else uses it**: a clock's hand, a gauge's needle, a graph of lines in the place of columns, an arrow.

### A row of pitches beside the play

```sml
val point = [988, 1319, 1319, 1319]        (* a pitch for each frame *)

fun play (screen, speaker, ball, score, sound) =
  let
    val hit = ...
    val sound = Tone.next (speaker, if hit then point else sound)
  in
    Screen.frame (screen, things);
    play (screen, speaker, ball', score', sound)
  end
```

`Tone.next : Pwm.output * int list -> int list` sets the first pitch of the row, as `Tone.set` does, and gives the rest. Of an empty row it sets silence and gives the empty row, so a tune ends by itself and a game that has none to play calls it all the same. The beat is the caller's: a frame is a thirtieth of a second, so `point` above lasts 133 ms. It is section 37's shape: what is remembered, the rest of the row, is the program's state, and the library keeps nothing.

Without it a game has a beep, which is `Tone.set` before the frame (section 46). A tune beside the play would be a process of its own with `Tone.melody`, a message and a second entry of the project file. That is right for music that goes on, and too much for three notes at a point.

Where a board has section 49's speaker, `Sound.start (speaker, sound)` begins a described or recorded sound and returns, which is the same need met with more: a sound is not tied to the frames, and the game keeps nothing of it. *Wall* does so. `Tone.next` is for the buzzer on a PWM pin that the kit has.

### A picture turned or mirrored

```sml
val leaning = Screen.picture ["0001111000", "0011111110", "0111001111", "1111111111"]
val leaningLeft = Screen.mirrored leaning
val arrows = Vector.tabulate (4, fn quarters => Screen.turned (quarters, arrow))
```

`Screen.mirrored : picture -> picture` is the picture as a mirror at its side shows it, and `Screen.turned : int * picture -> picture` is the picture turned by so many quarters to the right. Each is a maker too: it gives a picture of the kinds that are there.

**They wait until a program asks.** Of the six games none needs either. The ship turns by its points, and the pieces of *Rows* would turn by the places of their four blocks. What a program without them does is type the second picture, four or eight rows more. Section 46 lists them among what comes "when a program asks", and this section leaves them there.

### The road on a color glass

Nothing is added. On the panel each dot is a `ColorLed.set`, and a row of the road is five runs of one color: grass, the striped edge, the road, the edge, grass. The program's own loop sets a run, eight lines, as `examples/flames` sets its fire. Once a panel is a screen (plan row L4.5), a row is also `Screen.beside` of five boxes one dot high, since a color glass takes every place (section 44). Which of the two the example uses is decided by the figures of L4.5.

### What a program that uses none of this pays

Nothing: no byte of image, no step and no word of memory. Each addition is a function that only its caller reaches, none adds a kind, a field or a case, and the test "Images" below holds it byte for byte. What a program that uses one pays is under "Costs".

## What the games bring out

Three things are general, are no part of a game, and are each a row of the plan.

- **A list of things keeps its order.** `Screen.frame` walks the kept list and the new one together (section 46, "What changed"), and it is right whatever their order. But a list that is turned round at each frame pairs every thing with another one, and both rectangles of each pair are drawn. A fold that puts each rock in front of the ones before it does that without a word of the program saying so. The guide's page says it, and each game's counting test would catch it.
- **The micro:bit's motion sensor is a part**, and so a library by section 37's table: `lsm303agr`, which `examples/marble` reads as well.
- **One speaker is out of reach.** The micro:bit's waits for its PWM outputs (tracker `microbit_waves_and_analog`). *Snake* and *Roll* are silent until then, and their pages say so.

A ship or a rock that leaves the glass at one edge is cut there, and is at the other edge once its middle is past the first. So the middle of each is always on the glass, and nothing is hit out of sight. Showing both halves is a second thing in the list, which the program adds if it wants it.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| Each dot of a picture of lines is white exactly where a line of a path passes, and `Screen.dot` says so | The maker lights the dots of each line and gives a picture of dots, whose meaning is section 44's | A line that leaves out its last point; a point outside that wraps into another row | "Lines" |
| A program that names none of the additions has the image that it had | Each is a function of the library with no kind, field or case of its own | A case for lines in a function that puts a picture | "Images" |
| After the last pitch of a row the speaker is silent | `Tone.next` of an empty row sets silence | A last pitch that is left sounding | "A row of pitches" |
| A game shows what its state says, at each frame | Section 46's first invariant; the game adds only things | A thing that the game forgets to hand over | Each game's scripted play |

## Failure handling

- **The screen**: section 46's. A game that calls `Screen.frame` says one line where the screen does not answer and tries again each second, and stands still meanwhile.
- **Too much for a frame** is no failure: the game runs slower and never jumps (section 46, "Time"). *Bends* with 32 rows of road does, at 27 frames a second by the model.
- **A list that grows without end**, of rocks or of shots, meets the process's heap limit and is that process's fault. Each game bounds its lists: a shot has a life, and a rock of the smallest size breaks into none.
- **A width or a height of lines past what a picture may have** is a fault, an overflow or the heap's limit, since the picture's bytes are made; a box has none and never faults for its size. A top-level picture then stops the build (section 4). So may a line between points more than 46,000 dots apart, whose sides multiplied are past an `int`, or with a point at an end of the `int`s.
- **A pitch outside 20 to 20,000** is held to it, and 0 or less is a rest, as `Tone.set` has it.

## Security

Nothing is added to the base: no kind, no instruction, no entry of a board's table and nothing in an image. The additions are a library's own code, paid from the fuel, the heap and the stack of the process that calls. A picture of lines is as large as its width and height say, and a line is gone through for as many places as the picture has along it, so a size that comes from outside is cut before it is handed over, as section 44 asks of a text: it bounds the memory and the work.

## Verification

Each game's proof has two halves: a scripted play over the runner's stand-in chip, whose glass is compared with a picture, and then a person with the real part. The desk of the end-to-end tests builds and runs each example as it does the others (`compiler/test/end_to_end/desk.rb`); for a game it states the presses, by look, and reads the stand-in's memory as a picture.

| Test | Passes when | Seeded fault that must fail it |
|---|---|---|
| Lines | Every dot of `Screen.lines`, by `Screen.dot`, is that of a rule for one dot that walks no line, for paths by chance with a fixed start: points outside, paths of one point and of none, lines of each slope and direction; on the stand-in's glass too, shown and in a frame under another thing | A line without its last point; a point outside that lights the next row of eight |
| Lines at the top level | A program whose ship is a top-level value builds, and its image holds the picture's bytes and no code of lines | A maker that the build-time evaluation refuses |
| A row of pitches | Over the runner's PWM output: the pitches of a row are set in order, one for each call, and silence follows the last; a row replaced in its midst goes on with the new one | A last pitch that is not followed by silence |
| Images | A program of section 44's or 46's examples has the same image, byte for byte, with the additions in the library and without them. A program that names `Screen.lines` grows by no more than the figure of "Costs" | A case for lines in `put`; a font that a program of lines carries |
| Each of the six, scripted | The example is built and run on the desk with its presses. After stated frames the glass, or the 25 LEDs, or the panel's colors, is a committed picture; the score that the play must reach is on it; the pitches that the play must sound were set, and of *Wall* each brick that goes has its pop, and no frame waits for a sound | One change of the program that a player would notice, a different one for each game: a gap that does not move, a snake that does not grow, a ball that passes through a brick, a rock that does not break, a road that does not bend, a marble that rolls uphill |
| The list | Each example named in "The six" is in `examples/`; each example that calls `Screen.frame` and `Random` is named there, and one that only moves a thing, as a dot by a stick, is no game; the guide's page lists the same ones by the same names, each with the committed picture of its scripted play, drawn as the build draws it | An example that the list lacks; a name in the list that has no example; a dot of a picture that the game does not draw |
| Each of the six, counted | The steps, bytes and exchanges of a frame of the scripted play stay under the game's figure of "Costs" | The list of things turned round at each frame |
| Each of the six, by hand | A person plays for a minute on the real part and says that it answers the keys; the time of a frame is taken on the board and goes to the records repository and to "Costs" | None: a person plays |

## Costs

**How the figures are known.** A probe written for this section and not in the tree: the tree's library `screen` with three stand-ins, a `frame` and an `overlap` after section 46's and the makers of "The additions", and three programs that play by themselves. *Counted*: steps, bytes and exchanges on the runners' stand-in chip, as a mean over the frames named, with the compiler of the tree. *Modeled*: the cycles of the turn and the drawing with no device, on the model of a Cortex-M0+ at 125 MHz that section 44 uses, which there held within four in a hundred of a board. The model ran the same programs as an earlier build of the compiler made them, whose steps are within 5% of the counted ones, and 19% above them for the panel's program, so its times err to the slow side. *Computed*: the wire at nine clocks a byte, and 0.21 ms for each exchange. No frame was timed on a board, and the stand-in `frame` is not the library's: it asks a one-color chip whether it is lit once for each rectangle, where one question a frame would do, and it does not wait. The figures are means, and the probe's record is not filed (tracker `first_games_probe_unfiled`).

**The racer on the kit's screen**, frames 20 to 150 of a road with every bend, two cars ahead, the player's car and a score:

| Rows of road | Steps | Bytes, exchanges | Turn and drawing, modeled | Wire and exchanges, computed | Whole | Frames a second |
|---|---|---|---|---|---|---|
| 32, the lower half of the glass | 37,581 | 553, 20.8 | 20.0 ms | 16.8 ms | 36.8 ms | 27 |
| 24 | 31,642 | 421, 16.7 | 16.5 ms | 13.0 ms | 29.5 ms | 30, with a tenth left |
| 16 | 25,393 | 286, 12.4 | 12.7 ms | 9.0 ms | 21.7 ms | 30, with a third left |

The dearest leg is the making of the road: 21,426 steps and 11.4 ms for 32 rows, of which a part is the bytes made from a list. Then comes the wire, since the road changes in every row. *Bends* is shown with 24 rows; with 32 it is the same game somewhat slower, and never under twenty. The road of 32 rows as boxes one dot high, with no line, is 258,502 steps, the same 553 bytes, 123 ms modeled and 140 ms whole: seven a second.

**The ship among rocks on the kit's screen**, with a score, shots of two dots and rocks of 17, 11 and 7 dots across:

| Play | Steps | Bytes, exchanges | Turn and drawing, modeled | Wire and exchanges, computed | Whole | Share of a thirtieth |
|---|---|---|---|---|---|---|
| A wave of three slow rocks; seven adrift at the end; a shot each 12 frames | 17,309 | 146, 18.2 | 7.9 ms | 7.1 ms | 15.0 ms | 45% |
| The first frames of a wave of four fast rocks | 24,113 | 235, 22.4 | 11.0 ms | 10.0 ms | 21.0 ms | 63% |
| Eleven rocks adrift; a shot each 9 frames | 30,035 | 263, 30.2 | 13.9 ms | 12.3 ms | 26.1 ms | 78% |
| The same, with the list of rocks turned round at each frame | 62,667 | 589, 64.0 | 28.9 ms | 26.7 ms | 55.6 ms | 167%: 18 a second |

About a third of the exchanges are the stand-in's question for each rectangle, 15 to 20 a frame, which one question a frame would bring to one.

**The racer on the panel**, 20 rows of road in color below a sky that stands: 8,963 steps a frame and about 1,340 dots set, counted, with an array in the panel's place. The model gives 0.53 million cycles for the computing on a Cortex-M0+. *Estimated* for the panel's Cortex-M33 at 150 MHz, by the ratios and the cost of a `ColorLed.set` of the record of the fire: 0.24 to 0.28 million cycles of computing and 0.43 to 0.56 million for the dots, 4.5 to 5.6 ms a frame, a sixth of a thirtieth of a second. Nothing of it was run on an M33.

**The makers.** *Counted* on the library, each the most that the counting tests allow (`app_differential.ml`): a road of 32 rows as above, with its points, 15,900 steps; a ship of four lines in 9 by 9 dots, 1,950; a rock of eight lines in 17 by 17, 3,900; a line between points 40,000 dots apart in 8 by 8, 650. A dot far from the last one passes every lit byte between them, so what is dear is a picture full of lines: a grid of eight level and ten upright lines on the whole glass is 325,000 steps, where a maker with an array takes 64,000, and 200 single dots by chance are 112,000 against 26,000 (tracker `lines_of_many_dots`). For the road a maker with an array, as the probe's, takes 18,400, for the ship 1,200 and for the rock 2,600. The road is dearer with it since it puts each of the 512 bytes in a list; a heap of 6,144 bytes does not hold what that needs, and the library's makes the road in 3,072. *Modeled* on the Cortex-M0+, for the probe's makers: a ship of four lines in 9 by 9 dots, 1,208 steps and 0.52 ms, so sixteen headings take 8 ms at the start; a rock of eight lines in 17 by 17, 2,750 steps and 1.3 ms; a picture of 16 by 8 dots mirrored or turned dot by dot, 11,240 steps and 4.5 ms.

**Memory.** The ship among rocks runs in a heap of 3,072 bytes with eleven rocks. The probe's racer runs in 8,192 and not in 6,144, since its maker puts the road's 512 bytes through a list in each frame, which the library's does not. A program that makes a picture of lines when it runs is at the most 1,600 bytes of image larger than the same with a box; one whose pictures of lines are top-level values has their bytes and no more. In the probe a program was 656 bytes larger with a picture of lines and one with a mirrored picture 444 larger than with a typed one; the racer's image was 14,720 bytes and the rocks' 16,596, with the stand-in `frame` in each.

***Roll*** has for its bound section 46's figure for 25 LEDs on which everything moves, 3,873 steps.

***Snake*** on the kit's screen has section 46's figures: a snake of 20 takes 13% of a thirtieth. On the micro:bit, `examples/snake_leds` itself in 78 frames of its scripted play, with a snake of three to six: 2,544 steps a frame, counted, of which the process that lights the rows takes 1,180. Most frames change nothing, and an apple that comes or goes is one LED. No frame of either was timed on a board.

***Gaps***, `examples/gaps` itself in its scripted play of 340 frames, the prints behind four games among them: 9,332 steps, 169 bytes and 13.4 exchanges a frame, counted. The wire and the exchanges are 6.6 ms, computed. The turn and the drawing were not modeled; at a snake's milliseconds for a step (section 46) they are some 4.6 ms, estimated, so a frame takes about a third of a thirtieth of a second. No frame of it was timed on a board.

***Rocks***, `examples/rocks` itself in its scripted play of 469 frames, the print behind the first game among them: 13,184 steps, 120 bytes and 10.8 exchanges a frame, counted. A wave is three rocks, so at the most twelve are adrift. With eleven in the first wave, all in motion, and a shot each nine frames, a frame takes 29,377 steps, 187 bytes and 21.9 exchanges, counted: 2% fewer steps than the probe's, and over a quarter fewer bytes and exchanges. The rocks are faster in each wave, and what moves further costs more, as each shot in flight does. At the probe's milliseconds for a step, estimated, eleven rocks take at the most

| | A shot each 9 frames | A shot each 4 frames |
|---|---|---|
| First wave | 23 ms | 26 ms |
| Fourth wave | | 34 ms |
| Sixth wave | 30 ms | 35 ms |

A frame has 33 ms, so whoever shoots seven times a second among eleven fast rocks sees the game run a twentieth slower (tracker `rocks_past_a_thirtieth`). The game's own rules are 2,800 of the steps, and the rest is `Screen.frame`. With the list of rocks turned round at each frame the eleven of the first wave take 36,717 steps and 231 bytes: a quarter more, where the probe's took twice as much. The game runs in a heap of 3,072 bytes with twelve rocks and a press in every second frame, the fastest that it can tell apart, and its image is 22,760 bytes. No frame of it was timed on a board.

***Bends***, `examples/bends` itself in its scripted play of 753 frames with 24 rows of road, two crashes and a stand on the grass among them: 29,198 steps, 373 bytes and 14.2 exchanges a frame, counted. From frame 30 to frame 488, where the car only drives, a frame is 30,768 steps, 412 bytes and 15.7 exchanges, fewer steps and fewer bytes than the probe's. At the probe's milliseconds for a step that is 16.0 ms of turn and drawing, estimated, and 12.6 ms of wire and exchanges, computed: 28.6 ms, thirty frames a second with a seventh left. With 32 rows a frame from 30 to 279 is 32,156 steps, 543 bytes and 19.5 exchanges, 33.1 ms by the same reckoning, thirty a second with nothing left. No car ahead is drawn above the horizon, since its rectangle would join eight more rows of the glass to the road's. The game with 24 rows runs in a heap of 3,072 bytes, and its image is 22,308 bytes. No frame of it was timed on a board.

***Wall***, `examples/wall` itself in 445 frames of its scripted play, behind the first frame and before any print: 10,157 steps, 394 bytes and 7.7 exchanges a frame, counted. That is within section 46's figure for forty bricks, 15,880 steps, 719 bytes and 13.6 exchanges, where the bat moves in every frame; here it stands still in most. At that section's milliseconds for a step and an exchange it is some 6 ms on the model of the RP2040, estimated; the T-Deck's own processor is not modeled, and no frame with a sound was timed there. Its sounds are 116 of the steps. A frame with a pop has 3,800 to 5,300 steps for it, one with the bat's click 1,000, and the one in which the wall is broken and its tune begins is 26,577 in all: 9.8 ms at the 2.7 million steps a second of section 46's model of an RP2040, computed, of the 33 that a frame has. The dearest found in the scripted play is a pop's, 29,514. The wall is sent once, in the first frame of a game, which is the whole glass (section 44); a frame behind it sends what moved, and a brick where one goes.

***Roll***, `examples/roll` itself in 97 frames of its scripted play: 1,160 steps, one reading of the sensor (a byte sent and 14 back) and one message to the process that lights the LEDs, counted. That process takes 1,150 steps in the time of a frame, whatever is shown. No frame was timed on a board.

## Stages

- **First**, what needs nothing new: *Gaps* on the kit's screen, *Snake* on the micro:bit, *Wall* on the T-Deck, and, once its board is supported, *Bends* on the panel.
- **Then** `Screen.lines` and `Tone.next`, and with them *Rocks* and *Bends* on the kit's screen.
- **Then** the motion sensor's library and *Roll*.
- **When a program asks**: `Screen.mirrored` and `Screen.turned`; a sound on the micro:bit; the next games of the table, *Hop* and *Rally* first.

## Alternatives considered

| Question | Decision | What lost, and why |
|---|---|---|
| A game with a form for each of two parts | Two programs, each a project in a directory of its own, as `examples/snake` and `examples/snake_leds`: a reader sees the whole game for the part that he has, and runs it where it lies | *One program with two project files*: `smlm run` refuses a directory with two of them, no key names a program, and `Services.screen` is no name where no process has it. *The rules in a library that both use*: they are twenty lines, which a reader would have to find in a second file, and the sizes of the glass would be handed through every one of them |
| How a line reaches the glass | A maker of a picture of dots, from paths | *A kind of picture that keeps its paths*: a case in every function that puts, for every program with a screen. *A picture from a function of the place*, which section 44 names: 88 steps a dot in the probe, so the road's 4,096 dots are over a hundred milliseconds; it is right for a picture made once and is what the probe's `mirrored` is made of. *One line a picture*: a ship of four things whose rectangles lie over one another, each drawn for itself. *A frame that draws lines itself*: drawing in `frame`, which section 46 keeps to laying pictures over one another |
| How the maker keeps the dots | In a list of the bytes that are lit, open at the last one | *An array of the picture's bytes*: build-time evaluation refuses it, and for the road, the one picture that a game makes in each frame, it takes more steps and more heap. For the ship and the rock it takes two thirds of the steps, and for a picture full of lines a fifth ("The makers"). *A section 4 that admits an array which the call that made it drops*: a rule more in the language, for a maker that is slower where a game makes a picture in each frame. *Two makers, one for the build*: a fact in two places |
| Who turns the ship | The program turns its points, once, with a table of sixteen sines | *A picture that is turned by any angle*: dots of a turned picture fall between dots, and a ship of lines would break up. *`Math.sin`*: it is there, at `real`; the table is one line and whole numbers |
| How the road is drawn | Two paths, a point for each row | *Rows of boxes one dot high on the one-color glass*, which need no new word: seven frames a second in the probe, since each byte of the glass is joined from eight rows ("A picture of lines"). *A road of ready pictures, one for each bend*: some 400 bytes each, and the marks of the middle still move |
| Where the racer is shown | On the kit's screen, and in color on the panel | *The panel alone*: fewer people have one, and the kit's screen reaches its rate. *The T-Deck*: half of its glass in each frame is a tenth of a second and more |
| A tune beside the play | A row of pitches that the game hands on | *A process with `Tone.melody`*: an entry, a message and a mailbox for three notes. *A row that the library times by a clock of its own*: a state in the library, and a second pace beside the frame's. *Section 49's `Sound.start`*: right where its speaker is, as in *Wall*; the kit has a buzzer |
| A library for games | None | Nothing above is a game's alone (section 46) |
| Which six | Those that show each part and need the least | *Hop* and *Rally* in the place of *Rocks* and *Bends*: nothing new to build, and not the two kinds that the owner named. *Quick* in the place of *Roll*: no library to write, and the board's sensor unused |

## Risks and open questions

1. **No frame was timed on a board**, and the `frame` of the probe is a stand-in. The library's own may take more or fewer steps for a rectangle, and the racer on 32 rows is above a thirtieth already. Each game's row of the plan measures it, and *Bends* takes the rows that the board allows.
2. **The panel's figure is an estimate** from another program's record on another M33. Plan row P1's panel and *Bends* on it measure.
3. **The T-Deck's and the micro:bit's own processors are not modeled**; section 46 says the same of its figures.
4. **Whether a name is free** was judged by what is widely known, and no register was searched. A name that turns out to be somebody's is changed, in the example's directory and its page.
5. **A fast roll of the trackball loses steps** (section 46), which *Wall* shows more than the first game does. Plan row L4.4 counts them.
