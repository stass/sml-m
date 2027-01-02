(* The LEDs are a lamp that lights itself when the room is dark. *)

val lit = Grid.picture ["11111", "11111", "11111", "11111", "11111"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun run self =
  ( case Grid.light (Services.screen, self) of
      SOME light => ignore (Grid.show (Services.screen, if light < 40 then lit else dark))
    | NONE => ()
  ; Process.sleep (Time.fromSeconds 1)
  ; run self )

fun main ((), self : int Process.mailbox) = run self
