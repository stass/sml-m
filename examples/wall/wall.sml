(* Break the wall.  The ball takes out each brick that it touches, and the trackball moves the
   bat that keeps it in the air.  A game has three balls. *)

val white = Color.rgb (255, 255, 255)
val ballPicture = Screen.picture
  ["00111100", "01111110", "11111111", "11111111", "11111111", "11111111", "01111110", "00111100"]
val ballSpeed = 4
val batWidth = 48
val batPicture = Screen.box (batWidth, 6, white)
val batY = 228
val batStep = 12

(* A row of ten bricks, so many dots from the top.  A brick has 30 dots of the 32 from one to
   the next, which leaves a gap. *)
fun row (y, color) =
  List.tabulate (10, fn column => (32 * column + 1, y, Screen.box (30, 8, color)))

val wholeWall = List.concat
  [row (24, Color.rgb (255, 60, 60)), row (34, Color.rgb (255, 170, 0)),
   row (44, Color.rgb (60, 200, 60)), row (54, Color.rgb (60, 130, 255))]

(* One frame, and then the next.  Once the ball is lost or no brick is left, this gives the
   wall as it is then. *)
fun play (screen, left, right, batX, (x, y), (dx, dy), wall, (leftBefore, rightBefore)) =
  let
    (* The trackball has a sensor for each side.  It goes from high to low, or back, at each
       step that the ball under your finger makes to that side. *)
    val leftNow = Pin.read left
    val rightNow = Pin.read right
    val batX = if leftNow <> leftBefore then Int.max (batX - batStep, 0) else batX
    val batX =
      if rightNow <> rightBefore then Int.min (batX + batStep, 320 - batWidth) else batX
    val ball = (x, y, ballPicture)
    val bat = (batX, batY, batPicture)
    val (hitBricks, wall) = List.partition (fn brick => Screen.overlap (ball, brick)) wall
    val score = Int.toString (List.length wholeWall - List.length wall)
    val isHit = Screen.overlap (ball, bat)
    (* The bat aims: its middle sends the ball straight up, and its ends send it to the side.
       Int.quot divides like div, but both sides of 0 alike.  The ball is 8 dots wide, so its
       middle is at x + 4, and at 312 it is at the right edge. *)
    val dx =
      if isHit then Int.quot (x + 4 - batX - batWidth div 2, 6)
      else if x <= 0 then Int.abs dx
      else if x >= 312 then ~(Int.abs dx)
      else dx
    val dy =
      if isHit then ~ballSpeed
      else if y <= 0 then ballSpeed
      else if List.null hitBricks then dy
      else ~dy
  in
    Screen.frame (screen, (0, 0, Screen.text (Screen.medium, score)) :: bat :: ball :: wall);
    if y >= 240 orelse List.null wall then wall
    else play (screen, left, right, batX, (x + dx, y + dy), (dx, dy), wall, (leftNow, rightNow))
  end

(* So many balls, one after another, at the same wall.  Each comes up from the middle, straight
   or a little to a side, by chance. *)
fun balls (screen, left, right, wall, count) =
  let
    val batX = (320 - batWidth) div 2
    val levels = (Pin.read left, Pin.read right)
    val wall =
      play (screen, left, right, batX, (156, 200), (Random.below 7 - 3, ~ballSpeed), wall, levels)
  in
    if count = 1 orelse List.null wall then wall
    else balls (screen, left, right, wall, count - 1)
  end

fun games (screen, left, right) =
  let
    val wall = balls (screen, left, right, wholeWall, 3)
    val score = List.length wholeWall - List.length wall
  in
    Screen.print (screen, if List.null wall then "You broke the wall!"
                          else "Game over\nscore " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (screen, left, right)
  end

fun main {bus : Spi.device, command : Pin.output, light : Pin.output,
          left : Pin.input, right : Pin.input} =
  let val screen = Screen.createColor (Screen.tdeck, {bus = bus, command = command}) in
    (* The light behind the glass is off until the wall is there to see. *)
    Screen.frame (screen, wholeWall);
    Pin.set (light, true);
    games (screen, left, right)
  end
