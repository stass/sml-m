(* Says each key that is typed on the T-Deck's keyboard. *)
fun echo keys =
  ( Log.line (String.str (Keyboard.key keys))
  ; echo keys )

fun main {keys : Keyboard.tdeck} = echo keys
