(* Each press of the button switches the lamp.  The button stands between its
   pad and ground. *)
fun run (button, lamp, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (button, lamp, state, lit)
  end

fun main ({button : Pin.input, lamp : Pin.output}, _) =
  run (button, lamp, Button.released, false)
