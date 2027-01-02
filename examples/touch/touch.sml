(* A lamp that a touch on the gold logo turns on, and the next touch off. *)

fun run (logo, lamp, finger, lit) =
  let
    val finger = Button.step (finger, Touch.down logo)
    val lit = if Button.pressed finger then not lit else lit
  in
    Pin.set (lamp, lit);
    Process.sleep (Time.fromMilliseconds 10);
    run (logo, lamp, finger, lit)
  end

fun main {logo : Touch.pad, lamp : Pin.output} = run (logo, lamp, Button.released, false)
