(* The display of characters that the app runners play, by the library that ships: a print
   behind which the bus fails, at each of its steps in turn, says so, and so does one that
   another part answers, and the next print is right.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

(* What becomes of the exchange behind so many whole ones: 1 not acknowledged, 3 a failure of
   the bus, 6 a reply of ones, 7 a loss of power behind it. *)
fun fated (part, whole, fate : u8) =
  let val wholes = U8.fromInt (128 + whole)
  in holds (Result.isOk (I2c.exchange (part, 0, fn room =>
       Buffer.buildInto (room, <<0xF0:u8, wholes:u8, fate:u8, 0:u8>>)))) end

(* Whether a line of the glass has these codes. *)
fun line (part, which : u8, wanted) =
  holds (Result.isOk (Registers.exchange (part, 20, fn room => Buffer.buildInto (room, <<0xF1:u8, which:u8>>),
    fn reply => if Bytes.equal (reply, wanted) then SOME () else NONE)))

fun reads (_, _, []) = ()
  | reads (part, which, codes :: more) = (line (part, which, String.toBytes codes); reads (part, which + 0w1, more))

fun fails (part, wanted : Lcd.error) =
  holds (case Lcd.show (part, "lost") of Ok _ => false | Err error => error = wanted)

val empty = "                    "
val kit = ["21 C                ", "28 %                ", empty, empty]

(* A print that succeeds has given the display 49 ms at least, for its power and its first
   commands.  For a program that reads the clock, as this does, the test also moves the clock on
   while it runs, so that the ends of these rests come at each point of its work. *)
fun isRight part =
  let
    val rested = Time.deadline (Time.fromMilliseconds 49)
    val () = holds (Result.isOk (Lcd.show (part, "21 C\n28 %")))
    val () = holds (Time.reached rested)
  in
    reads (part, 0w0, kit)
  end

(* The exchanges of one call. *)
val exchanges = 15

fun failures (lcd, whole) =
  if whole = exchanges then ()
  else
    ( fated (lcd, whole, 0w3)
    ; fails (lcd, Registers.Bus)
    ; isRight lcd
    ; failures (lcd, whole + 1) )

fun main {lcd : Lcd.display} =
  let
    val () = isRight lcd
    val () = failures (lcd, 0)
    val () = fated (lcd, exchanges - 1, 0w6)
    val () = fails (lcd, Registers.Unexpected)
  in
    isRight lcd
  end
