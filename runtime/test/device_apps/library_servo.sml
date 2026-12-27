(* A servo on D5 that goes where a knob on A0 says, by the library that ships: to an
   angle, and to the ends of its travel for what lies past them. *)

fun follow (_, _, 0) = ()
  | follow (knob, servo, left) =
      ( Servo.set (servo, Analog.read knob * 180 div 65535)
      ; Process.sleep (Time.fromMilliseconds 1)
      ; follow (knob, servo, left - 1) )

fun main ({knob : Analog.input, servo : Pwm.output}, _) =
  ( follow (knob, servo, 6)
  ; List.app (fn degrees => Servo.set (servo, degrees)) [~90, 0, 90, 180, 270] )
