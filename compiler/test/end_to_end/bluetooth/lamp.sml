(* A lamp that each write of a phone turns on or off. *)

datatype message = Changed

fun shine (led, brightness, lit, inbox) =
  case Process.receive inbox of
    Changed =>
      let val on = (Bluetooth.count brightness mod 2 = 1) <> lit in
        Pin.set (led, on);
        shine (led, brightness, on, inbox)
      end

fun main ({led : Pin.output, brightness : Bluetooth.characteristic}, inbox) =
  ( Process.watch (brightness, inbox, Changed)
  ; shine (led, brightness, false, inbox) )
