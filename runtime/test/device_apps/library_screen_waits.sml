(* Three texts printed on the screen that the app runners play, by the library that ships:
   onto a dark screen, onto a lit one, and onto one that does not answer before the fourth
   try. *)

fun finish part =
  case I2c.answer (part, fn _ => ()) of
    Ok () => ()
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish part)
  | Err _ => General.unreachable ()

(* What becomes of each of the next exchanges, and at the last of all behind it: 1 is not
   acknowledged, 0 is as it should be. *)
fun fated (part, fates : bytes) =
  case I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>)) of
    Ok () => finish part
  | Err _ => General.unreachable ()

fun main {part : I2c.device} =
  let val screen = Screen.create part in
    Screen.print (screen, "one")
  ; Screen.print (screen, "two")
  ; fated (part, Bytes.buildHeap <<1:u8, 1:u8, 1:u8, 0:u8>>)
  ; Screen.print (screen, "three")
  end
