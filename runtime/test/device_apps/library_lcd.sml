(* The display of characters that the app runners play, by the library that ships: what a
   person reads behind each print, whatever an earlier program set in the display, and that a
   print goes on until the display has the text.  A wrong answer is a fault.  What an earlier
   program cut off is library_lcd_halves, and a part that fails or loses its power at each step
   is library_lcd_unanswered, library_lcd_bus and library_lcd_power: under a small grant the
   runner says more of all of them together than the test holds of one run. *)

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

fun padded words = Bytes.concatHeap [String.toBytes words, Bytes.fromList (List.tabulate (20 - String.size words, fn _ => 0wx20))]

fun readsFrom (_, _, []) = ()
  | readsFrom (part, which, words :: more) = (line (part, which, padded words); readsFrom (part, which + 0w1, more))
fun reads (part, lines) = readsFrom (part, 0w0, lines)

(* Sets the wires to each of these in turn. *)
fun wires (part, settings) =
  holds (Result.isOk (Registers.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<settings:bytes>>), fn _ => SOME ())))

fun half (part, kind : u8, bits : u8) =
  let val low = U8.orb (kind, U8.shiftLeft (bits, 0w4))
  in wires (part, Bytes.buildHeap <<kind:u8, (U8.orb (low, 0wx04)):u8, low:u8>>) end
fun command (part, byte) = (half (part, 0w0, U8.shiftRight (byte, 0w4)); half (part, 0w0, U8.andb (byte, 0wx0F)))

fun shows (part, words) = holds (Result.isOk (Lcd.show (part, words)))

val kit = ["21 C", "28 %", "", ""]

fun texts lcd =
  let
    val () = Lcd.print (lcd, "21 C\n28 %")
    val () = reads (lcd, kit)
    val () = Lcd.print (lcd, "")
    val () = reads (lcd, ["", "", "", ""])
    val () = Lcd.print (lcd, "ABCDEFGHIJKLMNOPQRSTUVWXYZ\n\nabcdefghijklmnopqrst\n0123456789\nand no more")
    val () = reads (lcd, ["ABCDEFGHIJKLMNOPQRST", "", "abcdefghijklmnopqrst", "0123456789"])
    val () = Lcd.print (lcd, "!\n")
    val () = reads (lcd, ["!", "", "", ""])
    (* The signs of degree and micro have codes of the display's own, ~ is a minus, and a full
       box is what it lacks, one for each character however many bytes that has. *)
    val () = Lcd.print (lcd, "\u00B0\u00B5}\\~\t\u00E9\u20AC\n\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0\u00B0.")
    val () = line (lcd, 0w0, Bytes.concatHeap
      [Bytes.buildHeap <<0xDF:u8, 0xE4:u8, 0x7D:u8, 0xFF:u8, 0x2D:u8, 0xFF:u8, 0xFF:u8, 0xFF:u8>>, String.toBytes "            "])
  in
    line (lcd, 0w1, Bytes.fromList (List.tabulate (20, fn _ => 0wxDF)))
  end

(* The cursor shown, the letters to the left, the glass moved and moving, letters that are
   patterns, and eight wires. *)
fun leftovers lcd =
  List.app (fn byte => (command (lcd, byte); shows (lcd, "21 C\n28 %"); reads (lcd, kit)))
    [0wx0F, 0wx08, 0wx04, 0wx07, 0wx18, 0wx1C, 0wx40, 0wxD3, 0wx20, 0wx30, 0wx01]

(* The exchanges of one call. *)
val exchanges = 15

fun main {lcd : Lcd.display} =
  let
    val () = texts lcd
    val () = leftovers lcd

    (* A print goes on until the display has the text. *)
    val () = fated (lcd, 0, 0w1)
    val second = Time.deadline (Time.fromSeconds 1)
    val () = Lcd.print (lcd, "21 C\n28 %")
    val () = holds (Time.reached second)
    val () = reads (lcd, kit)
    val () = fated (lcd, 4, 0w3)
    val () = Lcd.print (lcd, "21 C\n28 %")
    val () = reads (lcd, kit)
    val () = fated (lcd, exchanges - 1, 0w6)
    val () = Lcd.print (lcd, "21 C\n28 %")
  in
    reads (lcd, kit)
  end
