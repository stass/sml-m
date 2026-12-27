(* Every wave that a library which ships can ask of an output: each degree of a
   servo.  An output that does not make one ends the process at the library's line. *)

fun each (set, value, last) =
  if value > last then () else (set value; each (set, value + 1, last))

fun main ({servo : Pwm.output}, _) = each (fn degrees => Servo.set (servo, degrees), 0, 180)
