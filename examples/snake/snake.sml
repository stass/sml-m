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
