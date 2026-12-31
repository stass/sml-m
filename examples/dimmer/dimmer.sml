(* A light that is as bright as a knob is turned. *)

val step = 15              (* nanoseconds of light for a step of the knob *)
val period = 65535 * step  (* about a thousandth of a second *)

(* The light is on for a part of each period, too fast for an eye to see, so
   it looks dim.  The knob's reading, 0 to 65535, says how large a part. *)
fun follow (knob, led) =
  (ignore (Pwm.set (led, period, Analog.read knob * step));
   Process.sleep (Time.fromMilliseconds 20);
   follow (knob, led))

fun main {knob : Analog.input, led : Pwm.output} = follow (knob, led)
