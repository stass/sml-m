(* HELLO! moves over the micro:bit's LEDs.  Then a heart stays on them, while this
   process counts primes and never waits. *)
val heart = Grid.picture ["01010",
                          "11111",
                          "11111",
                          "01110",
                          "00100"]

fun prime (n, d) = d * d > n orelse (n mod d <> 0 andalso prime (n, d + 1))

(* Counts the primes below a million, again and again. *)
fun count (n, found) =
  count (if n = 1000000 then (2, 0) else (n + 1, if prime (n, 2) then found + 1 else found))

fun main ((), _) =
  ( ignore (Grid.scroll (Services.screen, "HELLO!"))
  ; case Grid.show (Services.screen, heart) of
      Ok () => count (2, 0)
    | Err _ => () )       (* the picture was not taken *)
