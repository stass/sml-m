(* A tune plays over and over, and each press of a button switches a lamp.

   Two processes run at once: the tune sleeps from note to note, and no press
   waits for it. *)

(* Each note is a pitch in hertz and a length in thousandths of a second. *)
val tune = [(330, 400), (262, 400), (294, 400), (196, 800), (0, 200),
            (262, 400), (294, 400), (330, 400), (262, 800)]

fun play speaker =
  ( Tone.melody (speaker, tune)
  ; Process.sleep (Time.fromSeconds 2)
  ; play speaker )

fun music ({speaker : Pwm.output}, _) = play speaker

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
