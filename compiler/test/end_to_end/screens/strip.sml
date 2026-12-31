(* Pictures one behind another on a strip of two rows of two LEDs, which refuses whatever comes
   while an earlier one is on its wire. *)
val red = Color.rgb (255, 0, 0)
val blue = Color.rgb (0, 0, 255)
fun done outcome = case outcome of Ok _ => () | Err _ => General.unreachable ()

fun main {strip : ColorLed.strip} =
  let val screen = Screen.panel (strip, 2) in
    done (Screen.start screen)
  ; Screen.frame (screen, [(0, 0, Screen.box (1, 1, red))])
  ; done (Screen.show (screen, 1, 0, Screen.box (1, 2, blue)))
  ; done (Screen.show (screen, 0, 1, Screen.box (1, 1, red)))
  end
