(* The screen that the app runners play and its wires, by the library that ships: what a
   start makes of a screen that an earlier program left in any state or behind any part of
   a command, what fails at each kind of exchange and comes back, and a screen that lost
   its power.  A wrong picture or answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

fun sent (part, bytes : bytes) =
  ( done (I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<bytes:bytes>>)))
  ; finish (part, fn _ => true) )

(* What is behind the two bytes that only the runners' screen has. *)
fun cutPower part = sent (part, Bytes.buildHeap <<0xF2:u8>>)
fun sees (part, page, column, right : bytes) =
  ( done (I2c.exchange (part, 32, fn room => Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>)))
  ; finish (part, fn reply => Bytes.equal (reply, right)) )

(* So many of the next exchanges succeed, and the one behind them has this fate: 1 not
   acknowledged, 2 a timeout, 3 a failure of the bus, 4 an outcome that some looks do not
   find yet, 6 a reply of ones, 7 a loss of the screen's power behind it. *)
fun fated (part, count, fate : u8) =
  sent (part, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>)

val black = Color.rgb (0, 0, 0)
val white = Color.rgb (255, 255, 255)

(* Columns that are each unlike their neighbors, 32 of 16 dots. *)
fun byte (x, page) = (x * 73 + page * 41 + 19) mod 256
val dots =
  Screen.picture (List.tabulate (16, fn y => String.concat (List.tabulate (32, fn x =>
    if U32.andb (U32.shiftRight (U32.fromInt (byte (x, y div 8)), U32.fromInt (y mod 8)), 0w1) = 0w0 then "0" else "1"))))
val rows = List.tabulate (2, fn page => Bytes.fromList (List.tabulate (32, fn x => U8.fromInt (byte (x, page)))))
val dark = Bytes.fromList (List.tabulate (32, fn _ => 0w0))

(* The glass is black but for the picture, where it is there: from 64, 24 on. *)
fun shows (part, isThere) =
  List.app (fn page => List.app (fn column =>
      sees (part, page, column, if isThere andalso column = 64 andalso (page = 3 orelse page = 4) then List.nth (rows, page - 3) else dark))
    [0, 32, 64, 96]) [0, 1, 2, 3, 4, 5, 6, 7]

fun started part = case Screen.start (Screen.create part) of Ok screen => screen | Err _ => General.unreachable ()
fun draw screen = Screen.show (screen, 64, 24, dots)

fun fails (outcome, wanted : Screen.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)
fun startFails part wanted = case Screen.start (Screen.create part) of Ok _ => holds false | Err error => holds (error = wanted)

(* What the runners' chip shows otherwise than a start leaves it: a picture that is turned,
   moved, cut, scrolled, inverse and too dim to see.  It has no clock and no level at which
   a dot is lit, so nothing here says that a start sets them. *)
fun spoiled part =
  sent (part, Bytes.buildHeap
    <<0:u8, 0x20:u8, 1:u8, 0x21:u8, 9:u8, 20:u8, 0x22:u8, 3:u8, 4:u8, 0x45:u8, 0x81:u8, 0:u8, 0x8D:u8, 0x10:u8,
      0xA0:u8, 0xA5:u8, 0xA7:u8, 0xA8:u8, 0x0F:u8, 0xC0:u8, 0xD3:u8, 7:u8, 0xDA:u8, 2:u8, 0x2F:u8, 0xAF:u8>>)

(* What a start and the show of the picture send in one exchange each, but for the dots:
   the register, and the commands behind it. *)
val settings =
  Bytes.buildHeap
    <<0:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xAE:u8, 0xD5:u8, 0x80:u8, 0xA8:u8, 0x3F:u8,
      0xD3:u8, 0:u8, 0x40:u8, 0x8D:u8, 0x14:u8, 0x20:u8, 0:u8, 0xA1:u8, 0xC8:u8, 0xDA:u8, 0x12:u8, 0x81:u8, 0xCF:u8,
      0xD9:u8, 0xF1:u8, 0xDB:u8, 0x20:u8, 0xA4:u8, 0xA6:u8, 0x2E:u8>>
(* The settings once more, behind which the word that lights the screen ends the exchange. *)
val again = Bytes.buildHeap <<0:u8, (Bytes.slice (settings, 8, 23)):bytes>>
val whole = Bytes.buildHeap <<0:u8, 0x20:u8, 0:u8, 0x21:u8, 0:u8, 127:u8, 0x22:u8, 0:u8, 7:u8>>
val window = Bytes.buildHeap <<0:u8, 0x20:u8, 0:u8, 0x21:u8, 64:u8, 95:u8, 0x22:u8, 3:u8, 4:u8>>
val some = Bytes.buildHeap <<0x40:u8, 0xA5:u8, 0x5A:u8, 0xFF:u8>>
(* A command with more values than any of the library's, and one with as many as there are. *)
val five = Bytes.buildHeap <<0:u8, 0x2A:u8, 0:u8>>
val six = Bytes.buildHeap <<0:u8, 0x26:u8, 0:u8>>

fun main ({part : I2c.device}, _) =
  let
    (* A new start makes the glass black, and what is shown then is there. *)
    fun comesBack () =
      let val screen = started part in
        shows (part, false); done (draw screen); shows (part, true)
      end
    val () = spoiled part
    val () = comesBack ()

    (* The exchange was cut behind each of its bytes. *)
    fun cut exchange =
      List.app (fn count => (sent (part, Bytes.copyHeap (Bytes.slice (exchange, 0, count))); comesBack ()))
        (List.tabulate (Bytes.length exchange, fn i => i + 1))
    val () = List.app cut [settings, again, whole, window, some, five, six]

    (* A start is its settings, a window, 34 exchanges of black dots, the word to light the
       screen, and the question whether it is lit. *)
    val () = List.app (fn (count, fate, error) => (fated (part, count, fate); startFails part error; comesBack ()))
      [ (0, 0w1, Screen.NoAnswer), (1, 0w1, Screen.NoAnswer), (2, 0w3, Screen.Bus), (35, 0w1, Screen.NoAnswer)
      , (36, 0w2, Screen.Bus), (37, 0w1, Screen.NoAnswer), (37, 0w6, Screen.Unexpected) ]

    (* A screen that loses its power behind any exchange before the word that lights it is
       set up all the same, but for its memory. *)
    val () = List.app (fn count =>
        let
          val () = fated (part, count, 0w7)
          val screen = started part
        in
          done (Screen.clear screen); done (draw screen); shows (part, true)
        end) (List.tabulate (36, fn count => count))

    (* A command that still waits for all its six values does not take the start's word to
       be dark for one of them: the start ends behind its settings, and nothing is seen. *)
    val () = done (draw (started part))
    val () = sent (part, Bytes.slice (six, 0, 2))
    val () = fated (part, 1, 0w1)
    val () = startFails part Screen.NoAnswer
    val () = shows (part, false)

    (* A show is a window, here three exchanges of dots, and the same question. *)
    val () = List.app (fn (count, fate, error) =>
        let val screen = started part in fated (part, count, fate); fails (draw screen, error); comesBack () end)
      [ (0, 0w1, Screen.NoAnswer), (1, 0w3, Screen.Bus), (2, 0w2, Screen.Bus), (3, 0w1, Screen.NoAnswer)
      , (4, 0w1, Screen.NoAnswer), (4, 0w6, Screen.Unexpected) ]
    val () = List.app (fn (count, fate, error) =>
        let val screen = started part in fated (part, count, fate); fails (Screen.clear screen, error) end)
      [(0, 0w1, Screen.NoAnswer), (34, 0w3, Screen.Bus), (35, 0w1, Screen.NoAnswer)]

    val screen = started part
    val () = fated (part, 2, 0w4)
    val () = done (draw screen)
    val () = shows (part, true)

    (* A screen whose power came back takes every byte and shows none. *)
    val () = cutPower part
    val () = fails (draw screen, Screen.Unexpected)
    val () = fails (Screen.clear screen, Screen.Unexpected)
    val () = comesBack ()

    (* An exchange that the program left is waited for, and its outcome dropped. *)
    val () = done (I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0:u8, 0xE3:u8>>)))
    val () = done (draw screen)

    fun says (error, words) = holds (String.isPrefix words (Screen.explain error))
    val () = says (Screen.NoAnswer, "no screen answers: look at its four wires")
    val () = says (Screen.Bus, "the screen's wires fail")
    val () = says (Screen.Unexpected, "the screen is not lit")
  in
    says (Screen.RowsOfEight, "this screen takes a picture only on rows of eight")
  end
