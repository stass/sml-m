(* A servo that turns as far as the knob is turned. *)

(* The knob's reading, 0 to 65535, as an angle from 0 to 180 degrees. *)
fun angle reading = reading * 180 div 65535

fun follow (knob, servo) =
  ( Servo.set (servo, angle (Analog.read knob))
  ; Process.sleep (Time.fromMilliseconds 20)
  ; follow (knob, servo) )

fun main ({knob : Analog.input, servo : Pwm.output}, _) = follow (knob, servo)
