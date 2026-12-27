(* A marble on the 25 LEDs of the micro:bit V2: tilt the board, and it rolls to the edge
   that is lowest. *)

(* The board's own motion sensor, the part LSM303AGR.  It tells how it is pulled along the
   board: the earth pulls at 16384, all of it on x with the right edge straight down, and
   on y with the bottom edge down. *)
structure Motion =
struct
  (* It starts asleep.  Register 0x20 has it measure 100 times a second, all three axes. *)
  fun wake sensor =
    I2c.exchange (sensor, 0, fn w => Buffer.buildInto (w, <<0x20:u8, 0x57:u8>>))

  (* The four bytes from register 0x28 are x and y.  The 0x80 beside the register's number
     asks for more than one byte. *)
  fun ask sensor =
    I2c.exchange (sensor, 4, fn w => Buffer.buildInto (w, <<0xA8:u8>>))

  (* The two; or none, when what it answers is that it is awake. *)
  fun answer sensor =
    I2c.answer (sensor, fn reply =>
      case reply of
        <<x:i16le, y:i16le>> => SOME (I16.toInt x, ~ (I16.toInt y))
      | _ => NONE)
end

datatype message = Tick | Answered

val steep = 3000   (* the least pull that rolls it: a tilt of some ten degrees *)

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

(* A sensor that does not answer may have lost its power: it is woken again. *)
fun roll (sensor, awake, x, y, inbox) =
  case Process.receive inbox of
    Tick =>
      ( ignore (if awake then Motion.ask sensor else Motion.wake sensor)
      ; roll (sensor, awake, x, y, inbox) )
  | Answered =>
      ( case Motion.answer sensor of
          Ok (SOME (right, down)) =>
            let
              val x = rolled (x, right)
              val y = rolled (y, down)
            in
              show (x, y);
              roll (sensor, true, x, y, inbox)
            end
        | Ok NONE => roll (sensor, true, x, y, inbox)
        | Err I2c.Answer.Empty => roll (sensor, awake, x, y, inbox)
        | Err _ => roll (sensor, false, x, y, inbox) )

fun marble ({sensor : I2c.device}, inbox) =
  ( show (2, 2)
  ; Process.watch (sensor, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromMilliseconds 80, Tick)
  ; roll (sensor, false, 2, 2, inbox) )
