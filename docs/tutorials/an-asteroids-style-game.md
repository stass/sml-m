# An Asteroids-style game on an LED matrix

A ship among rocks, on a panel of 64 by 32 color LEDs. Button A turns the ship, button B pushes it, and it shoots by
itself. A rock that is hit breaks into smaller ones, and a rock that hits you ends the game.

![The ship among rocks of three sizes, a yellow shot, and three green LEDs for the score](pictures/an-asteroids-style-game-5.svg)

You make it in six steps. Each step is a whole program that you can play, and grows out of the one before it. On the
website all of them run in this page, on a drawn panel, so you need no board. Press its two buttons with the pointer, or
click one of them once and use the keys A and B.

You can program already, in Python or JavaScript. You need not know SML/M: each step explains what is new in it.
[SML/M for programmers](../language/for-programmers.md) has the larger differences.

## 1. A ship that turns

![Button A is held, and the ship points down to the right](pictures/an-asteroids-style-game-1.svg)

A program has two files. The project file, `game.toml`, says what is joined to the board. The panel is plugged into the
socket `HUB75` and has 2048 LEDs. Button A is to be called `turn`. A press joins it to ground, and `pull = "up"` holds
it high until then. The library `button` knows that, so `Button.down turn` is `true` while you press:

```toml game.toml
libraries = ["button"]

[devices]
panel = { at = "HUB75", pixels = 2048 }
turn = { at = "A", pull = "up" }
```

The program, `game.sml`, draws the ship about thirty times in a second. Hold A, and each time it points a little further
to the right:

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue) )

fun play (panel, turn, heading) =
  let
    val heading = if Button.down turn then heading + 1 else heading
  in
    clear (panel, 0);
    drawShip (panel, 32, 16, heading);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    play (panel, turn, heading)
  end

fun main {panel : ColorLed.strip, turn : Pin.input} = play (panel, turn, 0)
```

Start reading at the end. `main` is handed the panel and the button, by their names in the project file, and calls
`play`.

- **`play` is the loop.** It draws one picture, called a frame, sleeps for 30 milliseconds and calls itself with the
  heading of the next frame. That call is the last thing it does, so it takes the place of the one before it. No stack
  grows, however long you play.
- **No variable changes.** `val heading = ...` names a new value, and the lines below it mean that one. An `if` gives a
  value, as `a ? b : c` does in JavaScript.
- **Signs to know:** `(* *)` is a comment. `=` after an `if` compares, as `===` does. A colon
  says of what kind a value is: in `{turn : Pin.input}` a field called `turn` is an input. You write that for `main` and
  seldom elsewhere.
- `let ... in ... end` first names values and then does the steps between `in` and `end`.
- **The panel is one row of 2048 LEDs**, 64 for each line, so the LED at `x` and `y` has the number `y * 64 + x`.
  `mod` is the rest of a division and never below 0 here, so LED 64 of a line is LED 0 again.
- `(a; b)` does one step after the other, `()` is nothing at all, and `clear` calls itself until each LED is dark.
- `ColorLed.set` gives an LED its color, and `ColorLed.show` shows them all at once. Each answers whether it could, and
  `ignore` drops that answer.

**How it turns with whole numbers alone.** A turn is cut into 32 headings. One LED toward a heading is `sine heading` to
the right and `cosine heading` up. Those lie between -1 and 1, so the table has them times 256: 181 stands for 0.71, and
`~181`, with SML/M's sign for minus, for -0.71. `Vector.sub (sines, 4)` is `sines[4]`.

`dotToward` takes `far` times the sine first and divides by 256 last. `div` is `//` in Python. It rounds down, so half
of 256 is added before, and the dot lands on the nearest LED.

The ship is six dots: four white ones from its middle to its nose, and two blue ones behind it. 12 headings are more
than a third of a turn, so `heading + 12` and `heading - 12` lie to the left and right of its tail.

**Try it:** in `play`, put `heading + 3` in the place of `heading + 1`. The ship turns three times as fast, and is hard
to aim.

## 2. Push, and drift

![Button B is held, and a flame stands behind the ship](pictures/an-asteroids-style-game-2.svg)

Now B pushes the ship toward its nose. Nothing stops it out there: it drifts on until you turn it round and push the
other way. The project file gets one line more:

```toml game.toml
libraries = ["button"]

[devices]
panel = { at = "HUB75", pixels = 2048 }
turn = { at = "A", pull = "up" }
push = { at = "B", pull = "up" }
```

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)
val orange = Color.rgb (160, 50, 0)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading, isPushed) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue)
  ; if isPushed then dotToward (panel, x, y, heading + 16, 2, orange) else () )

(* What flies has a place, and a way that it goes in each frame, all in 256ths
   of an LED. *)
type flying = {x : int, y : int, dx : int, dy : int}

val wide = 64 * 256
val high = 32 * 256
fun fly ({x, y, dx, dy} : flying) : flying =
  {x = (x + dx) mod wide, y = (y + dy) mod high, dx = dx, dy = dy}
fun faster ({x, y, dx, dy} : flying, heading, force) : flying =
  {x = x, y = y, dx = dx + (force * sine heading + 16) div 32,
                 dy = dy - (force * cosine heading + 16) div 32}

val start = {x = wide div 2, y = high div 2, dx = 0, dy = 0}

fun play (panel, turn, push, ship, heading) =
  let
    val heading = if Button.down turn then heading + 1 else heading
    val isPushed = Button.down push
    val ship = fly (if isPushed then faster (ship, heading, 1) else ship)
  in
    clear (panel, 0);
    drawShip (panel, #x ship div 256, #y ship div 256, heading, isPushed);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    play (panel, turn, push, ship, heading)
  end

fun main {panel : ColorLed.strip, turn : Pin.input, push : Pin.input} =
  play (panel, turn, push, start, 0)
```

**New:** `orange`, everything from `type flying` to `start`, and the lines with `push`, `isPushed` and `ship`.

- **The ship is a record**, which is like an object in JavaScript: its place `x` and `y`, and how far it goes in a
  frame, `dx` and `dy`. `type flying` gives that kind of record a name, and `: flying` says that a value is one. `#x
  ship` is `ship.x`.
- **A place is counted in 256ths of an LED**, or a slow ship could not move at all. So 256 is one LED, and only the
  drawing divides by 256.
- **`fly` gives a new record**, one frame later. The old one stays as it was. `mod wide` brings a ship that leaves on
  the right back on the left.
- **`faster` is the push.** It changes the speed and not the place. With a `force` of 1 each frame adds a 32nd of an
  LED, which is why it divides by 32, and the 16 rounds again. After one second of pushing the ship goes nearly one
  LED in each frame, about thirty in a second.
- `drawShip` is told `isPushed`, and then draws an orange LED behind the ship.

**Try it:** in `play`, put `faster (ship, heading, 4)` in the place of `faster (ship, heading, 1)`. Each push is four
times as strong. Now brake.

## 3. Rocks

![Two rocks, one of them half over the lower edge, and the ship between them](pictures/an-asteroids-style-game-3.svg)

Two rocks drift past. They do nothing to you yet, so practice: stay out of their way. The project file is the one of
step 2, here and to the end.

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)
val orange = Color.rgb (160, 50, 0)
val brown = Color.rgb (100, 60, 25)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

val headings = List.tabulate (32, fn heading => heading)
fun ring (panel, x, y, far, color) =
  List.app (fn heading => dotToward (panel, x, y, heading, far, color)) headings

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading, isPushed) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue)
  ; if isPushed then dotToward (panel, x, y, heading + 16, 2, orange) else () )

(* What flies has a place, and a way that it goes in each frame, all in 256ths
   of an LED. *)
type flying = {x : int, y : int, dx : int, dy : int}

val wide = 64 * 256
val high = 32 * 256
fun fly ({x, y, dx, dy} : flying) : flying =
  {x = (x + dx) mod wide, y = (y + dy) mod high, dx = dx, dy = dy}
fun faster ({x, y, dx, dy} : flying, heading, force) : flying =
  {x = x, y = y, dx = dx + (force * sine heading + 16) div 32,
                 dy = dy - (force * cosine heading + 16) div 32}

fun drawRock (panel, ({x, y, ...} : flying, size)) =
  ring (panel, x div 256, y div 256, size, brown)

val start = {x = wide div 2, y = high div 2, dx = 0, dy = 0}
val newRocks =
  [({x = 10 * 256, y = 7 * 256, dx = 25, dy = 15}, 5),
   ({x = 52 * 256, y = 24 * 256, dx = ~20, dy = 30}, 5)]

fun play (panel, turn, push, ship, heading, rocks) =
  let
    val heading = if Button.down turn then heading + 1 else heading
    val isPushed = Button.down push
    val ship = fly (if isPushed then faster (ship, heading, 1) else ship)
    val rocks = List.map (fn (rock, size) => (fly rock, size)) rocks
  in
    clear (panel, 0);
    List.app (fn rock => drawRock (panel, rock)) rocks;
    drawShip (panel, #x ship div 256, #y ship div 256, heading, isPushed);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    play (panel, turn, push, ship, heading, rocks)
  end

fun main {panel : ColorLed.strip, turn : Pin.input, push : Pin.input} =
  play (panel, turn, push, start, 0, newRocks)
```

**New:** `brown`, `headings`, `ring`, `drawRock`, `newRocks`, and the lines with `rocks`.

- **A rock flies as the ship does**, with the same `fly`. So it comes back on the other side too.
- **`newRocks` is a list** of two rocks. A rock is a pair: what flies, and its size. `({x = ...}, 5)` is a pair, as
  `[{x: ...}, 5]` may be in JavaScript. `~20` is 20 to the left.
- `List.map (fn ... => ...) rocks` makes a new list with each rock one frame later, and `List.app` does something with
  each rock. They are `rocks.map(...)` and `rocks.forEach(...)`, and `fn rock => ...` is the arrow function.
- `({x, y, ...} : flying, size)` takes a rock apart where it comes in. The three dots stand for the fields that
  `drawRock` does not need.
- A rock is drawn by `ring`: one dot toward each heading. `List.tabulate (32, ...)` makes the list of them, 0 to 31.

**Try it:** in `newRocks`, put a `9` in the place of one `5`. That rock leaves little room to pass. Its edge has gaps,
since a ring is never more than 32 dots.

## 4. Shots

![The ship flies and shoots, and a yellow shot is on its way](pictures/an-asteroids-style-game-4.svg)

The ship shoots by itself, three times in a second. All that is left for you is to point it. The shots still go through
the rocks.

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)
val orange = Color.rgb (160, 50, 0)
val brown = Color.rgb (100, 60, 25)
val yellow = Color.rgb (160, 130, 0)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

val headings = List.tabulate (32, fn heading => heading)
fun ring (panel, x, y, far, color) =
  List.app (fn heading => dotToward (panel, x, y, heading, far, color)) headings

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading, isPushed) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue)
  ; if isPushed then dotToward (panel, x, y, heading + 16, 2, orange) else () )

(* What flies has a place, and a way that it goes in each frame, all in 256ths
   of an LED. *)
type flying = {x : int, y : int, dx : int, dy : int}

val wide = 64 * 256
val high = 32 * 256
fun fly ({x, y, dx, dy} : flying) : flying =
  {x = (x + dx) mod wide, y = (y + dy) mod high, dx = dx, dy = dy}
fun faster ({x, y, dx, dy} : flying, heading, force) : flying =
  {x = x, y = y, dx = dx + (force * sine heading + 16) div 32,
                 dy = dy - (force * cosine heading + 16) div 32}

fun drawRock (panel, ({x, y, ...} : flying, size)) =
  ring (panel, x div 256, y div 256, size, brown)

fun drawShot (panel, ({x, y, ...} : flying, _)) =
  dot (panel, x div 256, y div 256, yellow)

val start = {x = wide div 2, y = high div 2, dx = 0, dy = 0}
val newRocks =
  [({x = 10 * 256, y = 7 * 256, dx = 25, dy = 15}, 5),
   ({x = 52 * 256, y = 24 * 256, dx = ~20, dy = 30}, 5)]

fun play (panel, turn, push, ship, heading, rocks, shots, tick) =
  let
    val heading = if Button.down turn then heading + 1 else heading
    val isPushed = Button.down push
    val ship = fly (if isPushed then faster (ship, heading, 1) else ship)
    val rocks = List.map (fn (rock, size) => (fly rock, size)) rocks

    val shots = List.map (fn (shot, frames) => (fly shot, frames - 1)) shots
    val shots = List.filter (fn (_, frames) => frames > 0) shots
    val shots =
      if tick mod 10 = 0 then (faster (ship, heading, 64), 12) :: shots
      else shots
  in
    clear (panel, 0);
    List.app (fn rock => drawRock (panel, rock)) rocks;
    List.app (fn shot => drawShot (panel, shot)) shots;
    drawShip (panel, #x ship div 256, #y ship div 256, heading, isPushed);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    play (panel, turn, push, ship, heading, rocks, shots, tick + 1)
  end

fun main {panel : ColorLed.strip, turn : Pin.input, push : Pin.input} =
  play (panel, turn, push, start, 0, newRocks, [], 0)
```

**New:** `yellow`, `drawShot`, `tick`, and the lines with `shots`.

- **`tick` counts the frames.** In each tenth one, `tick mod 10` is 0 and a shot is added. `shot :: shots` is a list
  with one more at its front.
- **A shot is a pair** too: what flies, and the number of frames that it has left. It begins where the ship is, as fast
  as the ship, and a `force` of 64 adds 64 times a 32nd: two LEDs in each frame.
- `List.filter` keeps the shots that have frames left. In `fn (_, frames)` the `_` stands for the part that is not
  needed.
- Three lines begin with `val shots =`. Each makes a new list out of the one before, so read them as three stations.

**Try it:** put `tick mod 2` in the place of `tick mod 10`, and hold A. The shots fly out in an arc, as from a garden
sprinkler.

## 5. Hits, and a score

![One rock is whole, two pieces of the other are left, and three green LEDs count the hits](pictures/an-asteroids-style-game-5.svg)

A rock that is hit breaks into two smaller, faster ones, and the smallest are gone. Each hit lights one more green LED
at the top. When no rock is left, two new ones come.

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)
val orange = Color.rgb (160, 50, 0)
val brown = Color.rgb (100, 60, 25)
val yellow = Color.rgb (160, 130, 0)
val green = Color.rgb (0, 110, 0)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

val headings = List.tabulate (32, fn heading => heading)
fun ring (panel, x, y, far, color) =
  List.app (fn heading => dotToward (panel, x, y, heading, far, color)) headings

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading, isPushed) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue)
  ; if isPushed then dotToward (panel, x, y, heading + 16, 2, orange) else () )

(* What flies has a place, and a way that it goes in each frame, all in 256ths
   of an LED. *)
type flying = {x : int, y : int, dx : int, dy : int}

val wide = 64 * 256
val high = 32 * 256
fun fly ({x, y, dx, dy} : flying) : flying =
  {x = (x + dx) mod wide, y = (y + dy) mod high, dx = dx, dy = dy}
fun faster ({x, y, dx, dy} : flying, heading, force) : flying =
  {x = x, y = y, dx = dx + (force * sine heading + 16) div 32,
                 dy = dy - (force * cosine heading + 16) div 32}

fun drawRock (panel, ({x, y, ...} : flying, size)) =
  ring (panel, x div 256, y div 256, size, brown)

fun drawShot (panel, ({x, y, ...} : flying, _)) =
  dot (panel, x div 256, y div 256, yellow)

fun drawScore (panel, score) =
  if score = 0 then ()
  else (dot (panel, score - 1, 0, green); drawScore (panel, score - 1))

(* How far apart two places are, the short way, which can lead over the edge. *)
fun apart (a, b, all) =
  let val far = Int.abs (a - b) in Int.min (far, all - far) end

(* Whether two things are less than so many LEDs apart.  That is Pythagoras,
   without the root. *)
fun touch (a : flying, b : flying, leds) =
  let
    val across = apart (#x a, #x b, wide)
    val down = apart (#y a, #y b, high)
    val reach = leds * 256
  in
    across * across + down * down < reach * reach
  end

(* What is left of a rock that is hit. *)
fun pieces ({x, y, dx, dy} : flying, size) : (flying * int) list =
  if size = 1 then []
  else [({x = x, y = y, dx = dx - dy, dy = dy + dx}, size - 2),
        ({x = x, y = y, dx = dx + dy, dy = dy - dx}, size - 2)]

val start = {x = wide div 2, y = high div 2, dx = 0, dy = 0}
val newRocks =
  [({x = 10 * 256, y = 7 * 256, dx = 25, dy = 15}, 5),
   ({x = 52 * 256, y = 24 * 256, dx = ~20, dy = 30}, 5)]

fun play (panel, turn, push, ship, heading, rocks, shots, tick, score) =
  let
    val heading = if Button.down turn then heading + 1 else heading
    val isPushed = Button.down push
    val ship = fly (if isPushed then faster (ship, heading, 1) else ship)
    val rocks = if List.null rocks then newRocks else rocks
    val rocks = List.map (fn (rock, size) => (fly rock, size)) rocks

    val shots = List.map (fn (shot, frames) => (fly shot, frames - 1)) shots
    val shots = List.filter (fn (_, frames) => frames > 0) shots
    val shots =
      if tick mod 10 = 0 then (faster (ship, heading, 64), 12) :: shots
      else shots

    fun meet ((rock, size), (shot, _)) = touch (rock, shot, size + 1)
    fun isHit rock = List.exists (fn shot => meet (rock, shot)) shots
    val (hit, whole) = List.partition isHit rocks
    fun isSpent shot = List.exists (fn rock => meet (rock, shot)) hit
    val shots = List.filter (fn shot => not (isSpent shot)) shots
    val rocks = List.concat (List.map pieces hit) @ whole
    val score = score + List.length hit
  in
    clear (panel, 0);
    List.app (fn rock => drawRock (panel, rock)) rocks;
    List.app (fn shot => drawShot (panel, shot)) shots;
    drawShip (panel, #x ship div 256, #y ship div 256, heading, isPushed);
    drawScore (panel, score);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    play (panel, turn, push, ship, heading, rocks, shots, tick + 1, score)
  end

fun main {panel : ColorLed.strip, turn : Pin.input, push : Pin.input} =
  play (panel, turn, push, start, 0, newRocks, [], 0, 0)
```

**New:** `green`, everything from `drawScore` to `pieces`, and in `play` the line that adds `newRocks`, those from
`meet` to the last `shots`, and those with `score`.

- **`touch` asks whether two things are close**: across squared plus down squared is less than the reach squared. That
  is Pythagoras without the root. The reach is the size of the rock and one LED more, so a shot that grazes it counts.
  `apart` takes the shorter way, since a rock at the right edge is next to a ship at the left one.
- **`pieces` gives a list**: an empty one for the smallest rock, and two rocks for another. One flies off to the left of
  the old way and one to the right. `: (flying * int) list` says what kind of list: of pairs, each of a `flying` and a
  whole number. The `*` multiplies nothing there.
- **The new lines of `play` sort the rocks.** `meet` and `isHit` are small functions inside of `play`. `meet` asks
  whether this rock and this shot touch, and `isHit` whether any of the shots meets this rock: `List.exists` is `some`
  in JavaScript. `List.partition isHit rocks` gives two lists at once, and `val (hit, whole) =` names both, those that
  are hit and those that stay whole.
- `List.map pieces hit` is a list of lists, `List.concat` makes one list of it, and `@` joins two lists.
- `List.null rocks` asks whether the list is empty. Then there are new ones.
- A shot that hit something is spent. The last `List.filter` takes it out.

**Try it:** in `pieces`, put `size - 1` in the place of `size - 2`, both times. One rock now takes 31 hits.

## 6. The end, and a new start

![A ring of fire where the ship was, the rocks around it, and a row of 21 green LEDs](pictures/an-asteroids-style-game-6.svg)

Now a rock that touches you ends the game, in a ring of fire. Two seconds later the next one begins. And when you have
cleared the panel, more and faster rocks come.

```sml game.sml
(* A whole turn is 32 headings: 0 is up, 8 is right.  This is the sine of each,
   times 256. *)
val sines = Vector.fromList
  [0, 50, 98, 142, 181, 213, 237, 251,
   256, 251, 237, 213, 181, 142, 98, 50,
   0, ~50, ~98, ~142, ~181, ~213, ~237, ~251,
   ~256, ~251, ~237, ~213, ~181, ~142, ~98, ~50]
fun sine heading = Vector.sub (sines, heading mod 32)
fun cosine heading = sine (heading + 8)

val dark = Color.rgb (0, 0, 0)
val white = Color.rgb (140, 140, 140)
val blue = Color.rgb (0, 80, 160)
val orange = Color.rgb (160, 50, 0)
val brown = Color.rgb (100, 60, 25)
val yellow = Color.rgb (160, 130, 0)
val green = Color.rgb (0, 110, 0)

fun dot (panel, x, y, color) =
  ignore (ColorLed.set (panel, y mod 32 * 64 + x mod 64, color))

(* The dot that is so far from x and y, toward a heading. *)
fun dotToward (panel, x, y, heading, far, color) =
  dot (panel, x + (far * sine heading + 128) div 256,
              y - (far * cosine heading + 128) div 256, color)

val headings = List.tabulate (32, fn heading => heading)
fun ring (panel, x, y, far, color) =
  List.app (fn heading => dotToward (panel, x, y, heading, far, color)) headings

fun clear (panel, led) =
  if led = 2048 then ()
  else (ignore (ColorLed.set (panel, led, dark)); clear (panel, led + 1))

fun drawShip (panel, x, y, heading, isPushed) =
  ( dotToward (panel, x, y, heading, 0, white)
  ; dotToward (panel, x, y, heading, 1, white)
  ; dotToward (panel, x, y, heading, 2, white)
  ; dotToward (panel, x, y, heading, 3, white)
  ; dotToward (panel, x, y, heading + 12, 2, blue)
  ; dotToward (panel, x, y, heading - 12, 2, blue)
  ; if isPushed then dotToward (panel, x, y, heading + 16, 2, orange) else () )

(* What flies has a place, and a way that it goes in each frame, all in 256ths
   of an LED. *)
type flying = {x : int, y : int, dx : int, dy : int}

val wide = 64 * 256
val high = 32 * 256
fun fly ({x, y, dx, dy} : flying) : flying =
  {x = (x + dx) mod wide, y = (y + dy) mod high, dx = dx, dy = dy}
fun faster ({x, y, dx, dy} : flying, heading, force) : flying =
  {x = x, y = y, dx = dx + (force * sine heading + 16) div 32,
                 dy = dy - (force * cosine heading + 16) div 32}

fun drawRock (panel, ({x, y, ...} : flying, size)) =
  ring (panel, x div 256, y div 256, size, brown)

fun drawShot (panel, ({x, y, ...} : flying, _)) =
  dot (panel, x div 256, y div 256, yellow)

fun drawScore (panel, score) =
  if score = 0 then ()
  else (dot (panel, score - 1, 0, green); drawScore (panel, score - 1))

(* How far apart two places are, the short way, which can lead over the edge. *)
fun apart (a, b, all) =
  let val far = Int.abs (a - b) in Int.min (far, all - far) end

(* Whether two things are less than so many LEDs apart.  That is Pythagoras,
   without the root. *)
fun touch (a : flying, b : flying, leds) =
  let
    val across = apart (#x a, #x b, wide)
    val down = apart (#y a, #y b, high)
    val reach = leds * 256
  in
    across * across + down * down < reach * reach
  end

(* What is left of a rock that is hit. *)
fun pieces ({x, y, dx, dy} : flying, size) : (flying * int) list =
  if size = 1 then []
  else [({x = x, y = y, dx = dx - dy, dy = dy + dx}, size - 2),
        ({x = x, y = y, dx = dx + dy, dy = dy - dx}, size - 2)]

(* The rocks of a wave come from the place that is farthest from the ship. *)
fun newRocks ({x, y, ...} : flying, wave, tick) =
  let
    val there = {x = x + wide div 2, y = y + high div 2, dx = 0, dy = 0}
    fun rock i = (faster (there, 8 * i + tick mod 5 + 2, wave + 3), 5)
  in
    List.tabulate (Int.min (wave + 1, 4), rock)
  end

(* A ring of fire grows out of the ship, and a dark one follows it. *)
fun burst (panel, x, y, far) =
  if far = 18 then ()
  else
    ( ring (panel, x, y, far, if far < 14 then orange else dark)
    ; if far > 3 then ring (panel, x, y, far - 4, dark) else ()
    ; ignore (ColorLed.show panel)
    ; Process.sleep (Time.fromMilliseconds 30)
    ; burst (panel, x, y, far + 1) )

val start = {x = wide div 2, y = high div 2, dx = 0, dy = 0}

(* One game, which gives its score. *)
fun play (panel, turn, push, ship, heading, rocks, shots, tick, score, wave) =
  let
    val heading = if Button.down turn then heading + 1 else heading
    val isPushed = Button.down push
    val ship = fly (if isPushed then faster (ship, heading, 1) else ship)
    val (rocks, wave) =
      if List.null rocks then (newRocks (ship, wave + 1, tick), wave + 1)
      else (rocks, wave)
    val rocks = List.map (fn (rock, size) => (fly rock, size)) rocks

    val shots = List.map (fn (shot, frames) => (fly shot, frames - 1)) shots
    val shots = List.filter (fn (_, frames) => frames > 0) shots
    val shots =
      if tick mod 10 = 0 then (faster (ship, heading, 64), 12) :: shots
      else shots

    fun meet ((rock, size), (shot, _)) = touch (rock, shot, size + 1)
    fun isHit rock = List.exists (fn shot => meet (rock, shot)) shots
    val (hit, whole) = List.partition isHit rocks
    fun isSpent shot = List.exists (fn rock => meet (rock, shot)) hit
    val shots = List.filter (fn shot => not (isSpent shot)) shots
    val rocks = List.concat (List.map pieces hit) @ whole
    val score = score + List.length hit
  in
    clear (panel, 0);
    List.app (fn rock => drawRock (panel, rock)) rocks;
    List.app (fn shot => drawShot (panel, shot)) shots;
    drawShip (panel, #x ship div 256, #y ship div 256, heading, isPushed);
    drawScore (panel, score);
    ignore (ColorLed.show panel);
    Process.sleep (Time.fromMilliseconds 30);
    if List.exists (fn (rock, size) => touch (ship, rock, size + 1)) rocks then
      (burst (panel, #x ship div 256, #y ship div 256, 1); score)
    else
      play (panel, turn, push, ship, heading, rocks, shots, tick + 1, score, wave)
  end

fun games (panel, turn, push) =
  let
    val score = play (panel, turn, push, start, 0, [], [], 0, 0, 0)
  in
    Log.line ("score " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (panel, turn, push)
  end

fun main {panel : ColorLed.strip, turn : Pin.input, push : Pin.input} =
  games (panel, turn, push)
```

**New:** `newRocks`, which was a list, `burst`, `games`, `wave`, and the end of `play`.

- **`play` ends now.** If a rock touches the ship, it does not call itself again. It gives back the score, and `games`,
  which called it, says it in a line of text, waits and plays once more.
- **`newRocks` is a function now.** It puts the rocks where the ship is not, half a panel away in both directions. In
  each wave there is one more, up to four, and each has a harder push. The first wave always flies the same way. Where
  a later one flies to depends on `tick`, that is, on when you cleared the one before it.
- `"score " ^ Int.toString score` joins two texts.

The first three waves are 63 hits. So whoever fills the green row, which has 64 LEDs, has seen the fourth.

**Try it:** put `Int.min (wave, 4)` in the place of `Int.min (wave + 1, 4)`. The first wave is a single rock, which is
easier. Then look for the number that you would change, to make it harder.

## On a real panel

The board of this page is a Pimoroni Interstate 75 W, whose chip is an RP2350. Its buttons A and B are on the board. It
plugs into the socket of a panel of 64 by 32 LEDs, called HUB75, and the panel's power leads go to the terminals on
the board.

**The download of SML/M 0.1 keeps that panel dark for now.** For whoever builds the firmware from SML/M's source there
is a test build that draws on the panel, `make firmware-rp2350-panel-test`. Before you hold the button BOOT to load any
firmware, take the panel off: while the board waits for a file, the panel can light up with whatever it holds. [The
board's page](../interstate75w.md) says more on loading.

Nobody has played this game on a real panel yet. If your rocks are not brown there, and the ship's tail is green, your
panel has its colors in another order: write `order = "rbg"` after `pixels = 2048`, as [a page of its
own](../language/color-lights.md) explains.

With a Raspberry Pi Pico and a small screen there is a relative of this game that needs no test build: [a ship among
rocks](../language/games.md#a-ship-among-rocks), with four buttons and a sound.

## What next

- Give the player three ships. `play` is handed one more number, `ships`, and `games` begins with 3. Where `play` gives
  back the score, it does so only if that was the last ship. Otherwise it calls itself with `ships - 1`, with `start`,
  with `[]` for the rocks and the shots, and with `wave - 1`, so that the same wave comes again.
- [Lists, and values together](../language/the-language.md#lists) has more of what the steps used.
- [A small game on a small screen](../language/games.md) has other games, each a program that you can change.
