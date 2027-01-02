(* A question for the light to a process that only lights its rows: no light, at once, and
   the pictures go on. *)

val corner = Grid.picture ["11000", "10000", "00000", "00000", "00000"]

fun main ((), self : int Process.mailbox) =
  ( ignore (Grid.show (Services.screen, corner))
  ; Log.line (case Grid.light (Services.screen, self) of
        SOME light => Int.toString light
      | NONE => "no light")
  ; Process.sleep (Time.fromMilliseconds 40) )
