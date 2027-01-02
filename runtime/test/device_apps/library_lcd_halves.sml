(* The display of characters that the app runners play, by the library that ships: a print is
   right whichever half of a byte an earlier program sent last.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

(* Whether a line of the glass has these codes. *)
fun line (part, which : u8, wanted) =
  holds (Result.isOk (Registers.exchange (part, 20, fn room => Buffer.buildInto (room, <<0xF1:u8, which:u8>>),
    fn reply => if Bytes.equal (reply, wanted) then SOME () else NONE)))

fun reads (_, _, []) = ()
  | reads (part, which, codes :: more) = (line (part, which, String.toBytes codes); reads (part, which + 0w1, more))

(* Sets the wires to each of these in turn. *)
fun wires (part, settings) =
  holds (Result.isOk (Registers.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<settings:bytes>>), fn _ => SOME ())))

fun half (part, kind : u8, bits : u8) =
  let val low = U8.orb (kind, U8.shiftLeft (bits, 0w4))
  in wires (part, Bytes.buildHeap <<kind:u8, (U8.orb (low, 0wx04)):u8, low:u8>>) end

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

(* Each half that an earlier program can have sent last, of a command or of a letter. *)
fun halves (_, 16) = ()
  | halves (lcd, bits) =
      ( List.app (fn kind => (half (lcd, kind, U8.fromInt bits); isRight lcd)) [0w0, 0w1]
      ; halves (lcd, bits + 1) )

fun main {lcd : Lcd.display} = (isRight lcd; halves (lcd, 0))
