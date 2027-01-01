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

(* What can be heard.  A brick comes with how many dots it is from the top. *)
datatype event = Bat | Side | Brick of int | Lost | Broken

(* Three notes, one after another. *)
fun tune pitches = Sound.row (List.map (fn pitch => Sound.tone (pitch, 80)) pitches)

(* The higher a brick, the higher its pop.  The speaker takes a quarter of a second at once, and no
   sound here is longer, so the game never waits for one. *)
fun noise event =
  case event of
    Bat => Sound.tone (440, 20)
  | Side => Sound.tone (220, 10)
  | Brick y => let val pitch = 1040 - 10 * y in Sound.sweep (pitch, 2 * pitch, 40) end
  | Lost => tune [392, 330, 262]
  | Broken => tune [523, 659, 784]

(* One frame, and then the next.  Once the ball is lost or no brick is left, this gives the
   wall as it is then. *)
fun play (screen, speaker, left, right, batX, (x, y), (dxBefore, dyBefore), wall,
          (leftBefore, rightBefore)) =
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
      else if x <= 0 then Int.abs dxBefore
      else if x >= 312 then ~(Int.abs dxBefore)
      else dxBefore
    val dy =
      if isHit then ~ballSpeed
      else if y <= 0 then ballSpeed
      else if List.null hitBricks then dyBefore
      else ~dyBefore
    val event =
      if y >= 240 then SOME Lost
      else if List.null wall then SOME Broken
      else if isHit then SOME Bat
      else
        case hitBricks of
          (_, brickY, _) :: _ => SOME (Brick brickY)
        | [] => if dx <> dxBefore orelse dy <> dyBefore then SOME Side else NONE
  in
    Option.app (fn event => Sound.start (speaker, noise event)) event;
    Screen.frame (screen, (0, 0, Screen.text (Screen.medium, score)) :: bat :: ball :: wall);
    case event of
      SOME Lost => wall
    | SOME Broken => wall
    | _ =>
        play (screen, speaker, left, right, batX, (x + dx, y + dy), (dx, dy), wall,
              (leftNow, rightNow))
  end

(* So many balls, one after another, at the same wall.  Each comes up from the middle, straight
   or a little to a side, by chance. *)
fun balls (screen, speaker, left, right, wall, count) =
  let
    val batX = (320 - batWidth) div 2
    val levels = (Pin.read left, Pin.read right)
    val wall =
      play (screen, speaker, left, right, batX, (156, 200), (Random.below 7 - 3, ~ballSpeed), wall,
            levels)
  in
    if count = 1 orelse List.null wall then wall
    else balls (screen, speaker, left, right, wall, count - 1)
  end

fun games (screen, speaker, left, right) =
  let
    val wall = balls (screen, speaker, left, right, wholeWall, 3)
    val score = List.length wholeWall - List.length wall
  in
    Screen.print (screen, if List.null wall then "You broke the wall!"
                          else "Game over\nscore " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (screen, speaker, left, right)
  end

fun main {bus : Spi.device, command : Pin.output, light : Pin.output,
          left : Pin.input, right : Pin.input, speaker : Sound.speaker} =
  let val screen = Screen.createColor (Screen.tdeck, {bus = bus, command = command}) in
    (* The light behind the glass is off until the wall is there to see. *)
    Screen.frame (screen, wholeWall);
    Pin.set (light, true);
    games (screen, speaker, left, right)
  end
