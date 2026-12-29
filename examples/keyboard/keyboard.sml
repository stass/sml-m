(* Says each line that is typed on the T-Deck's keyboard, once Enter is pressed. *)

(* Eighty characters are kept, and the keys behind them do nothing. *)
fun longer (line, key) =
  if String.size line < 80 andalso Char.isPrint key then line ^ String.str key else line

fun shorter line = String.substring (line, 0, Int.max (String.size line - 1, 0))

fun run (keys, line) =
  case Keyboard.key keys of
    #"\r" => (Log.line line; run (keys, ""))
  | #"\b" => run (keys, shorter line)
  | key => run (keys, longer (line, key))

fun main {keys : Keyboard.tdeck} =
  ( Log.line "type something, then press Enter"
  ; run (keys, "") )
