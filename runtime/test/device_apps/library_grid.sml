(* Two pictures by turns on 25 LEDs, by the library that ships, sent faster than its
   process takes them, and then for two rounds the last that was taken.  The return of
   main a second time ends the app, and with it the process of the library, which never
   returns. *)

val heart = Grid.picture ["01010", "11111", "11111", "01110", "00100"]
val hole = Grid.picture ["10101", "00000", "00000", "10001", "11011"]

fun send (_, _, 0) = ()
  | send (picture, other, left) =
      (ignore (Grid.show (Services.screen, picture)); send (other, picture, left - 1))

fun main ((), _) = (send (heart, hole, 80); Process.sleep (Time.fromMilliseconds 40))
