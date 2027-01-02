(* The light on the first row of 25 LEDs, by the library that ships: asked for beside pictures,
   and by two processes, each of which has its answer.  The return of main a second time ends
   the app, and with it the process of the library, which never returns. *)

val corner = Grid.picture ["11000", "10000", "00000", "00000", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun said NONE = "no light"
  | said (SOME light) = Int.toString light

fun run (_, _, 0) = ()
  | run (self, picture, left) =
      ( ignore (Grid.show (Services.screen, picture))
      ; Log.line (said (Grid.light (Services.screen, self)))
      ; run (self, if left mod 2 = 0 then dark else corner, left - 1) )

fun main ((), self : int Process.mailbox) = run (self, corner, 5)

fun other ((), self : int Process.mailbox) = run (self, dark, 3)
