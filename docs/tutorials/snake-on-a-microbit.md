# Snake on a micro:bit

The BBC micro:bit V2 is a small computer on a board, with 25 red LEDs in a square and two buttons, A and B. That is all
that a game of Snake needs, so you wire nothing.

![A snake of four LEDs goes round a corner, and above it an apple is lit](pictures/snake-on-a-microbit-4.svg)

You make it in five steps. Each step is a whole program that you can play, and grows out of the one before it. On the
website all of them run in this page, on a drawn board, so you need no micro:bit to begin. Press its buttons with the
pointer, or click one of them once and use the keys A and B.

You can program already, in Python or the like. You need not know SML/M, the language of these programs, nor anything
of such boards: each step explains what is new in it. [SML/M for programmers](../language/for-programmers.md) has the
larger differences.

## 1. A dot

![The LED in the middle is lit](pictures/snake-on-a-microbit-1.svg)

A program has two files. The first one, the project file `snake.toml`, says what the program uses of the board:

```toml snake.toml
libraries = ["grid"]

[devices]
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

You need not write such a file by yourself, and the next step has the same one. But this is what it says. A pin is a
contact of the chip that a program switches on and off. For its 25 LEDs the board has only ten: one for each row and
one for each column. So no more than one row is lit at a time, and the rows take turns, so fast that you see them all
at once.

Somebody has to do that without a pause, and the library `grid` has it ready. Each `[[process]]` is a part of the
program that runs by itself beside the others. Here are two: `main`, which you write, and `Grid.scan`, which lights the
rows in turn and is called `screen`. All that you do is send it pictures. (The last line says how much memory it may
keep. Leave it.)

The other file, `snake.sml`, is the program. It lights one LED:

```sml snake.sml
val dot = Grid.picture ["00000",
                        "00000",
                        "00100",
                        "00000",
                        "00000"]

fun main () = ignore (Grid.show (Services.screen, dot))
```

- It begins at `main`. `fun` is Python's `def`, and what stands behind the `=` is done. `()` says that `main` is handed
  nothing.
- **`Grid.picture` makes a picture** out of a list of five texts, one for each row: `1` is a lit LED and `0` a dark
  one. The dot stands between the name of the library and that of its function, as in Python.
- `val dot = ...` gives the picture a name. A function takes what stands behind it, and several things stand in
  parentheses with commas: `Grid.show (Services.screen, dot)` sends `dot` to the process that the project file calls
  `screen`.
- `Grid.show` answers whether it could, and `ignore` drops that answer.

**Try it:** draw something of your own with more `1`s, and press Run. A heart begins with `"01010"`.

## 2. It moves

![The dot has come to the right edge](pictures/snake-on-a-microbit-2.svg)

The dot goes to the right, one LED after the other. Behind the right edge it comes back at the left one.

```sml snake.sml
(* Lights the LED in column x and row y, and no other.  Both count from 0. *)
fun show (x, y) =
  let
    fun led (column, row) = if column = x andalso row = y then "1" else "0"
    fun line row = String.concat (List.tabulate (5, fn column => led (column, row)))
  in
    ignore (Grid.show (Services.screen, Grid.picture (List.tabulate (5, line))))
  end

fun go (x, y) =
  ( show (x, y)
  ; Process.sleep (Time.fromMilliseconds 400)
  ; go ((x + 1) mod 5, y) )

fun main () = go (2, 2)
```

Start reading at the end. `main` calls `go` with the column and the row of the middle, 2 and 2, since both count from
0.

- **`go` is the loop.** It shows the dot, waits for 400 thousandths of a second, and calls itself with the next place.
  That call is the last thing it does, so it takes the place of the one before it. Nothing piles up, however long it
  runs.
- **No variable changes.** Each call of `go` has an `x` and a `y` of its own.
- **`mod 5` brings it back.** It is Python's `% 5`: behind 4 comes 0.
- `(a; b; c)` does one thing after the other. `(* *)` is a comment.

`show` makes the picture that you typed in step 1:

- `let ... in ... end` first names things, here two small functions, and then uses them between `in` and `end`. Several
  steps there have a `;` between them too.
- `led` gives the text `"1"` or `"0"` for one LED. An `if` gives a value, as `"1" if ... else "0"` does in Python. A
  single `=` compares, and `andalso` is `and`.
- `List.tabulate (5, line)` is `[line(n) for n in range(5)]`. So the picture is the five texts that `line` gives for
  the rows 0 to 4. Within `line` the same is done for the five columns, with a function that has no name:
  `fn column => ...` is `lambda column: ...`. `String.concat` joins what it gives to one text.

**Try it:** let the dot go down as well. This is the last line of `go` for it:

```sml
  ; go ((x + 1) mod 5, (y + 1) mod 5) )
```

## 3. Two buttons turn it

![Button A is held, and the dot is on its way up](pictures/snake-on-a-microbit-3.svg)

Button A turns the dot to its left, and B to its right: left and right as the dot sees them, like a driver. So A sends
it up if it goes to the right, and to the left if it goes up. This is the largest step. Here are its two new pieces,
before you see them in the program.

**The first piece is the way of the dot.** It is a pair: how many columns to the right, and how many rows down.
`(1, 0)` is to the right, and `(0, ~1)` is up, since the minus sign of a number is `~` here.

```sml
datatype press = Left | Right

fun turn (way, NONE) = way
  | turn ((dx, dy), SOME Left) = (dy, ~dx)
  | turn ((dx, dy), SOME Right) = (~dy, dx)
```

- `datatype` makes a type with two values, `Left` and `Right`, and no third. The `|` is read as "or".
- Perhaps nobody has pressed. Python has `None` for that. Here it is `NONE`, and a press that is there is marked with
  `SOME`.
- **`turn` has a line for each case**, and the first that fits is taken, as in Python's `match`. Without a press the
  way stays. With one, the line also takes the pair apart into `dx` and `dy`, and gives the turned one. So `(1, 0)` and
  `SOME Left` give `(0, ~1)`: up.

**The second piece is a process that looks at the buttons.** A game must miss no press, also not two that come quickly,
one behind the other. So the buttons get a process of their own. It looks at them a hundred times in a second, and
sends `main` a message for each press. Messages wait in a mailbox until `main` takes them, one at a time. The project
file now names the two buttons and the third process:

```toml snake.toml
libraries = ["button", "grid"]

[devices]
a = { at = "A", pull = "up" }
b = { at = "B", pull = "up" }
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

[[process]]
entry = "main"

[[process]]
entry = "buttons"

[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

A press joins the button's pin to ground, which reads as low. `pull = "up"` holds the pin high until then. The library
`button` knows that: `Button.down a` is `true` while you press.

```sml snake.sml
datatype press = Left | Right

(* Lights the LED in column x and row y, and no other.  Both count from 0. *)
fun show (x, y) =
  let
    fun led (column, row) = if column = x andalso row = y then "1" else "0"
    fun line row = String.concat (List.tabulate (5, fn column => led (column, row)))
  in
    ignore (Grid.show (Services.screen, Grid.picture (List.tabulate (5, line))))
  end

(* The LED one further on.  A way of (1, 0) is one to the right and none down. *)
fun next ((x, y), (dx, dy)) = ((x + dx) mod 5, (y + dy) mod 5)

(* The way behind a press, or the same way where there was none. *)
fun turn (way, NONE) = way
  | turn ((dx, dy), SOME Left) = (dy, ~dx)
  | turn ((dx, dy), SOME Right) = (~dy, dx)

(* The first press that comes within so many thousandths of a second, or NONE. *)
fun pressWithin (inbox, ms) =
  Process.receiveBy (inbox, Time.deadline (Time.fromMilliseconds ms))

fun go (inbox, dot, way) =
  let
    val newWay = turn (way, pressWithin (inbox, 400))
    val newDot = next (dot, newWay)
  in
    show newDot;
    go (inbox, newDot, newWay)
  end

fun main ((), inbox) = (show (2, 2); go (inbox, (2, 2), (1, 0)))

(* The process buttons: it looks at both buttons, and tells main of each press. *)
fun watch (a, b, stateA, stateB) =
  let
    val newA = Button.step (stateA, Button.down a)
    val newB = Button.step (stateB, Button.down b)
    fun tell press = ignore (Service.send (Services.main, press))
  in
    if Button.pressed newA then tell Left else ();
    if Button.pressed newB then tell Right else ();
    Process.sleep (Time.fromMilliseconds 10);
    watch (a, b, newA, newB)
  end

fun buttons {a : Pin.input, b : Pin.input} =
  watch (a, b, Button.released, Button.released)
```

What `main` does:

- **`pressWithin` waits for a press**, but for no longer than it is told. `Time.deadline` makes the moment that is so
  many thousandths of a second from now, and `Process.receiveBy` takes the next message, or gives up at that moment. So
  it gives `SOME` press or `NONE`.
- `go` is now handed three things: its mailbox, which is called `inbox`, the dot and its way. When 400 thousandths are
  over, or at once when you press, it names the new way and the new dot, shows the dot and goes on with both. So the
  dot answers your finger, and two quick presses are two turns.

What `buttons` does:

- `{a : Pin.input, b : Pin.input}` are the two pins that it is handed, by their names in the project file.
- The metal in a real button bounces: at one press it touches several times. The library looks through that. It keeps a
  state for each button, which begins as `Button.released`. `Button.step` gives the state after one more look, and
  `Button.pressed` says whether this look found a new press. It does so once, however long you hold the button.
- `Services.main` is the mailbox of the process `main`, as `Services.screen` is that of `screen`. The function that
  puts a message into one is `Service.send`, without an `s`. `else ()` does nothing.

A process that takes messages is written with two things in its parentheses, what the project file gives it and its
mailbox. `main` has no pin, so it begins with `main ((), inbox)`. `buttons` takes no messages, and is written with its
pins alone.

**Try it:** put `150` in the place of `400`. Can you still keep the dot on the edge, all the way round?

## 4. An apple, and a snake that grows

![A snake of four LEDs goes round a corner, and above it an apple is lit](pictures/snake-on-a-microbit-4.svg)

The dot finds an apple, and becomes a snake of two. All LEDs have one color, so the apple blinks and the snake does
not. The snake can pass over itself for now.

**The snake is a list of LEDs**, its head first. It moves at its two ends only: a new head comes in front, and the last
LED goes. All between stays where it is. With an apple the last LED stays too, and so the snake is one longer. This
takes the last one off:

```sml
fun shorter [] = []
  | shorter [last] = []
  | shorter (first :: rest) = first :: shorter rest
```

It has a line for each form that a list can have. An empty list, `[]`, has none to take. A list of one is empty then.
In a longer one `first` is the first LED and `rest` is the list of all others: it keeps the first, and shortens the
rest. So `::` takes a list apart on the left of the `=`. On the right it puts one together, as `[first, *rest]` does in
Python.

The project file is the one of step 3, here and in the last step. In the program the buttons and the way are as they
were. New are `same`, `isIn`, `newApple`, `shorter`, `wait` and `play`, which was `go`, and `show` lights all LEDs of a
list.

```sml snake.sml
datatype press = Left | Right

fun same ((x, y), (column, row) : int * int) = x = column andalso y = row
fun isIn (dots, dot) = List.exists (fn other => same (other, dot)) dots

(* Lights the LEDs of the list.  Each is a column and a row, from 0. *)
fun show dots =
  let
    fun led (column, row) = if isIn (dots, (column, row)) then "1" else "0"
    fun line row = String.concat (List.tabulate (5, fn column => led (column, row)))
  in
    ignore (Grid.show (Services.screen, Grid.picture (List.tabulate (5, line))))
  end

(* The LED one further on.  A way of (1, 0) is one to the right and none down. *)
fun next ((x, y), (dx, dy)) = ((x + dx) mod 5, (y + dy) mod 5)

(* The way behind a press, or the same way where there was none. *)
fun turn (way, NONE) = way
  | turn ((dx, dy), SOME Left) = (dy, ~dx)
  | turn ((dx, dy), SOME Right) = (~dy, dx)

(* An LED by chance, but none of the snake. *)
fun newApple snake =
  let val apple = (Random.below 5, Random.below 5)
  in if isIn (snake, apple) then newApple snake else apple end

(* The list without its last LED. *)
fun shorter [] = []
  | shorter [last] = []
  | shorter (first :: rest) = first :: shorter rest

(* The first press that comes within so many thousandths of a second, or NONE. *)
fun pressWithin (inbox, ms) =
  Process.receiveBy (inbox, Time.deadline (Time.fromMilliseconds ms))

(* Shows the snake for one step, and the apple for the first half of it. *)
fun wait (inbox, snake, apple) =
  ( show (apple :: snake)
  ; case pressWithin (inbox, 200) of
      NONE => (show snake; pressWithin (inbox, 200))
    | answer => answer )

fun play (inbox, head, body, apple, way) =
  let
    val snake = head :: body
    val newWay = turn (way, wait (inbox, snake, apple))
    val newHead = next (head, newWay)
    val isEaten = same (newHead, apple)
    val newBody = if isEaten then snake else shorter snake
  in
    play (inbox, newHead, newBody,
          if isEaten then newApple (newHead :: newBody) else apple, newWay)
  end

fun main ((), inbox) = play (inbox, (2, 2), [], newApple [(2, 2)], (1, 0))

(* The process buttons: it looks at both buttons, and tells main of each press. *)
fun watch (a, b, stateA, stateB) =
  let
    val newA = Button.step (stateA, Button.down a)
    val newB = Button.step (stateB, Button.down b)
    fun tell press = ignore (Service.send (Services.main, press))
  in
    if Button.pressed newA then tell Left else ();
    if Button.pressed newB then tell Right else ();
    Process.sleep (Time.fromMilliseconds 10);
    watch (a, b, newA, newB)
  end

fun buttons {a : Pin.input, b : Pin.input} =
  watch (a, b, Button.released, Button.released)
```

- `play` is handed the head and the rest of the snake, its `body`, apart. `head :: body` is all of it.
- `List.exists` is Python's `any`, so `isIn` says whether an LED is one of a list. It is a function that takes two
  things one after the other, with no comma: first the question, a function, and then the list.
- `same` compares two LEDs, number by number, since `=` takes no pairs. The compiler works out nearly all types by
  itself, but for `=` it wants to be told here. `: int * int` is the type of a pair of whole numbers: nothing is
  multiplied.
- `Random.below 5` is 0, 1, 2, 3 or 4. If the snake is there already, `newApple` tries again. (It would look for ever
  once the snake is on all 25 LEDs. In step 5 the game ends before that.)
- `wait` shows the apple for the first half of a step, and only the snake for the second. `case ... of` is Python's
  `match`: if the first half gave `NONE`, the second half follows, and any other answer, a press, is given back at
  once.

**Try it:** begin with a snake of three. This is the line for it:

```sml
fun main ((), inbox) =
  play (inbox, (2, 2), [(1, 2), (0, 2)], newApple [(2, 2), (1, 2), (0, 2)], (1, 0))
```

## 5. The end, and a new start

![The snake is over, and the number of its apples goes by: 4](pictures/snake-on-a-microbit-5.svg)

A snake that bites itself is dead. It lies still for a second, the number of its apples goes by, and the next one
begins. New are the `if` in `play`, `forget`, `games`, and the line of `main`.

```sml snake.sml
datatype press = Left | Right

fun same ((x, y), (column, row) : int * int) = x = column andalso y = row
fun isIn (dots, dot) = List.exists (fn other => same (other, dot)) dots

(* Lights the LEDs of the list.  Each is a column and a row, from 0. *)
fun show dots =
  let
    fun led (column, row) = if isIn (dots, (column, row)) then "1" else "0"
    fun line row = String.concat (List.tabulate (5, fn column => led (column, row)))
  in
    ignore (Grid.show (Services.screen, Grid.picture (List.tabulate (5, line))))
  end

(* The LED one further on.  A way of (1, 0) is one to the right and none down. *)
fun next ((x, y), (dx, dy)) = ((x + dx) mod 5, (y + dy) mod 5)

(* The way behind a press, or the same way where there was none. *)
fun turn (way, NONE) = way
  | turn ((dx, dy), SOME Left) = (dy, ~dx)
  | turn ((dx, dy), SOME Right) = (~dy, dx)

(* An LED by chance, but none of the snake. *)
fun newApple snake =
  let val apple = (Random.below 5, Random.below 5)
  in if isIn (snake, apple) then newApple snake else apple end

(* The list without its last LED. *)
fun shorter [] = []
  | shorter [last] = []
  | shorter (first :: rest) = first :: shorter rest

(* The first press that comes within so many thousandths of a second, or NONE. *)
fun pressWithin (inbox, ms) =
  Process.receiveBy (inbox, Time.deadline (Time.fromMilliseconds ms))

(* Shows the snake for one step, and the apple for the first half of it. *)
fun wait (inbox, snake, apple) =
  ( show (apple :: snake)
  ; case pressWithin (inbox, 200) of
      NONE => (show snake; pressWithin (inbox, 200))
    | answer => answer )

(* One game, which gives the number of apples. *)
fun play (inbox, head, body, apple, way) =
  let
    val snake = head :: body
    val newWay = turn (way, wait (inbox, snake, apple))
    val newHead = next (head, newWay)
    val isEaten = same (newHead, apple)
    val newBody = if isEaten then snake else shorter snake
  in
    if isIn (newBody, newHead) orelse List.length newBody = 24 then
      (show (newHead :: newBody); List.length newBody)
    else
      play (inbox, newHead, newBody,
            if isEaten then newApple (newHead :: newBody) else apple, newWay)
  end

(* Takes the presses that nobody has taken yet. *)
fun forget inbox =
  case pressWithin (inbox, 0) of NONE => () | SOME _ => forget inbox

fun games inbox =
  let val apples = play (inbox, (2, 2), [], newApple [(2, 2)], (1, 0)) in
    Process.sleep (Time.fromSeconds 1);
    ignore (Grid.scroll (Services.screen, Int.toString apples));
    forget inbox;
    games inbox
  end

fun main ((), inbox) = games inbox

(* The process buttons: it looks at both buttons, and tells main of each press. *)
fun watch (a, b, stateA, stateB) =
  let
    val newA = Button.step (stateA, Button.down a)
    val newB = Button.step (stateB, Button.down b)
    fun tell press = ignore (Service.send (Services.main, press))
  in
    if Button.pressed newA then tell Left else ();
    if Button.pressed newB then tell Right else ();
    Process.sleep (Time.fromMilliseconds 10);
    watch (a, b, newA, newB)
  end

fun buttons {a : Pin.input, b : Pin.input} =
  watch (a, b, Button.released, Button.released)
```

- **`play` ends now.** If the new head is in the body, it does not call itself again. It shows the snake once more and
  gives back the length of the body. That is the number of apples, since the snake began as a head alone. `orelse` is
  `or`. A body of 24 and a head fill the board: you have won, and nobody can have more.
- **The last LED has moved away already** when the head is looked for in the body. So a snake may follow its own tail
  as closely as it likes.
- `games` plays one game and waits for a second. `Grid.scroll` moves the number over the LEDs, and the program goes on
  when it is gone. Then `games` calls itself. `Int.toString` is `str`.
- **`forget` is there to be fair.** At the end you go on pressing for a moment, and those presses wait in the mailbox.
  They would turn the next snake before you have seen it. So `forget` takes them all and does nothing with them.
  `SOME _` is any press.

A row has five LEDs. Once you have five apples the snake is six long, and can no longer go straight on round the board:
it would run into its own tail. From there on you have to keep turning.

**Try it:** put `120` in the place of `200`, both times. That is a game for quick fingers.

## On a real micro:bit

It has to be a V2, the one with a gold logo and a speaker. You also need a USB cable that carries data.

1. [The board's page](../microbit.md#the-first-program) says how to get SML/M, and how to put it on the board. You do
   that once, by dragging a file.
2. Type `smlm new snake` and then `cd snake`. That makes a directory with two files, `snake.toml` and `snake.sml`.
3. Put your two texts into them, in the place of what is there: the program of step 5 into `snake.sml`, and the project
   file of step 3 into `snake.toml`.
4. Type `smlm run`. The program goes onto the board and starts, and from then on it starts whenever the board gets
   power.

**Nobody has played this game on a real board yet.** Programs run on a micro:bit V2, and its motion sensor works, but
nobody has written down what its LEDs show or tried its buttons. [What was tried](../tried.md) is the list. If you play
it, please say how it went.

If nothing lights, try [the heart](../microbit.md#the-first-program) of the board's page first. If that does not run
either, the cause is not your program, and [the same page](../microbit.md#when-it-does-not-work) says what to look at.

## Three changes to make

- **Faster with each apple.** Above `wait`, write `fun half snake = Int.max (80, 200 - 10 * List.length snake)`, and in
  `wait` put `half snake` in the place of both times, which are `200` if you have not changed them.
- **Walls.** Take `mod 5` out of `next`, twice. Above `play`, write
  `fun isOut (x, y) = x < 0 orelse x > 4 orelse y < 0 orelse y > 4`, and begin the `if` of `play` with
  `isOut newHead orelse`. Now the edge is deadly.
- **A face at the end.** In `games`, below the second of waiting, write
  `ignore (Grid.show (Services.screen, Grid.picture [...]));` with five rows of your own for the three dots, and below
  that one more second of waiting. Two eyes and a mouth are enough.

## What next

- [`examples/snake_leds`](../../examples/snake_leds/snake_leds.sml) is the same game made in another way, with one
  process that looks at the buttons and moves the snake. [The page on small
  games](../language/games.md#the-snake-on-a-microbit) tells how.
- [Lists, and values together](../language/the-language.md#lists) has more of what step 4 used.
- [Processes and time](../language/processes.md) says all about mailboxes.
- [The micro:bit's page](../microbit.md#what-is-on-the-board) has more to make with the board: a heart, a marble that rolls as you
  tilt it, and a thermometer that a phone can hear.
