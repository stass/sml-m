(* Drive a road that runs to the horizon and bends.  A bend pushes the car to its outer side,
   and two buttons steer against that.  The car gets faster and faster, but on the grass it
   slows down.  The game ends at a car ahead, and the score is the way made. *)

val rows = 24                  (* of dots, from the horizon down to the bottom *)
val lowest = rows - 1          (* the rows of the road are 0 to this one *)
val horizon = 64 - rows

(* The place of your car is how far it is from the middle of the road, in sixteenths of a dot,
   so that a bend can push it a little. *)
val steer = 48                 (* for each frame *)
val farthestAside = 16 * 56    (* there the car touches the side of the screen *)

(* The speed is what each frame adds to the way.  A distance is counted in larger steps: 64 of
   the way are 1 of a distance. *)
val fastest = 640
val bendLength = 32000         (* the way from one bend to the next *)
val farthest = 440             (* the distance of a new car, just below the horizon *)

val hills = Screen.lines (128, 16,
  [[(0, 15), (127, 15)], [(0, 9), (14, 4), (30, 13), (52, 2), (66, 11), (84, 6), (100, 13), (127, 3)]])

val ownCar = Screen.picture
  ["00001111111110000", "00011000000011000", "00110000000001100", "01111111111111110",
   "11111111111111111", "10011111111111001", "10011111111111001", "11111111111111111",
   "11110000000001111", "11110000000001111"]
val carX = 8                   (* from the left side of the car to its middle *)

(* A car ahead, from its middle to its side so many dots wide: a roof, a body and two wheels. *)
fun carAhead side =
  let val roof = side div 2 and right = 2 * side in
    Screen.lines (right + 1, side + 2,
      [[(roof, 0), (right - roof, 0), (right, roof), (right, side), (0, side), (0, roof), (roof, 0)],
       [(0, roof), (right, roof)],
       [(0, side + 1), (side div 3, side + 1)], [(right - side div 3, side + 1), (right, side + 1)]])
  end
val carsAhead = Vector.tabulate (9, carAhead)

(* The middle of the road in one of its rows, and half of its width there.  A bend moves the
   far rows most, and the lowest one not at all. *)
fun middle (bend, row) =
  let val up = lowest - row in 64 + bend * up * up div (lowest * lowest) end
fun half row = 3 + 46 * row div lowest

(* The row in which a distance is seen.  Things far away are close together there. *)
fun rowOf distance = 40 * rows div (distance + 40) - 1

(* An edge of the road has points in eight rows, and straight lines between them.  That looks
   as round as a point in each row, and is less work. *)
val edgeRows = List.tabulate (8, fn i => i * lowest div 7)

(* The two edges of the road, and six marks along its middle, which come nearer with the way. *)
fun road (bend, way) =
  let
    fun edge side = List.map (fn row => (middle (bend, row) + side * half row, row)) edgeRows
    fun point distance =
      let val row = rowOf (Int.max (0, distance)) in (middle (bend, row), row) end
    fun mark i =
      let val near = 40 * i + 20 - way div 64 mod 40 in [point near, point (near + 20)] end
  in
    Screen.lines (128, rows, edge ~1 :: edge 1 :: List.tabulate (6, mark))
  end

(* A car ahead is its distance and its lane: ~1, 0 or 1.  Once it is behind you, a new one
   comes. *)
fun newCar distance = (distance, Random.below 3 - 1)
fun move by (distance, lane) =
  let val nearer = distance - by in
    if nearer < 0 then newCar (nearer + farthest) else (nearer, lane)
  end

(* What is seen of a car ahead: it is larger in a lower row. *)
fun seen bend (distance, lane) =
  let
    val row = rowOf distance
    val side = half row div 6
  in
    (middle (bend, row) + lane * half row * 2 div 3 - side, horizon + row - side - 1,
     Vector.sub (carsAhead, side))
  end

(* One frame, and then the next.  When the game is over, this gives the score. *)
fun play (screen, left, right, speaker, place, speed, way, bend, nextBend, cars) =
  let
    val isLeft = Button.down left
    val isRight = Button.down right
    val steered = if isLeft then place - steer else if isRight then place + steer else place
    val place = Int.max (~farthestAside, Int.min (steered - bend * speed div 1024, farthestAside))
    (* One wheel over the edge of the road is enough. *)
    val isOnGrass = Int.abs place > 16 * (half lowest - 5)
    val speed = if isOnGrass then speed * 15 div 16 else Int.min (speed + 1, fastest)
    val wayBefore = way
    val way = wayBefore + speed
    val isNewBend = way div bendLength > wayBefore div bendLength
    val nextBend = if isNewBend then 24 * (Random.below 5 - 2) else nextBend
    (* The far end of the road goes to its new place by a dot in each frame. *)
    val bend = bend + Int.sign (nextBend - bend)
    (* The cars ahead drive half as fast as you, so they come nearer by half of the way. *)
    val cars = List.map (move (way div 128 - wayBefore div 128)) cars
    val own = (64 + place div 16 - carX, 53, ownCar)
    (* A car ahead can be hit only once it is beside yours. *)
    fun isHit (car as (distance, _)) = distance < 8 andalso Screen.overlap (own, seen bend car)
    val score = way div 2048
  in
    (* The motor hums higher the faster it goes. *)
    Tone.set (speaker, 100 + speed div 2);
    Screen.frame (screen,
      (0, 0, Screen.text (Screen.small, Int.toString score)) :: own ::
      List.map (seen bend) cars @ [(0, horizon, road (bend, way)), (0, horizon - 16, hills)]);
    if List.exists isHit cars then score
    else play (screen, left, right, speaker, place, speed, way, bend, nextBend, cars)
  end

(* One game after another.  Each begins with a slow car on a straight road. *)
fun games (screen, left, right, speaker) =
  let
    val cars = [newCar 220, newCar farthest]
    val score = play (screen, left, right, speaker, 0, 200, 0, 0, 24, cars)
  in
    Tone.melody (speaker, [(220, 100), (110, 100), (55, 300)]);
    Screen.print (screen, "Game over\nscore " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (screen, left, right, speaker)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input, speaker : Pwm.output} =
  games (Screen.create oled, left, right, speaker)
