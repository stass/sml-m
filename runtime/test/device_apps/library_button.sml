(* An LED on D5 that each press of a button on D7 switches, by the library that
   ships, for ten looks at the button. *)

fun look (_, _, _, _, 0) = ()
  | look (button, led, state, lit, left) =
      let
        val state = Button.step (state, Button.down button)
        val lit = if Button.pressed state then not lit else lit
      in
        Pin.set (led, lit);
        look (button, led, state, lit, left - 1)
      end

fun main ({button : Pin.input, led : Pin.output}, _) =
  look (button, led, Button.released, false, 10)
