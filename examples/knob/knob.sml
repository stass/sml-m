(* A servo that turns as far as the knob is turned. *)

(* The knob's reading, 0 to 65535, as an angle from 0 to 180 degrees. *)
fun angle reading = reading * 180 div 65535

(* Each time the servo goes a quarter of the way to the knob.  The reading of a knob that
   nobody turns goes up and down by a few degrees.  Int.quot drops what is left over, so
   a quarter of 3 degrees is 0: the servo stops where no reading is further away. *)
fun follow (knob, servo, last) =
  let val next = last + Int.quot (angle (Analog.read knob) - last, 4) in
    Servo.set (servo, next);
    Process.sleep (Time.fromMilliseconds 20);
    follow (knob, servo, next)
  end

fun main {knob : Analog.input, servo : Pwm.output} =
  follow (knob, servo, angle (Analog.read knob))
