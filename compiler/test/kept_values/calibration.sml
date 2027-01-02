(* Hold the button, turn the knob to both of its ends, and let go. *)

fun angle (reading, low, high) =
  if high <= low then 90
  else (Int.min (Int.max (reading, low), high) - low) * 180 div (high - low)

(* The least and the greatest reading of the knob, as they are kept: two bytes
   each.  Bytes of another length are no pair of ends. *)
fun kept ends =
  case Store.read ends of
    <<low:u16, high:u16>> => (U16.toInt low, U16.toInt high)
  | _ => (0, 65535)

fun keep (ends, least, greatest) =
  ignore (Store.write (ends, Bytes.buildHeap
            <<(U16.fromInt least):u16, (U16.fromInt greatest):u16>>))

(* While the button is held: the least and the greatest reading seen. *)
fun learn (knob, button, least, greatest) =
  if Button.down button then
    let val reading = Analog.read knob
    in
      Process.sleep (Time.fromMilliseconds 20);
      learn (knob, button, Int.min (least, reading), Int.max (greatest, reading))
    end
  else (least, greatest)

fun follow (knob, servo, button, ends) =
  ( if Button.down button then
      let
        val reading = Analog.read knob
        val (least, greatest) = learn (knob, button, reading, reading)
      in
        keep (ends, least, greatest)
      end
    else ()
  ; let val (low, high) = kept ends
    in Servo.set (servo, angle (Analog.read knob, low, high)) end
  ; Process.sleep (Time.fromMilliseconds 20)
  ; follow (knob, servo, button, ends) )

fun main {knob : Analog.input, servo : Pwm.output, button : Pin.input,
          ends : Store.bytes} =
  follow (knob, servo, button, ends)
