(* What the library knows of the color screen that the app runners play, after each call on
   it: whether it was started, which decides if a show sends anything and if a print starts
   the screen.  A wrong answer or a wrong dot is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

type devices = {bus : Spi.device, command : Pin.output}

fun finish (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (bus, take))
  | Err _ => General.unreachable ()

(* A command that only the runners' screen has, and what is behind it. *)
fun asked ({bus, command} : devices, wanted, bytes : bytes, take : local (local bytes -> bool)) =
  ( holds (case Spi.exchange (bus, wanted, fn room => (Pin.set (command, false); Buffer.buildInto (room, <<bytes:bytes>>))) of
             Ok () => true | Err _ => false)
  ; finish (bus, take) )

fun cutPower devices = asked (devices, 0, Bytes.buildHeap <<0xF2:u8>>, fn _ => true)

(* So many of the next exchanges succeed, and the bus fails in the one behind them. *)
fun failsBehind (devices, count) =
  asked (devices, 0, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, 3:u8, 0:u8>>, fn _ => true)

val glass = {width = 24, height = 20, left = 0, top = 0, turn = 0, inverted = false, blueFirst = false}
val white = Screen.box (24, 20, Color.rgb (255, 255, 255))
val letter = Screen.text (Screen.medium, "A")

(* Each dot of the glass, which is lit or not, and shows a letter at the top left on black. *)
fun showsLetter (devices, isLit) =
  List.app (fn y =>
      asked (devices, 1 + 2 * 24, Bytes.buildHeap <<0xF1:u8, 0:u8, (U16.fromInt y):u16>>, fn reply =>
        let
          fun right x =
            let val byte = if Screen.dot (letter, x, y) = 0w0 then 0wx00 : u8 else 0wxFF
            in Bytes.sub (reply, 2 * x + 1) = byte andalso Bytes.sub (reply, 2 * x + 2) = byte end
          fun all x = x = 24 orelse (right x andalso all (x + 1))
        in
          if isLit then Bytes.sub (reply, 0) = 0w1 andalso all 0 else Bytes.sub (reply, 0) = 0w0
        end))
    (List.tabulate (20, fn y => y))

fun answers (outcome, wanted) =
  holds (case (outcome, wanted) of (Ok (), NONE) => true | (Err error, SOME (other : Screen.error)) => error = other | _ => false)
fun started (screen, wanted) = answers (Result.map ignore (Screen.start screen), wanted)

(* A picture beside the glass is sent to no screen, and refused for one that was not started. *)
fun knows (screen, isStarted) =
  List.app (fn place => answers (Screen.show (screen, place, 0, white), if isStarted then NONE else SOME Screen.Unexpected)) [24, ~24]

fun main (devices : devices) =
  let
    val () = cutPower devices
    val screen = Screen.createColor (glass, devices)
    val () = knows (screen, false)
    (* Nothing is sent of a show or a clear on it, or it would meet the failure that is for
       the start. *)
    val () = failsBehind (devices, 0)
    val () = answers (Screen.show (screen, 0, 0, white), SOME Screen.Unexpected)
    val () = answers (Screen.clear screen, SOME Screen.Unexpected)
    val () = started (screen, SOME Screen.Bus)
    val () = knows (screen, false)

    (* The first of these prints starts it, and no other. *)
    val () = Screen.print (screen, "B")
    val () = knows (screen, true)
    val () = List.app (fn text => Screen.print (screen, text)) ["C", "", "A"]
    val () = knows (screen, true)
    val () = showsLetter (devices, true)
    val () = answers (Screen.show (screen, 0, 0, white), NONE)
    val () = knows (screen, true)
    val () = answers (Screen.clear screen, NONE)
    val () = knows (screen, true)
    val () = answers (Screen.show (screen, 0, 0, letter), NONE)
    val () = showsLetter (devices, true)

    (* A failure at any exchange of a show, and then a print, which starts the screen. *)
    val () = List.app (fn count =>
        ( failsBehind (devices, count)
        ; answers (Screen.show (screen, 0, 0, white), SOME Screen.Bus)
        ; knows (screen, false)
        ; Screen.print (screen, "A")
        ; knows (screen, true)
        ; showsLetter (devices, true) )) [0, 4, 5, 8]
    val () = failsBehind (devices, 6)
    val () = answers (Screen.clear screen, SOME Screen.Bus)
    val () = knows (screen, false)

    (* A failure within a start, and then a good one, which gives the value it was handed. *)
    val () = List.app (fn count => (failsBehind (devices, count); started (screen, SOME Screen.Bus); knows (screen, false))) [0, 6, 12, 16]
    val same = case Screen.start screen of Ok same => same | Err _ => General.unreachable ()
    val () = knows (screen, true)
    val () = failsBehind (devices, 0)
    val () = answers (Screen.clear same, SOME Screen.Bus)
    val () = knows (screen, false)
    val () = started (screen, NONE)
    val () = knows (same, true)

    (* A print that fails starts the screen at its next attempt. *)
    val () = failsBehind (devices, 3)
    val () = Screen.print (screen, "A")
    val () = knows (screen, true)
    val () = showsLetter (devices, true)

    (* Nothing says that a screen lost its power.  It stays dark, for a print too. *)
    val () = cutPower devices
    val () = Screen.print (screen, "A")
    val () = knows (screen, true)
    val () = showsLetter (devices, false)
    val () = started (screen, NONE)
    val () = Screen.print (screen, "A")
    val () = showsLetter (devices, true)

    (* Another value for the glass knows nothing of the first one. *)
    val other = Screen.createColor (glass, devices)
  in
    knows (other, false); knows (screen, true)
  end
