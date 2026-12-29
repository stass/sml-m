(* Says each key that is typed on the T-Deck's keyboard. *)
fun run keyboard =
  case Keyboard.read keyboard of
    Ok (SOME key) => (Log.line (String.str key); run keyboard)
  | Ok NONE => (Process.sleep (Time.fromMilliseconds 20); run keyboard)
  | Err error => Log.line (Keyboard.explain error)

fun main ({keys : I2c.device}, _) =
  case Keyboard.start keys of
    Ok keyboard => run keyboard
  | Err error => Log.line (Keyboard.explain error)
