(* What the library knows of the small screen that the app runners play, after each call on
   it.  No call of the library tells that of such a screen, so this program is built with a
   copy that has one more: Screen.isStarted.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun finish part =
  case I2c.answer (part, fn _ => ()) of
    Ok () => ()
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish part)
  | Err _ => General.unreachable ()

fun sent (part, bytes : bytes) =
  ( holds (case I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<bytes:bytes>>)) of Ok () => true | Err _ => false)
  ; finish part )

(* What is behind the two bytes that only the runners' screen has.  So many of the next
   exchanges succeed, and the one behind them has this fate: 1 not acknowledged, 3 a failure
   of the bus, 6 a reply of ones, 7 a loss of the screen's power behind it. *)
fun cutPower part = sent (part, Bytes.buildHeap <<0xF2:u8>>)
fun fated (part, count, fate : u8) = sent (part, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>)

val white = Screen.box (128, 64, Color.rgb (255, 255, 255))

fun answers (outcome, wanted) =
  holds (case (outcome, wanted) of (Ok (), NONE) => true | (Err error, SOME (other : Screen.error)) => error = other | _ => false)
fun started (screen, wanted) = answers (Result.map ignore (Screen.start screen), wanted)
fun knows (screen, isStarted) = holds (Screen.isStarted screen = isStarted)

(* Calls of which nothing is sent, and which leave what is known. *)
fun unsent (screen, isStarted) =
  ( answers (Screen.show (screen, 0, 1, white), SOME Screen.RowsOfEight)
  ; knows (screen, isStarted)
  ; answers (Screen.show (screen, 128, 0, white), NONE)
  ; answers (Screen.show (screen, 0, ~64, white), NONE)
  ; knows (screen, isStarted) )

(* Calls whose every exchange ends well. *)
fun whole (screen, isStarted) =
  ( answers (Screen.show (screen, 0, 0, white), NONE)
  ; knows (screen, isStarted)
  ; Screen.print (screen, "a")
  ; knows (screen, isStarted)
  ; answers (Screen.clear screen, NONE)
  ; knows (screen, isStarted) )

fun main {part : I2c.device} =
  let
    val () = cutPower part
    val screen = Screen.create part
    val () = knows (screen, false)
    val () = unsent (screen, false)

    (* Another program left the screen lit, inverse and white, and it takes every picture. *)
    val () = sent (part, Bytes.buildHeap <<0:u8, 0x8D:u8, 0x14:u8, 0xA7:u8, 0xAF:u8>>)
    val () = answers (Screen.clear screen, NONE)
    val () = knows (screen, false)
    val () = whole (screen, false)
    val () = unsent (screen, false)

    (* A print that has to start the screen, and then the calls on one that was started. *)
    val () = cutPower part
    val () = Screen.print (screen, "b")
    val () = knows (screen, true)
    val () = whole (screen, true)
    val () = unsent (screen, true)

    (* Each failure of a show and of a clear, at the first exchange, within the dots and at
       the question: 36 exchanges. *)
    val () = List.app (fn (count, fate, error) =>
        List.app (fn call =>
            ( started (screen, NONE)
            ; knows (screen, true)
            ; fated (part, count, fate)
            ; answers (call (), SOME error)
            ; knows (screen, false)
            ; whole (screen, false) ))
          [fn () => Screen.show (screen, 0, 0, white), fn () => Screen.clear screen])
      [ (0, 0w1, Screen.NoAnswer), (0, 0w3, Screen.Bus), (17, 0w1, Screen.NoAnswer), (17, 0w3, Screen.Bus)
      , (35, 0w1, Screen.NoAnswer), (35, 0w6, Screen.Unexpected) ]

    (* Each of a start, on a screen that was started and on one that was not. *)
    val () = List.app (fn (count, fate, error) =>
        ( started (screen, NONE)
        ; fated (part, count, fate)
        ; started (screen, SOME error)
        ; knows (screen, false)
        ; fated (part, count, fate)
        ; started (screen, SOME error)
        ; knows (screen, false) ))
      [(0, 0w1, Screen.NoAnswer), (20, 0w3, Screen.Bus), (36, 0w1, Screen.NoAnswer), (37, 0w6, Screen.Unexpected)]

    (* A start gives the value that it was handed. *)
    val same = case Screen.start screen of Ok same => same | Err _ => General.unreachable ()
    val () = knows (screen, true)
    val () = cutPower part
    val () = answers (Screen.clear same, SOME Screen.Unexpected)
    val () = knows (screen, false)
    val () = started (screen, NONE)
    val () = knows (same, true)

    (* A print that fails has the screen started by its next attempt, and so has one that
       finds the screen dark. *)
    val () = fated (part, 9, 0w3)
    val () = Screen.print (screen, "c")
    val () = knows (screen, true)
    val () = cutPower part
    val () = Screen.print (screen, "d")
    val () = knows (screen, true)

    (* The power was lost behind any exchange of a start before the word that lights the
       screen, and came back. *)
    val () = List.app (fn count => (fated (part, count, 0w7); started (screen, NONE); knows (screen, true)))
      (List.tabulate (36, fn count => count))
  in
    knows (Screen.create part, false)
  end
