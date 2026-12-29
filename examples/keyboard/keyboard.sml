(* Says each line that is typed on the T-Deck's keyboard, once Enter is pressed. *)

(* Eighty characters are kept, and the keys behind them do nothing. *)
fun longer (line, key) =
  if String.size line < 80 andalso Char.isPrint key then line ^ String.str key else line

fun shorter line = String.substring (line, 0, Int.max (String.size line - 1, 0))

fun run (keyboard, line) =
  case Keyboard.read keyboard of
    Ok NONE => (Process.sleep (Time.fromMilliseconds 20); run (keyboard, line))
  | Ok (SOME #"\r") => (Log.line line; run (keyboard, ""))
  | Ok (SOME #"\b") => run (keyboard, shorter line)
  | Ok (SOME key) => run (keyboard, longer (line, key))
  | Err error => Log.line (Keyboard.explain error)

fun main ({keys : I2c.device}, _) =
  case Keyboard.start keys of
    Ok keyboard => (Log.line "type something, then press Enter"; run (keyboard, ""))
  | Err error => Log.line (Keyboard.explain error)
