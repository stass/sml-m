(* A marble on the 25 LEDs of the micro:bit V2: tilt the board, and it rolls to the edge
   that is lowest. *)

(* The least pull that rolls it, in thousandths of the earth's: a tilt of some ten
   degrees. *)
val steep = 180

fun rolled (place, pull) =
  if pull > steep then Int.min (place + 1, 4)
  else if pull < ~steep then Int.max (place - 1, 0)
  else place

(* The picture of one lit LED: x counts from 0 at the left, y from 0 at the top. *)
fun dot (x, y) =
  Grid.picture (List.tabulate (5, fn row =>
    String.implode (List.tabulate (5, fn col =>
      if col = x andalso row = y then #"1" else #"0"))))

(* A screen that is full for the moment shows the marble at its next step, and one
   whose process has ended stays dark while the marble rolls on. *)
fun show place = ignore (Grid.show (Services.screen, dot place))

(* Starts the board's own motion sensor, once a second until it answers, and says once why
   it does not. *)
fun find sensor = Registers.wait (sensor, Lsm303agr.start, Lsm303agr.explain)

(* A step twelve times a second.  The sensor tells how the board is pulled to the right
   and to the top.  One that fails may have lost its power, and is started again. *)
fun roll (sensor, started, (x, y)) =
  case Lsm303agr.read started of
    Ok {x = right, y = top, z = _} =>
      let val place = (rolled (x, right), rolled (y, ~top))
      in
        show place;
        Process.sleep (Time.fromMilliseconds 80);
        roll (sensor, started, place)
      end
  | Err _ => roll (sensor, find sensor, (x, y))

fun marble {sensor : Lsm303agr.sensor} =
  ( show (2, 2)
  ; roll (sensor, find sensor, (2, 2)) )
