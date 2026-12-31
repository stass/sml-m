(* Fly through the gaps.  The flier falls by itself, and each press of the
   button lifts it.  Walls come from the right, and each one passed is a
   point.  The game ends at a wall or on the ground. *)

val white = Color.rgb (255, 255, 255)
val flierPicture = Screen.picture
  ["110000000", "011100000", "011111100",
   "001111111", "011110000", "110000000"]
val flierX = 24
val wallWidth = 8
val wallSpeed = 2
val gapHeight = 26
val lift = ~9

(* A wall is the place of its left side and the row where its gap begins,
   by chance. *)
fun newWall x = (x, 4 + Random.below 31)

(* A wall comes nearer in each frame.  Once it has left the screen, a new
   one comes. *)
fun move (x, gap) =
  if x <= ~wallWidth then newWall 128 else (x - wallSpeed, gap)

(* The one frame in which the right side of a wall gets behind the
   flier. *)
fun isPassed (x, _) =
  x + wallWidth <= flierX andalso x + wallWidth + wallSpeed > flierX

(* What is seen of a wall: a box above its gap and one below it. *)
fun boxes (x, gap) =
  [(x, 0, Screen.box (wallWidth, gap, white)),
   (x, gap + gapHeight,
    Screen.box (wallWidth, 64 - gap - gapHeight, white))]

(* One frame, and then the next.  When the game is over, this gives the
   score.  The height is in quarters of a dot from the top, so that a fall
   can begin slowly. *)
fun play (screen, button, speaker, height, speed, walls, score, wasDown) =
  let
    val isDown = Button.down button
    (* One press is one lift, however long the button is held.  Without one
       the flier falls, faster in each frame. *)
    val speed = if isDown andalso not wasDown then lift else speed + 1
    val height = Int.max (height + speed, 0)
    val flier = (flierX, height div 4, flierPicture)
    val walls = List.map move walls
    val wallBoxes = List.concat (List.map boxes walls)
    val isPoint = List.exists isPassed walls
    val score = if isPoint then score + 1 else score
    val scoreText = (0, 0, Screen.text (Screen.small, Int.toString score))
    (* The flier is 6 dots high, so below row 58 it is in the ground. *)
    val isOver =
      height div 4 > 58
      orelse List.exists (fn box => Screen.overlap (flier, box)) wallBoxes
  in
    (* A beep of one frame at each wall passed. *)
    Tone.set (speaker, if isPoint then 988 else 0);
    Screen.frame (screen, scoreText :: flier :: wallBoxes);
    if isOver then score
    else
      play (screen, button, speaker, height, speed, walls, score, isDown)
  end

(* One game after another.  Each begins with a lift.  The button counts as
   held before, so one still held from the last game does not lift the
   flier again. *)
fun games (screen, button, speaker) =
  let
    val walls = [newWall 128, newWall 196]
    val score = play (screen, button, speaker, 96, lift, walls, 0, true)
  in
    Screen.print (screen, "Game over\nscore " ^ Int.toString score);
    Tone.melody (speaker, [(660, 100), (440, 100), (220, 300)]);
    Process.sleep (Time.fromSeconds 2);
    games (screen, button, speaker)
  end

fun main {button : Pin.input, oled : I2c.device, speaker : Pwm.output} =
  games (Screen.create oled, button, speaker)
