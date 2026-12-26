(* A lamp whose color a phone sets: red, green and blue, a byte each. *)

datatype message = Changed

fun shine (strip, color, inbox) =
  case Process.receive inbox of
    Changed =>
      ( case Bluetooth.read color of
          <<c:u24>> =>
            ( case ColorLed.set (strip, 0, c) of
                Ok () => ignore (ColorLed.show strip)
              | Err _ => () )      (* busy: the strip's signal brings it back *)
        | _ => ()
      ; shine (strip, color, inbox) )

fun main ({strip : ColorLed.strip, color : Bluetooth.characteristic}, inbox) =
  ( Process.watch (color, inbox, Changed)
  ; Process.watch (strip, inbox, Changed)
  ; shine (strip, color, inbox) )
