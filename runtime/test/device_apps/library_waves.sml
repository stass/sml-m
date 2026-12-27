(* Every wave that a library which ships can ask of an output: each degree of a
   servo, and each percent of a motor, which is all that a robot asks for.  An
   output that does not make one ends the process at the library's line. *)

fun each (set, value, last) =
  if value > last then () else (set value; each (set, value + 1, last))

fun main ({servo : Pwm.output, forward : Pwm.output, back : Pwm.output}, _) =
  ( each (fn degrees => Servo.set (servo, degrees), 0, 180)
  ; each (fn percent => Motor.set ({forward = forward, back = back}, percent), ~100, 100) )
