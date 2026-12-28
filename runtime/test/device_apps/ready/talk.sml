(* Says six lines, a third of a second apart, one of them too long, and comes to its end. *)
fun line n =
  if n = 4 then String.concat (List.tabulate (30, fn i => Int.toString (100 + i) ^ " "))
  else "count " ^ Int.toString n ^ " \195\169"

fun talk n =
  ( Log.line (line n)
  ; if n = 5 then ()
    else ( Process.sleep (Time.fromMilliseconds 300); talk (n + 1) ) )

fun main () = talk 0
