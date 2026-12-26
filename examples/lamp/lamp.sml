(* A lamp whose brightness a phone sets, from 0 to 255. *)

datatype message = Changed

val step = 4000            (* nanoseconds of light for each of the 255 steps *)
val period = 255 * step    (* about a thousandth of a second *)

fun shine (led, brightness, inbox) =
  case Process.receive inbox of
    Changed =>
      ( case Bluetooth.read brightness of
          <<n:u8>> => ignore (Pwm.set (led, period, U8.toInt n * step))
        | _ => ()            (* no byte: nothing written yet *)
      ; shine (led, brightness, inbox) )

fun main ({led : Pwm.output, brightness : Bluetooth.characteristic}, inbox) =
  ( Process.watch (brightness, inbox, Changed)
  ; shine (led, brightness, inbox) )
