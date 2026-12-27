(* Each press of a button lights the color LED of the board, or puts it out.

   Nothing is wired: the button is the board's own, printed BOOT. *)

fun color lit = if lit then Color.rgb (0, 40, 60) else Color.rgb (0, 0, 0)

fun run (button, led, state, lit) =
  let
    val state = Button.step (state, Button.down button)
    val lit = if Button.pressed state then not lit else lit
  in
    if Button.pressed state then Strip.fill (led, color lit) else ();
    Process.sleep (Time.fromMilliseconds 10);
    run (button, led, state, lit)
  end

fun main ({button : Pin.input, led : ColorLed.strip}, _) =
  run (button, led, Button.released, false)
