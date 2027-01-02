# A small game on a small screen

A ball falls, and you keep it in the air with a bat. This page builds that game in four steps. Each
step is a whole program that shows something. Behind them come a snake, which a micro:bit plays too, with
nothing wired; a game with one button; a ship among rocks; a road that bends; a game in color on the
T-Deck; one that is played by tilting a micro:bit; and what to know of a moving picture.

## Choose a game

Each game is one of the examples, a program that you can read to its end and change. Look first at what
you have: a board, and the parts beside it.

| | Game | Board and parts | Your hands | Sound |
|---|---|---|---|---|
| ![A ball above a bat](pictures/games/catch.svg) | [**Catch**](#1-a-ball-that-moves): keep a ball in the air with a bat. [`examples/catch`](../../examples/catch/catch.sml) | Raspberry Pi Pico, the small screen, two buttons | Two buttons: left and right | None, until you [add a buzzer](#change-it-for-fun) |
| ![A snake of five squares and an apple](pictures/games/snake.svg) | [**Snake**](#a-snake): eat apples and grow, and do not bite yourself. [`examples/snake`](../../examples/snake/snake.sml) | Raspberry Pi Pico, the small screen, two buttons | Two buttons: turn left and turn right | None |
| ![A snake of six LEDs and an apple](pictures/games/snake_leds.svg) | [**Snake**](#the-snake-on-a-microbit) on 25 LEDs. [`examples/snake_leds`](../../examples/snake_leds/snake_leds.sml) | BBC micro:bit V2, nothing else | Its buttons `A` and `B`: turn left and turn right | None |
| ![A flier between two walls](pictures/games/gaps.svg) | [**Gaps**](#a-game-with-one-button-and-a-buzzer): fly through the gaps in the walls. [`examples/gaps`](../../examples/gaps/gaps.sml) | Raspberry Pi Pico, the small screen, one button, a buzzer | One button: up | A beep for each wall, and a fall of notes at the end |
| ![A ship and four rocks](pictures/games/rocks.svg) | [**Rocks**](#a-ship-among-rocks): shoot the rocks before one hits your ship. [`examples/rocks`](../../examples/rocks/rocks.sml) | Raspberry Pi Pico, the small screen, four buttons, a buzzer | Four buttons: turn left, turn right, push, shoot | A sound for each shot and for each hit |
| ![A car on a road, and another one ahead](pictures/games/bends.svg) | [**Bends**](#a-road-that-bends): stay on the road, and pass the cars ahead. [`examples/bends`](../../examples/bends/bends.sml) | Raspberry Pi Pico, the small screen, two buttons, a buzzer | Two buttons: left and right | A hum that rises with the speed, and three falling notes at the end |
| ![A wall of colored bricks, a ball and a bat](pictures/games/wall.svg) | [**Wall**](#a-game-in-color-on-the-t-deck): break a wall of colored bricks. [`examples/wall`](../../examples/wall/wall.sml) | LilyGO T-Deck, nothing else | Its trackball: roll left and right | A pop for each brick, a click at the bat, a tick at a side, and a tune for a lost ball and for a broken wall |
| ![Two lit LEDs, the marble and the light](pictures/games/roll.svg) | [**Roll**](#a-game-that-you-tilt-on-the-microbit): roll a marble to the light before its time is over. [`examples/roll`](../../examples/roll/roll.sml) | BBC micro:bit V2, nothing else | Tilt the board; no button | None |

The small screen is one of 128 by 64 dots with the chip SSD1306 ([which screen](../tutorials/ssd1306.md)).

**Of these games only Wall has been played on a board**, a T-Deck. All are played on a computer that stands in for the
screen, the buttons and the sensor, each time that SML/M is tested. Each picture is what a game showed
there, dot by dot. The pictures are files in the directory `pictures` beside this page, and a browser
opens them.

**What each part lacks for sound:**

- **The small screen** has no speaker, and neither has the Pico. A passive piezo buzzer costs one more pin,
  and it plays one note at a time ([what to wire](tones.md#what-to-wire)).
- **The micro:bit V2** lacks nothing: it has [a speaker of its own](../microbit.md#a-tune-from-the-boards-own-speaker), on
  which the library `tone` plays one note at a time. Snake and Roll leave it silent, to stay short. A beep for each apple
  is one more device, `speaker = "SPEAKER"`, and one more line in the loop.
- **The T-Deck** lacks nothing: it has a speaker of its own, and the library [`sound`](sounds.md) plays on it.

## What you need for the first game

You have made [an LED blink](../guide/1-first-blink.md), and you have

- a Raspberry Pi Pico,
- a breadboard and wires,
- a small screen of 128 by 64 dots with the chip SSD1306, as many kits have it
  ([which screen](../tutorials/ssd1306.md)),
- two push buttons.

## The wiring

Unplug the USB cable first.

**Read the words beside the screen's pins before you join them.** On some of these screens `GND` and
`VCC` are the other way round from the picture in the kit's book, and a screen that gets its power
backwards can be destroyed.

**The screen's power comes from `3V3`, never from `VBUS` or `VSYS`.** Those two carry about 5 V from the
USB cable, and 5 V on the screen can destroy the Pico.

| Part | Raspberry Pi Pico |
|---|---|
| `GND` of the screen | `GND`, pin 38: right side, third from the top |
| `VCC` or `VDD` of the screen | `3V3`, pin 36: right side, fifth from the top |
| `SDA` of the screen | `GP4`, pin 6: left side, sixth from the top |
| `SCL` or `SCK` of the screen | `GP5`, pin 7: left side, seventh from the top |
| The left button, one leg | `GP14`, pin 19: left side, second from the bottom |
| The right button, one leg | `GP15`, pin 20: left side, the bottom one |
| The other leg of each button | `GND`, pin 18: left side, third from the bottom |

The top of the Pico is its USB socket. A button with four legs has two pairs that are always joined:
use two legs that stand cornerwise, which is right however the button is turned.

## 1. A ball that moves

Make a project:

```sh
smlm new catch
cd catch
```

Open `catch.toml`, the project file. Take out what is there and put this in:

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

Do the same with `catch.sml`, the program:

```sml
(* A ball that crosses the screen, again and again. *)
val ballPicture = Screen.picture ["0110", "1111", "1111", "0110"]

fun play (screen, x, y) =
  ( Screen.frame (screen, [(x, y, ballPicture)])
  ; play (screen, (x + 2) mod 128, (y + 1) mod 64) )

fun main {oled : I2c.device} = play (Screen.create oled, 0, 0)
```

Type `smlm run`. A ball crosses the screen from the left top corner downward, and comes in again on the
other side.

**What the words mean.**

- `Screen.picture` makes a picture of rows of dots: `1` is a lit dot and `0` a dark one.
- A moving picture is many still ones, one after another. Each is called a frame, and `Screen.frame`
  shows one. You hand it a list of things, and the screen then shows these things and nothing else. So
  you never wipe anything away.
- A thing is `(x, y, picture)`: how many dots the picture is from the left, how many from the **top**,
  and the picture. When `y` grows, the thing goes down.
- `Screen.frame` also keeps the time: it comes back a thirtieth of a second after the last time. So
  `play` goes round thirty times a second, and the ball moves 60 dots to the right in that time.
- `mod` is what remains of a division. `(x + 2) mod 128` is `x + 2` as long as that is under 128, and then
  begins at 0 again.

## 2. A bat that follows two buttons

The project file gets the library `button` and the two pins:

```toml
libraries = ["button", "screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
left = { at = "GP14", pull = "up" }
right = { at = "GP15", pull = "up" }
```

It stays like this for steps 3 and 4. The program:

```sml
(* A bat that follows two buttons, and a ball that takes no notice of it. *)
val white = Color.rgb (255, 255, 255)
val ballPicture = Screen.picture ["0110", "1111", "1111", "0110"]
val batWidth = 24
val batPicture = Screen.box (batWidth, 3, white)

fun play (screen, left, right, batX, (x, y)) =
  let
    (* A button that is held moves the bat, as far as the edge. *)
    val batX = if Button.down left then Int.max (batX - 3, 0) else batX
    val batX = if Button.down right then Int.min (batX + 3, 128 - batWidth) else batX
  in
    Screen.frame (screen, [(batX, 60, batPicture), (x, y, ballPicture)]);
    play (screen, left, right, batX, ((x + 2) mod 128, (y + 1) mod 64))
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  play (Screen.create oled, left, right, 52, (0, 0))
```

Hold a button, and the bat moves. The ball flies through it.

- `Screen.box (24, 3, white)` is a picture too: a filled box, 24 dots wide and 3 high.
- `Button.down left` is true while you hold the left button. The program asks once in each frame.
- `Int.max (batX - 3, 0)` is the larger of the two numbers, so the bat never goes past 0.
- `val batX = ...` gives the name `batX` to the new place. From there on the name means that one.

If the bat goes the wrong way, exchange `"GP14"` and `"GP15"` in the project file.

## 3. The ball bounces

```sml
(* A ball that bounces off the bat, the sides and the top. *)
val white = Color.rgb (255, 255, 255)
val ballPicture = Screen.picture ["0110", "1111", "1111", "0110"]
val batWidth = 24
val batPicture = Screen.box (batWidth, 3, white)

fun play (screen, left, right, batX, (x, y), (dx, dy)) =
  let
    (* A button that is held moves the bat, as far as the edge. *)
    val batX = if Button.down left then Int.max (batX - 3, 0) else batX
    val batX = if Button.down right then Int.min (batX + 3, 128 - batWidth) else batX
    val ball = (x, y, ballPicture)
    val bat = (batX, 60, batPicture)
    val isHit = Screen.overlap (ball, bat)
    (* The ball is 4 dots wide, so at 124 it is at the right edge. *)
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if isHit then ~1 else dy
  in
    Screen.frame (screen, [bat, ball]);
    if y < 64 then play (screen, left, right, batX, (x + dx, y + dy), (dx, dy))
    else play (screen, left, right, batX, (60, 0), (dx, dy))
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  play (Screen.create oled, left, right, 52, (60, 0), (2, 1))
```

Now you can play. A ball that you miss falls out of the screen, and the next one comes from the top.

- `(dx, dy)` is how far the ball goes in each frame, to the right and down. `~2` is minus 2, so the
  ball goes to the left.
- `Screen.overlap (ball, bat)` is true when the two things share a dot. It looks at the box around each
  picture, so the dark corners of the ball count too.

## 4. A score, and one game after another

```sml
(* Keep the ball in the air.  Two buttons move the bat, and each hit is a point. *)

val white = Color.rgb (255, 255, 255)
val ballPicture = Screen.picture ["0110", "1111", "1111", "0110"]
val batWidth = 24
val batPicture = Screen.box (batWidth, 3, white)

(* One frame, and then the next.  Once the ball is lost, this gives the score. *)
fun play (screen, left, right, batX, (x, y), (dx, dy), score) =
  let
    (* A button that is held moves the bat, as far as the edge. *)
    val batX = if Button.down left then Int.max (batX - 3, 0) else batX
    val batX = if Button.down right then Int.min (batX + 3, 128 - batWidth) else batX
    val ball = (x, y, ballPicture)
    val bat = (batX, 60, batPicture)
    (* A ball on its way up may still touch the bat.  That is no second hit. *)
    val isHit = dy > 0 andalso Screen.overlap (ball, bat)
    val score = if isHit then score + 1 else score
    (* The ball is 4 dots wide, so at 124 it is at the right edge. *)
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if isHit then ~1 else dy
  in
    Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);
    if y < 64 then play (screen, left, right, batX, (x + dx, y + dy), (dx, dy), score)
    else score
  end

(* One game after another.  The ball comes from the top, at a place by chance. *)
fun games (screen, left, right) =
  let val score = play (screen, left, right, 52, (Random.below 125, 0), (2, 1), 0) in
    Screen.print (screen, "Game over\nscore " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (screen, left, right)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  games (Screen.create oled, left, right)
```

This is [`examples/catch`](../../examples/catch/catch.sml). What is new:

- The score is a thing of the frame, as the bat and the ball are. `Screen.text` makes a picture of a
  text, and `Screen.small` are its letters, 5 dots wide.
- `play` gives the score back when the ball is lost. `games` shows it for two seconds and begins again.
  `Screen.print` makes the whole screen a text, and the next frame takes the whole screen back.
- `Random.below 125` is one of the numbers from 0 to 124, [by chance](chance.md). On a board it gives the
  same numbers after each start for now, so the first ball always falls from the same place.

## What makes a frame dear

`Screen.frame` compares your things with those of the frame before. It sends the screen only the places
where a thing came, went, moved or changed. The wires to the screen are slow, so what is sent is what
costs time:

| In a frame | What it costs |
|---|---|
| A thing that stands still | Nothing is sent |
| A small thing that moves a little: the ball, the bat | Little. A frame of this game takes about an eighth of its time, by our reckoning |
| The whole screen | 32 to 41 thousandths of a second, by what is on it, measured on a Pico W. A frame has 33 |

So keep what moves small, and as many small things as you like may stand still. A background that slides
along is the whole screen in each frame, and is too slow. The first frame, and one behind a
`Screen.print`, a `Screen.show` or a `Screen.clear`, sends the whole screen as well. That happens once,
and nobody notices. On a T-Deck, whose screen is far larger, it takes about a quarter of a second for a
wall of bricks, by our reckoning.

Two more things that make it dear:

- **A list that changes its order.** Things are compared one after the other, so hand them over in the
  same order each time. A new thing goes to the front or to the end. `List.map`, `List.filter` and
  `List.partition` keep the order. `List.foldl` with `::` gives a list back turned round. When the next frame
  starts from that list, the order changes in every frame, and things that did not move are sent again.
- **A slow bus.** Without `speed = 400000` in the project file, sending takes four times as long.

When a frame takes too long, the game runs slower. Nothing jumps and nothing is left out.

**How to see it.** This program counts its frames. It has no buttons, so its project file is that of the
first step:

```toml
libraries = ["screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
```

```sml
(* How many frames does a second have? *)
val picture = Screen.box (8, 8, Color.rgb (255, 255, 255))

(* Counts frames until the second is over.  The picture moves by one dot, to and fro. *)
fun count (screen, second, frames) =
  if Time.reached second then frames
  else
    ( Screen.frame (screen, [(frames mod 2, 0, picture)])
    ; count (screen, second, frames + 1) )

fun run screen =
  let val frames = count (screen, Time.deadline (Time.fromSeconds 1), 0) in
    Log.line (Int.toString frames ^ " frames in this second");
    run screen
  end

fun main {oled : I2c.device} = run (Screen.create oled)
```

`smlm run` shows a line each second. It says 30, or one or two less: that is the most, and the picture is
cheap. Now write `Screen.box (128, 64, ...)` for `Screen.box (8, 8, ...)`. The whole screen moves, and by
our reckoning 25 to 28 frames are left. Put your own picture there to see whether it is cheap enough.

## Change it for fun

Each of these is a change of the game of step 4. Take out the lines with a `-` and put in those with a
`+`, without the sign. A line without a sign stays as it is, and shows you the place.

**A smaller bat.**

```diff
-val batWidth = 24
+val batWidth = 12
```

**A bat that aims.** The ball flies to the left from the left end of the bat, to the right from the
right end, and straight up from the middle. `x + 2` is the middle of the ball. A ball that goes
straight up comes down on the same place, so move the bat to send it elsewhere.

```diff
-    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
+    val dx =
+      if x <= 0 then 2 else if x >= 124 then ~2
+      else if isHit then 5 * (x + 2 - batX) div batWidth - 2 else dx
```

**A thumb joystick** can take the place of the buttons: [how to wire one, and how far it is
pushed](analog.md#a-thumb-joystick).

**A beep at each hit.** Put a passive piezo buzzer between `GP16`, pin 21, the bottom one of the right
side, and `GND`. Read [what to wire](tones.md#what-to-wire) first: another small black buzzer has a coil
inside, and must not go straight on a pin. In the project file:

```diff
-libraries = ["button", "screen"]
+libraries = ["button", "screen", "tone"]

 right = { at = "GP15", pull = "up" }
+speaker = { at = "GP16", end = "low" }
```

And in the program, where `speaker` is handed on beside the buttons:

```diff
-fun play (screen, left, right, batX, (x, y), (dx, dy), score) =
+fun play (screen, left, right, speaker, batX, (x, y), (dx, dy), score) =

   in
+    Tone.set (speaker, if isHit then 880 else 0);

-    if y < 64 then play (screen, left, right, batX, (x + dx, y + dy), (dx, dy), score)
+    if y < 64 then play (screen, left, right, speaker, batX, (x + dx, y + dy), (dx, dy), score)

-fun games (screen, left, right) =
-  let val score = play (screen, left, right, 52, (Random.below 125, 0), (2, 1), 0) in
+fun games (screen, left, right, speaker) =
+  let val score = play (screen, left, right, speaker, 52, (Random.below 125, 0), (2, 1), 0) in

-    games (screen, left, right)
+    games (screen, left, right, speaker)

-fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
-  games (Screen.create oled, left, right)
+fun main {oled : I2c.device, left : Pin.input, right : Pin.input, speaker : Pwm.output} =
+  games (Screen.create oled, left, right, speaker)
```

`Tone.set` starts a tone of 880 hertz, and the next frame makes it silent again.

## A snake

The snake goes on by itself, and each apple makes it longer. The left button turns it to its left and the
right one to its right, as if you sat on its head. The wires are those of the game above. Make a
project of its own for it with `smlm new snake`, whose project file is that of the game again:

```toml
libraries = ["button", "screen"]

[devices]
oled = { at = "I2C", address = 0x3C, speed = 400000 }
left = { at = "GP14", pull = "up" }
right = { at = "GP15", pull = "up" }
```

And the program:

```sml
(* A snake that grows with each apple.  It goes on by itself.  One button turns it to its
   left and the other to its right.  The game ends when it bites itself
   or fills the screen. *)

val white = Color.rgb (255, 255, 255)

(* The screen is 16 squares wide and 8 high, and a square has 8 by 8 dots.  The pictures
   have 7 by 7, which leaves a gap between two squares. *)
val squarePicture = Screen.box (7, 7, white)
val applePicture = Screen.picture
  ["0001000", "0011100", "0111110", "1111111", "0111110", "0011100", "0001000"]

fun isOn (snake, thing) = List.exists (fn part => Screen.overlap (part, thing)) snake

(* A new apple lies in a square by chance, but not on the snake. *)
fun newApple snake =
  let val apple = (8 * Random.below 16, 8 * Random.below 8, applePicture) in
    if isOn (snake, apple) then newApple snake else apple
  end

(* One frame, and then the next.  The snake is a list of its squares, the head first.
   When the game is over, this gives the whole snake. *)
fun play (screen, left, right, snake, (dx, dy), apple, frames, (wasLeft, wasRight)) =
  let
    val isLeft = Button.down left
    val isRight = Button.down right
    (* One press is one turn, however long the button is held. *)
    val turnsLeft = isLeft andalso not wasLeft
    val turnsRight = isRight andalso not wasRight
    val (dx, dy) =
      if turnsLeft then (dy, ~dx) else if turnsRight then (~dy, dx) else (dx, dy)
  in
    Screen.frame (screen, apple :: snake);
    (* The snake goes on after six frames, and at once when it turns. *)
    if frames < 6 andalso not (turnsLeft orelse turnsRight) then
      play (screen, left, right, snake, (dx, dy), apple, frames + 1, (isLeft, isRight))
    else
      let
        (* What leaves the screen on one side comes in on the other: that is mod. *)
        val (x, y, _) = List.hd snake
        val head = ((x + dx) mod 128, (y + dy) mod 64, squarePicture)
        val isEaten = Screen.overlap (head, apple)
        (* The last square goes away, but not when there was an apple: so the snake grows. *)
        val rest = if isEaten then snake else List.take (snake, List.length snake - 1)
        val grown = head :: rest
        (* A snake on all 128 squares leaves no place for an apple. *)
        val isOver = isOn (rest, head) orelse List.length grown = 128
      in
        if isOver then grown
        else
          play (screen, left, right, grown, (dx, dy), if isEaten then newApple grown else apple,
                1, (isLeft, isRight))
      end
  end

(* One game after another.  A snake begins with three squares and goes to the right.  Both
   buttons count as held before, so one still held from the last game does not turn it. *)
fun games (screen, left, right) =
  let
    val snake = [(32, 32, squarePicture), (24, 32, squarePicture), (16, 32, squarePicture)]
    val snake = play (screen, left, right, snake, (8, 0), newApple snake, 1, (true, true))
  in
    Screen.print (screen, "Game over\n" ^ Int.toString (List.length snake - 3) ^ " apples");
    Process.sleep (Time.fromSeconds 2);
    games (screen, left, right)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  games (Screen.create oled, left, right)
```

This is [`examples/snake`](../../examples/snake/snake.sml).

- **The snake is a list of things**, and so is the frame: `apple :: snake` is the apple with the whole
  snake behind it. The snake moves by a new head at the front and a last square less at the end. Only
  these two places are sent, for a long snake as for a short one.
- **A press counts once.** `wasLeft` and `wasRight` say whether each button was down in the frame before.
  Only a button that is down now, and was not then, turns the snake.
- **The snake is slower than the frames.** It goes on after six of them, but the buttons are asked in each
  one. A press turns the snake at once. Only a tap that is over between two frames is missed.

To change it: write a smaller number for the `6`, and the snake is faster.

### The snake on a micro:bit

[`examples/snake_leds`](../../examples/snake_leds/snake_leds.sml) is the same game on the 25 LEDs of a
[micro:bit V2](../microbit.md). Nothing is wired: button `A` turns the snake to its left and `B` to its right.
[Its project file](../../examples/snake_leds/snake_leds.toml) names the LEDs and the buttons. The game has
no sound, since programs cannot use that board's speaker yet.

- **A square is one LED**, so the numbers are `5` and `1` where the other program has `128`, `64` and `8`.
- **The apple blinks.** An LED is on or off and has one color, so an apple that stood still would look like
  a piece of the snake. The apple is in the list for three frames and left out for three.
- **The snake is slower.** It goes on after twelve frames, since there are only five LEDs to a side.
- **`Grid.scroll` shows how many apples it ate.** The letters of `Screen.print` are too high for these LEDs.

[Snake on a micro:bit](../tutorials/snake-on-a-microbit.md) makes this game from nothing, in five steps that run in the
page.

## A game with one button and a buzzer

In [`examples/gaps`](../../examples/gaps/gaps.sml) a flier falls, and each press of the one button lifts
it. Walls come from the right, each with a gap somewhere, and each wall passed is a point and a beep. It
is wired as the games above, with the button at `GP14`, no second one, and a passive piezo buzzer
between `GP16` and `GND` ([what to wire](tones.md#what-to-wire)).
[Its project file](../../examples/gaps/gaps.toml) says the same.

- **The height is in quarters of a dot.** A dot more in each frame is a fast fall. A quarter of a dot
  more is one that a finger can follow, and `div 4` gives the row for the picture.
- **A wall is two boxes**, one above the gap and one below it. `Screen.overlap` with any of them ends
  the game.

To change it: a larger `gapHeight` is an easier game and a larger `wallSpeed` a harder one. A `lift`
further below 0 is a stronger lift.

## A ship among rocks

In [`examples/rocks`](../../examples/rocks/rocks.sml) two buttons turn a ship, one pushes it and one
shoots. A rock that is hit breaks into two smaller ones, and each hit is a point. When no rock is left,
three faster ones come. The game ends when a rock hits the ship. The screen and the buzzer are wired as
in the game above, and there are four buttons, each with its other leg on `GND`:

| Button | Raspberry Pi Pico |
|---|---|
| Turn left | `GP14`, pin 19: left side, second from the bottom |
| Turn right | `GP15`, pin 20: left side, the bottom one |
| Push | `GP13`, pin 17: left side, fourth from the bottom |
| Shoot | `GP12`, pin 16: left side, fifth from the bottom |

[Its project file](../../examples/rocks/rocks.toml) says the same.

- **The ship is sixteen pictures.** Each is made of lines ([`Screen.lines`](screens.md#a-picture-of-lines))
  between the same corners, turned a little further. They are made before the game begins, and a frame
  takes the one of the ship's heading.
- **The ship drifts.** Its speed is two numbers, to the right and down, and a shot has it too. A push adds a little to them
  toward the heading, so a ship that is turned round still flies on as before until it is pushed.
- **A rock carries its smaller shapes.** `rockShapes` is a list of three. A rock is drawn with the first
  one, its two pieces get the rest of the list, and where nothing is left there are no pieces.
- **The rocks keep their order.** `List.partition` and `List.map` keep it, and new rocks go to the front.
  Turned round in each frame, the same list costs a quarter more time.
- **A sound is a row of pitches**, one for each frame: `Tone.next` sounds the first and gives back the
  rest ([how](tones.md)).

To change it: a larger number for the `20` in `newShot` lets a shot fly further, and a smaller one for
the `3` in `newRock` makes slower rocks. With a `2` for the `1` in `flyShip` a push is twice as strong.

## A road that bends

In [`examples/bends`](../../examples/bends/bends.sml) you drive a road that runs to the horizon. Each bend
pushes the car to its outer side, and the two buttons steer against that. On the grass the car slows down
until it stands. The score is the way made, and the game ends at a car ahead. It is wired as the game with
the ball, with the buttons at `GP14` and `GP15`, and has the buzzer of the flier's game, at `GP16`.
[Its project file](../../examples/bends/bends.toml) says the same.

- **The road is one picture of lines**, made anew in each frame with
  [`Screen.lines`](screens.md#a-picture-of-lines): two edges, and six short lines along the middle. The
  hills are such a picture too, but they are at the top of the program. So they are made when the program is
  built, and they are sent once for each game.
- **What is far away is small and close together.** `rowOf` turns a distance into a row of the road, and a
  car ahead is drawn about a sixth as wide as the road in that row. The same car moves slowly at the horizon and
  fast near you.
- **A bend moves the far rows most.** `middle` gives the middle of the road for each row. The number `bend`
  is how many dots the far end of the road is to the right, or to the left when it is below 0.
- **The place is in sixteenths of a dot**, so that a bend can push the car by less than a dot in a frame.
- **The road is the lower 24 rows of the screen.** All of it is sent in each frame. With 32 as the number
  `rows` it looks deeper, and by our count there are then a little fewer than thirty frames in a second.

To change it: a larger `steer` moves the car faster to the side, and a smaller `fastest` is an easier
game. A smaller `bendLength` brings the next bend sooner.

## A game in color, on the T-Deck

In [`examples/wall`](../../examples/wall/wall.sml) a ball breaks a wall of forty colored bricks, and a bat
keeps it in the air. A game has three balls. It runs on a [LilyGO T-Deck](../t-deck.md), with that
board's own screen, trackball and speaker, so nothing is wired.
[Its project file](../../examples/wall/wall.toml) names the parts. It was played on a T-Deck, with its sounds.

- **The trackball steers.** The sensor of a side changes its level, from high to low or back, once for
  each step of the ball to that side. `leftNow <> leftBefore` is such a step, and it moves the bat by 12
  dots. The program looks once in each frame, so of the steps of a fast roll some are lost.
- **The wall is a list.** `List.partition` makes two lists of it: the bricks that the ball touches, and
  those that stay. The score is how many bricks are gone.
- **The bat aims.** The middle of the bat sends the ball straight up, and its ends send it to the side.
- **What happens has a name, and each name a sound.** In a frame the ball may meet the bat, a side or a
  brick, be lost, or break the last brick. `play` finds out which, and the function `noise` gives the sound
  for it, so all the game's sounds stand in one place. A brick's pop is higher the higher the brick lies.
- **The game never waits for a sound.** [`Sound.start`](sounds.md#two-ways-to-play-it-and-one-to-stop-it)
  returns at once with a sound of up to a quarter of a second, and none here is longer. A new sound cuts
  off the one before it.
- **The light comes on last.** The T-Deck's screen has a light behind it, which is dark until the first
  picture is there.

To change it: a larger `batStep` is a faster bat, a larger `batWidth` an easier game, and the numbers in
`noise` are other sounds.

## A game that you tilt, on the micro:bit

In [`examples/roll`](../../examples/roll/roll.sml) a marble rolls to the edge of the board that is lowest,
and another LED blinks: roll the marble there. Each light reached is a point, and the next one waits for
nine tenths of the time. When a light has waited in vain, the score moves over the LEDs and a new game
begins. It runs on a [BBC micro:bit V2](../microbit.md), with that board's own LEDs and motion sensor, so
nothing is wired. The game has no sound, since programs cannot use that board's speaker yet.
[Its project file](../../examples/roll/roll.toml) names the parts.

- **The LEDs are a screen** of 5 by 5 dots ([LEDs as a screen](screens.md#leds-as-a-screen)). The marble
  and the light are both boxes of one dot. The light blinks, so that you can tell them apart.
- **The tilt is the speed.** `Lsm303agr.read` says how the earth pulls the board to its right edge and
  to its top edge, in thousandths. Each frame adds that to the marble's way, of which 2,000 are one LED,
  so a steeper board rolls it faster. `Int.max` and `Int.min` stop it at the edges.
- **A new light is never under the marble.** `Random.below 24` counts on from the marble's LED, through
  the 24 others.

To change it: a smaller `led` is a faster marble, and a smaller number for the `90` a harder game. If the
marble rolls uphill on your board, please report it: no board has shown yet which way it goes.

## When it does not work

| What you see | What to look at |
|---|---|
| A line such as `no screen answers: look at its four wires, then at its address` | [The page on screens](screens.md#when-it-does-not-work) has each of these lines. The game waits, and goes on when the screen answers |
| The bat or the snake never moves to one side | The wire of that button: one leg goes to its pin and the other to `GND` |
| The bat goes to one side by itself | The two legs of that button are always joined. Use two that stand cornerwise |
| One press turns the snake twice | The button's contacts bounce for longer than a frame. Try another button |
