(* A light that each press of a button on the phone switches over. *)

datatype message = Pressed

fun run (led, button, inbox, on) =
  case Process.receive inbox of
    Pressed =>
      let
        val presses = Bluetooth.count button
        val on = if presses mod 2 = 1 then not on else on
      in
        Pin.set (led, on);
        run (led, button, inbox, on)
      end

fun main ({led : Pin.output, button : Bluetooth.characteristic}, inbox) =
  ( Process.watch (button, inbox, Pressed)
  ; run (led, button, inbox, false) )
