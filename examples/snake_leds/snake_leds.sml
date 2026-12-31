(* The snake on the 25 LEDs of a micro:bit V2.  It goes on by itself.
   Button A turns it to its left and B to its right.  The LED that blinks
   is an apple, and each apple makes the snake longer.  The game ends when
   it bites itself or fills the LEDs. *)

val light = Screen.box (1, 1, Color.rgb (255, 255, 255))

fun isOn (snake, thing) =
  List.exists (fn part => Screen.overlap (part, thing)) snake

(* A new apple is an LED by chance, but not one of the snake. *)
fun newApple snake =
  let val apple = (Random.below 5, Random.below 5, light) in
    if isOn (snake, apple) then newApple snake else apple
  end

(* One frame, and then the next.  The snake is a list of its LEDs, the head
   first.  When the game is over, this gives the whole snake. *)
fun play (screen, left, right, snake, (dx, dy), apple, frames,
          (wasLeft, wasRight)) =
  let
    val isLeft = Button.down left
    val isRight = Button.down right
    (* One press is one turn, however long the button is held. *)
    val turnsLeft = isLeft andalso not wasLeft
    val turnsRight = isRight andalso not wasRight
    val (dx, dy) =
      if turnsLeft then (dy, ~dx) else if turnsRight then (~dy, dx)
      else (dx, dy)
    (* These LEDs have one color, so the apple blinks: three frames lit,
       three dark. *)
    val things = if frames mod 6 < 3 then apple :: snake else snake
  in
    Screen.frame (screen, things);
    (* The snake goes on after twelve frames, and at once when it turns. *)
    if frames < 12 andalso not (turnsLeft orelse turnsRight) then
      play (screen, left, right, snake, (dx, dy), apple, frames + 1,
            (isLeft, isRight))
    else
      let
        (* What leaves the LEDs on one side comes in on the other: that is
           mod. *)
        val (x, y, _) = List.hd snake
        val head = ((x + dx) mod 5, (y + dy) mod 5, light)
        val isEaten = Screen.overlap (head, apple)
        (* The last LED goes dark, but not when there was an apple: so the
           snake grows. *)
        val rest =
          if isEaten then snake else List.take (snake, List.length snake - 1)
        val grown = head :: rest
        (* A snake on all 25 LEDs leaves no place for an apple. *)
        val isOver = isOn (rest, head) orelse List.length grown = 25
      in
        if isOver then grown
        else
          play (screen, left, right, grown, (dx, dy),
                if isEaten then newApple grown else apple, 1,
                (isLeft, isRight))
      end
  end

(* One game after another.  A snake begins with three LEDs and goes to the
   right.  Both buttons count as held before, so one still held from the last
   game does not turn it. *)
fun games (screen, left, right) =
  let
    val snake = [(2, 2, light), (1, 2, light), (0, 2, light)]
    val snake =
      play (screen, left, right, snake, (1, 0), newApple snake, 1,
            (true, true))
  in
    (* The snake stands still for a second, and then the number of its
       apples goes by. *)
    Process.sleep (Time.fromSeconds 1);
    ignore (Grid.scroll (Services.screen,
                         Int.toString (List.length snake - 3)));
    games (screen, left, right)
  end

fun main {left : Pin.input, right : Pin.input} =
  games (Screen.grid Services.screen, left, right)
