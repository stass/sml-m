(* Servo: a hobby servo on a PWM output.  The servo reads the width of a pulse
   that comes 50 times a second: 0.5 ms is one end of its travel and 2.5 ms the
   other.  A servo with other ends has them in the two numbers below. *)
structure Servo :> sig
  (* The width in nanoseconds of the pulse for an angle in degrees, which is held
     to 0 to 180. *)
  val width : int -> int

  (* Turns the servo to an angle in degrees, held to 0 to 180.  Once it returns
     the output has taken the pulse; the servo turns there as fast as it can, and
     nothing tells when it has. *)
  val set : Pwm.output * int -> unit
end = struct
  val period = 20000000          (* 20 ms, in nanoseconds *)
  val least = 500000             (* the pulse at 0 degrees *)
  val most = 2500000             (* the pulse at 180 degrees *)

  fun width degrees =
    least + Int.max (0, Int.min (180, degrees)) * (most - least) div 180

  (* An output that cannot make a servo's pulse ends the process here, and goes to
     the end that its line of the project file states. *)
  fun set (servo, degrees) =
    case Pwm.set (servo, period, width degrees) of
      Ok () => ()
    | Err Pwm.Set.Range => General.unreachable ()
end
