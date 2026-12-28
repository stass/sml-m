(* Each press of the watch's button runs its motor for a tenth of a second, however
   long the button is held.  The button joins its pin to ground, and bounces. *)

datatype message = Changed

fun buzz motor =
  ( Pin.set (motor, true)
  ; Process.sleep (Time.fromMilliseconds 100)
  ; Pin.set (motor, false) )

fun run (button, motor, inbox : message Process.mailbox, held) =
  let
    val () = case Process.receive inbox of Changed => ()
    val () = Process.sleep (Time.fromMilliseconds 20)
    val now_held = not (Pin.read button)
  in
    if now_held andalso not held then buzz motor else ();
    run (button, motor, inbox, now_held)
  end

fun main ({button : Pin.input, motor : Pin.output}, inbox) : unit =
  ( ignore (Process.watch (button, inbox, Changed))
  ; run (button, motor, inbox, false) )
