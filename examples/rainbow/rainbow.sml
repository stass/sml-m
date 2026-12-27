(* A rainbow that runs along a strip of color LEDs. *)

(* Full light would be glaring, so each color is dimmed to 40 of 255. *)
fun run (strip, step) =
  ( Strip.draw (strip, fn pixel => Color.dim (Strip.rainbow step pixel, 40))
  ; Process.sleep (Time.fromMilliseconds 20)
  ; run (strip, (step + 1) mod 256) )

fun main ({strip : ColorLed.strip}, _) = run (strip, 0)
