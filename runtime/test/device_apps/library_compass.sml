(* The compass of a micro:bit that the app runners play, by the library that ships: a board
   with a field of its own is turned in the earth's, and where its top edge points is asked
   in eight directions, flat and tilted, beside what the turns say; then it stands up, a
   magnet passes, and each sensor fails.  A wrong answer is a fault.

   What the sensors would read is worked out here from the turns, with the axes that the
   part's maker draws and how the part lies on the board. *)

fun holds true = ()
  | holds false = General.unreachable ()

(* ---- The board and the earth's field ---- *)

type way = {east : f32, north : f32, up : f32}

(* The ways of the board's right edge, of its top edge and out of its LEDs. *)
datatype pose = Pose of {right : way, top : way, out : way}

fun turned (degrees, {east, north, up} : way, {east = east', north = north', up = up'} : way) : way =
  let
    val angle = F32.fromInt degrees * 3.14159265 / 180.0
    val (c, s) = (F32.Math.cos angle, F32.Math.sin angle)
    fun part (a, b) = c * a + s * b
  in
    {east = part (east, east'), north = part (north, north'), up = part (up, up')}
  end
fun back {east, north, up} : way = {east = ~east, north = ~north, up = ~up}

(* Flat, the top edge so many degrees to the right of the north; then that edge lifted; then
   the right edge lowered. *)
fun pose (heading, lifted, lowered) =
  let
    val north : way = {east = 0.0, north = 1.0, up = 0.0}
    val east : way = {east = 1.0, north = 0.0, up = 0.0}
    val up : way = {east = 0.0, north = 0.0, up = 1.0}
    val (top, right) = (turned (heading, north, east), turned (heading, east, back north))
    val (top, out) = (turned (lifted, top, up), turned (lifted, up, back top))
  in
    Pose {right = turned (lowered, right, back out), top = top, out = turned (lowered, out, right)}
  end

(* A field: to the magnetic north and down, in the sensor's counts, of which one is 1.5
   thousandths of a gauss: that of San Francisco. *)
val (northward, down) : f32 * f32 = (150.0, 283.0)

fun along ({east, north, up} : way, (east', north', up')) = east * east' + north * north' + up * up'

(* What the part reads of something that acts so, on its back with x to the left and y to the
   bottom, beside what the board adds. *)
fun read (Pose {right, top, out}, acts, (x, y, z)) =
  let fun axis (way, own) = own - F32.round (along (way, acts)) in (axis (right, x), axis (top, y), axis (out, z)) end

fun told (part, register : u8, (x, y, z)) =
  holds (Result.isOk (Registers.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<register:u8, (I16.fromInt x):i16le, (I16.fromInt y):i16le, (I16.fromInt z):i16le>>),
    fn _ => SOME ())))

(* ---- The questions ---- *)

type board = {motion : I2c.device, magnet : I2c.device, compass : Compass.compass}

val own = (310, ~420, 205)
val magnets = (32300, ~32300, 32300)      (* nearly the most that the sensor counts *)

(* The heading of the board in this pose.  At rest an axis that points up reads one g, in
   16384 counts. *)
fun asked ({motion, magnet, compass} : board, own, pose) =
  ( told (motion, 0wxA8, read (pose, (0.0, 0.0, 16380.0), (0, 0, 0)))
  ; told (magnet, 0wxE8, read (pose, (0.0, northward, ~down), own))
  ; Compass.heading compass )

fun points (board, own, heading, lifted, lowered) =
  case asked (board, own, pose (heading, lifted, lowered)) of
    SOME degrees =>
      let val off = (degrees - heading + 540) mod 360 - 180
      in holds (degrees >= 0 andalso degrees < 360 andalso abs off <= 3) end
  | NONE => General.unreachable ()

fun isSilent (board, own, heading, lifted, lowered) =
  holds (not (Option.isSome (asked (board, own, pose (heading, lifted, lowered)))))

fun times (n, f : local (int -> unit)) =
  let fun from i = if i = n then () else (f i; from (i + 1)) in from 0 end

(* Turned over and over in every direction, by less than a right angle between two looks. *)
fun isTurned (board, own) =
  times (40, fn i => ignore (asked (board, own, pose (40 * i, 65 * i, 25 * i))))

fun inEightDirections (board, own) =
  times (8, fn i =>
    List.app (fn (lifted, lowered) => points (board, own, 45 * i, lifted, lowered))
      [(0, 0), (30, 0), (~30, 0), (0, 30), (0, ~30), (40, ~25), (0, 180)])

(* The fates of the next exchanges, which the last one has for all that follow: 0 whole, 1
   not acknowledged, 3 a failure of the bus, 7 whole, and then a loss of power. *)
fun fated (part, fates : bytes) =
  holds (Result.isOk (I2c.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>))))

fun main {motion : I2c.device, magnet : I2c.device} =
  let
    val board = {motion = motion, magnet = magnet, compass = Compass.start (motion, magnet)}

    (* Neither a board that lies still nor one that is turned on a table was turned enough. *)
    val () = times (10, fn _ => isSilent (board, own, 120, 0, 0))
    val () = times (24, fn i => isSilent (board, own, 40 * i, 0, 0))
    val () = isTurned (board, own)
    val () = inEightDirections (board, own)

    (* Shaken, so that it is pulled aside by nearly as much as the earth does. *)
    val () = told (motion, 0wxA8, (14000, 14000, ~16380))
    val () = holds (not (Option.isSome (Compass.heading (#compass board))))

    (* In between two of the eight, and where 359 is beside 0. *)
    val () = List.app (fn heading => points (board, own, heading, 10, ~10)) [1, 20, 70, 110, 200, 290, 340, 359]

    (* Straight up and straight down the top edge points nowhere on a map. *)
    val () = List.app (fn lifted => isSilent (board, own, 30, lifted, 0)) [90, 84, ~90, ~84]
    val () = points (board, own, 30, 55, 0)

    (* A magnet under the board for one look, and then some turns on the table, which do not
       tell what it left of the guess.  So there is no heading, and none that is wrong. *)
    val () = ignore (asked (board, (310, ~420, 805), pose (0, 0, 0)))
    val () = times (24, fn i => ignore (asked (board, own, pose (45 * i, 0, 0))))
    val () = List.app (fn lifted => isSilent (board, own, 90, lifted, 0)) [5, 10, 15, 20]
    val () = isTurned (board, own)

    (* A magnet beside the board, and behind it, gone again. *)
    val () = isSilent (board, magnets, 30, 0, 0)
    val () = isSilent (board, magnets, 50, 0, 0)
    val () = isTurned (board, own)
    val () = inEightDirections (board, own)

    fun answers () = Option.isSome (Compass.heading (#compass board))

    (* Each sensor fails at a reading, by itself or with its bus, or loses its power, and is
       started again with the next call.  What was learned stays. *)
    val () = List.app
      (fn part => List.app
        (fn fates =>
          ( fated (part, fates)
          ; isSilent (board, own, 90, 0, 0)
          ; points (board, own, 90, 0, 0) ))
        [Bytes.buildHeap <<0:u8, 1:u8, 0:u8>>, Bytes.buildHeap <<0:u8, 3:u8, 0:u8>>, Bytes.buildHeap <<7:u8, 0:u8>>])
      [motion, magnet]

    (* One that fails for longer is said once. *)
    val () = fated (magnet, Bytes.buildHeap <<1:u8>>)
    val () = times (3, fn _ => holds (not (answers ())))
    val () = fated (magnet, Bytes.buildHeap <<0:u8>>)
    val () = holds (answers ())

    (* Another part at the address of the field is told nothing. *)
    fun put (register, value) = holds (Result.isOk (Registers.write (magnet, register, value)))
    val () = fated (magnet, Bytes.buildHeap <<7:u8, 0:u8>>)
    val () = put (0wx62, 0w0)
    val () = put (0wx4F, 0wx41)
    val () = times (2, fn _ => holds (not (answers ())))
    val () = holds (case Registers.read (magnet, 0wx60, 1, fn reply => case reply of <<mode:u8>> => SOME mode | _ => NONE) of
                      Ok mode => mode = 0wx03
                    | Err _ => false)
    val () = put (0wx4F, 0wx40)
  in
    holds (answers ())
  end
