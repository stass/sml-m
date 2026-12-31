(* A ship among rocks.  Two buttons turn it, one pushes it and one shoots.  A rock that is hit
   breaks into two smaller ones, and each hit is a point.  When no rock is left, faster ones
   come.  The game ends when a rock hits the ship. *)

(* Sixteen headings, a sixteenth of a turn apart, and 0 is up: the sine of each, times 256. *)
val sines = Vector.fromList
  [0, 98, 181, 237, 256, 237, 181, 98, 0, ~98, ~181, ~237, ~256, ~237, ~181, ~98]
fun sine heading = Vector.sub (sines, heading mod 16)
fun cosine heading = sine (heading + 4)

(* A shape is a picture with half its width, which is how far its middle is from its edges.
   This is the ship in each heading: its corners are turned about the middle. *)
fun turn heading (x, y) =
  (4 + (x * cosine heading - y * sine heading + 128) div 256,
   4 + (x * sine heading + y * cosine heading + 128) div 256)
val shipShapes = Vector.tabulate (16, fn heading =>
  (4, Screen.lines (9, 9,
    [List.map (turn heading) [(0, ~4), (3, 3), (0, 1), (~3, 3), (0, ~4)]])))

(* A rock has eight corners, which are in eighths of half its width from the middle. *)
fun rockShape half =
  let fun corner (x, y) = (half + x * half div 8, half + y * half div 8) in
    (half, Screen.lines (2 * half + 1, 2 * half + 1, [List.map corner
      [(~3, ~8), (4, ~7), (8, ~2), (6, 4), (1, 8), (~5, 6), (~8, 1), (~6, ~4), (~3, ~8)]]))
  end
val rockShapes = [rockShape 8, rockShape 5, rockShape 3]

val white = Color.rgb (255, 255, 255)
val shotShape = (1, Screen.box (2, 2, white))
(* The part of the ship that a rock can hit, since the corners of its picture are empty. *)
val hullShape = (2, Screen.box (5, 5, white))

(* What flies has a place, which is that of its middle, and a speed, both in parts of a dot,
   256 to a dot, so that it can be slow.  What leaves the screen on one side comes in on the
   other: that is mod. *)
fun fly (x, y, dx, dy) = ((x + dx) mod (128 * 256), (y + dy) mod (64 * 256), dx, dy)
fun thing ((x, y, _, _), (half, picture)) = (x div 256 - half, y div 256 - half, picture)
fun touches (thing, things) = List.exists (fn other => Screen.overlap (thing, other)) things

(* The speed of so many eighths of a dot in each frame, toward a heading. *)
fun toward (heading, eighths) =
  (sine heading * eighths div 8, ~(cosine heading) * eighths div 8)

(* A rock is what flies, and a list of its shape and those of the smaller rocks.  A new one
   comes far from the ship, and is faster in each wave.  Its place may be past the edge, until
   it flies. *)
fun newRock (shipX, wave) =
  let val (dx, dy) = toward (Random.below 16, wave + 3) in
    ((shipX + (48 + Random.below 32) * 256, Random.below 64 * 256, dx, dy), rockShapes)
  end
fun flyRock (flight, shapes) = (fly flight, shapes)
fun rockThing (flight, shapes) = thing (flight, List.hd shapes)

(* What is left of a rock that is hit: two smaller ones, one to each side of its way and a
   little faster, or nothing of the smallest. *)
fun pieces ((x, y, dx, dy), shapes) =
  case List.tl shapes of
    [] => []
  | smaller =>
      [((x, y, dx - dy div 2, dy + dx div 2), smaller),
       ((x, y, dx + dy div 2, dy - dx div 2), smaller)]

(* A shot is what flies, and the number of frames that it has left.  It has the ship's own speed
   too, so a fast ship does not catch up with it. *)
fun newShot ((x, y, dx, dy), heading) =
  let val (moreX, moreY) = toward (heading, 32) in ((x, y, dx + moreX, dy + moreY), 20) end
fun flyShot (flight, frames) = (fly flight, frames - 1)
fun shotThing (flight, _) = thing (flight, shotShape)

(* The ship drifts on, and a push makes it faster toward its heading.  A fast ship loses
   a little of its speed in each frame, so there is a limit to it; a slow one loses none. *)
fun flyShip ((x, y, dx, dy), heading, isPushed) =
  let val (moreX, moreY) = if isPushed then toward (heading, 1) else (0, 0) in
    fly (x, y, dx + moreX - Int.quot (dx, 32), dy + moreY - Int.quot (dy, 32))
  end

(* One frame, and then the next.  When the game is over, this gives the score.  The ship turns
   by half a heading in each frame, so a whole turn takes a second, and halves counts these. *)
fun play (screen, speaker, buttons, ship, halves, shots, rocks, wave, score, sound, wasDown) =
  let
    val (left, right, push, shoot) = buttons
    val halves = if Button.down left then halves - 1 else halves
    val halves = if Button.down right then halves + 1 else halves
    val heading = halves div 2
    val ship = flyShip (ship, heading, Button.down push)

    (* One press is one shot, however long the button is held. *)
    val isDown = Button.down shoot
    val isShot = isDown andalso not wasDown
    val shots = List.filter (fn (_, frames) => frames > 0) (List.map flyShot shots)
    val shots = if isShot then newShot (ship, heading) :: shots else shots
    val shotThings = List.map shotThing shots

    val (wave, rocks) =
      if List.null rocks then (wave + 1, List.tabulate (3, fn _ => newRock (#1 ship, wave + 1)))
      else (wave, rocks)
    val (hitRocks, wholeRocks) =
      List.partition (fn rock => touches (rockThing rock, shotThings)) (List.map flyRock rocks)
    (* The rocks keep their order, and the new ones go to the front. *)
    val rocks = List.concat (List.map pieces hitRocks) @ wholeRocks
    val rockThings = List.map rockThing rocks
    (* A shot that hits is seen once more, and is gone. *)
    val hitThings = List.map rockThing hitRocks
    val shots = List.filter (fn shot => not (touches (shotThing shot, hitThings))) shots

    val isHit = not (List.null hitRocks)
    val sound = if isHit then [220, 165, 110] else if isShot then [1320, 880] else sound
    val sound = Tone.next (speaker, sound)
    val score = score + List.length hitRocks
    val scoreText = (0, 0, Screen.text (Screen.small, Int.toString score))
    val shipThing = thing (ship, Vector.sub (shipShapes, heading mod 16))
  in
    Screen.frame (screen, scoreText :: shipThing :: shotThings @ rockThings);
    if touches (thing (ship, hullShape), rockThings) then score
    else play (screen, speaker, buttons, ship, halves, shots, rocks, wave, score, sound, isDown)
  end

(* One game after another.  The ship begins in the middle and stands still, and
   as there is no rock the first wave comes at once.  The button that
   shoots counts as held before, so one still held from the last game does not shoot. *)
fun games (screen, speaker, buttons) =
  let
    val (ship, halves) = ((64 * 256, 32 * 256, 0, 0), 0)
    val (shots, rocks, sound) = ([], [], [])
    val (wave, score) = (0, 0)
    val score =
      play (screen, speaker, buttons, ship, halves, shots, rocks, wave, score, sound, true)
  in
    Screen.print (screen, "Game over\nscore " ^ Int.toString score);
    Tone.melody (speaker, [(220, 100), (165, 100), (110, 300)]);
    Process.sleep (Time.fromSeconds 2);
    games (screen, speaker, buttons)
  end

fun main {left : Pin.input, right : Pin.input, push : Pin.input, shoot : Pin.input,
          oled : I2c.device, speaker : Pwm.output} =
  games (Screen.create oled, speaker, (left, right, push, shoot))
