(* Says how many seconds have passed since a key was typed on the T-Deck's keyboard. *)
fun count (keyboard, seconds, next) =
  if Time.reached next then
    ( Log.line (Int.toString seconds)
    ; count (keyboard, seconds + 1, Time.deadline (Time.fromSeconds 1)) )
  else
    case Keyboard.read keyboard of
      Ok (SOME _) => count (keyboard, 1, Time.deadline (Time.fromSeconds 1))
    | Ok NONE => (Process.sleep (Time.fromMilliseconds 20); count (keyboard, seconds, next))
    | Err error => Log.line (Keyboard.explain error)

fun main {keys : Keyboard.tdeck} =
  case Keyboard.start keys of
    Ok keyboard => count (keyboard, 1, Time.deadline (Time.fromSeconds 1))
  | Err error => Log.line (Keyboard.explain error)
