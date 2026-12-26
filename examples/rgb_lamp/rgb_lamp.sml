(* A lamp whose color a phone sets: a byte each of red, green and blue. *)

datatype message = Changed

val step = 4000            (* nanoseconds of light for each of the 255 steps *)
val period = 255 * step    (* about a thousandth of a second *)

fun glow (led, level) = ignore (Pwm.set (led, period, U8.toInt level * step))

fun shine (red, green, blue, color, inbox) =
  case Process.receive inbox of
    Changed =>
      ( case Bluetooth.read color of
          <<r:u8, g:u8, b:u8>> =>
            ( glow (red, r)
            ; glow (green, g)
            ; glow (blue, b) )
        | _ => ()            (* no bytes: nothing written yet *)
      ; shine (red, green, blue, color, inbox) )

fun main ({red : Pwm.output, green : Pwm.output, blue : Pwm.output,
           color : Bluetooth.characteristic}, inbox) =
  ( Process.watch (color, inbox, Changed)
  ; shine (red, green, blue, color, inbox) )
