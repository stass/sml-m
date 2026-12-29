(* Texts printed on the screen that the app runners play, by the library that ships: the
   whole glass is the text's page whatever was there, and a print that returned is there
   whatever the wires, the screen's power or an earlier program did.  A wrong dot is a
   fault. *)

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

(* What is behind the bytes that only the runners' screen has: 0xF2 cuts its power, and of
   the exchanges behind 0xF0 so many succeed, and the next one has a fate: 1 not acknowledged,
   2 a timeout, 3 a failure of the bus, 7 a loss of the screen's power behind it. *)
fun cutPower part = sent (part, Bytes.buildHeap <<0xF2:u8>>)
fun fated (part, count, fate : u8) =
  sent (part, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>)

(* The glass with these four lines, each from the left, and black beside them: a byte for
   eight dots down, by rows of eight. *)
fun glassOf lines =
  let
    fun byteOf (picture, x, y) =
      let fun from bit = if bit = 8 then 0 else (if Screen.dot (picture, x, y + bit) = 0w0 then 0 else 1) + 2 * from (bit + 1)
      in U8.fromInt (from 0) end
    fun rows line =
      let
        val picture = Screen.text (Screen.medium, line)
        val used = 8 * String.size line
        fun row y = Bytes.tabulate (128, fn x => if x < used then byteOf (picture, x, y) else 0w0)
      in
        [row 0, row 8]
      end
  in
    Bytes.concatHeap (List.concat (List.map rows lines))
  end

fun reads (part, glass) =
  let
    fun quarter place =
      ( done (I2c.exchange (part, 32, fn room =>
          Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt (Int.quot (place, 128))):u8, (U8.fromInt (Int.rem (place, 128))):u8>>)))
      ; finish (part, fn reply => Bytes.equal (reply, Bytes.slice (glass, place, 32))) )
  in
    List.app (fn part => quarter (32 * part)) (List.tabulate (32, fn part => part))
  end

val full = String.concat (List.tabulate (64, fn _ => "#"))
val long = String.concat (List.tabulate (40, fn _ => "The quick brown fox. "))

(* Texts and the glasses that they are, made by the build. *)
val pages = List.map (fn (words, lines) => (words, glassOf lines))
  [ ("Hello!", ["Hello!", "", "", ""])
  , ("", ["", "", "", ""])
  , ("22.6 \u00B0C\n45 %", ["22.6 \u00B0C", "45 %", "", ""])
  , ("1234567890123456\nnext", ["1234567890123456", "next", "", ""])
  , ("12345678901234567", ["1234567890123456", "7", "", ""])
  , ("one\ntwo\nthree\nfour\nfive", ["one", "two", "three", "four"])
  , ("\n\nthree\n", ["", "", "three", ""])
  , ("123456789012345\u00B0C", ["123456789012345\u00B0", "C", "", ""])
  , ("1234567890123456\u00B0C", ["1234567890123456", "\u00B0C", "", ""])
  , (String.substring (full, 0, 63) ^ "\u00B0\u00B0", ["################", "################", "################", "###############\u00B0"])
  , (long, ["The quick brown ", "fox. The quick b", "rown fox. The qu", "ick brown fox. T"])
  , ("\t\u00E9", ["\t\u00E9", "", "", ""]) ]

val hello = glassOf ["Hello!", "", "", ""]

fun main {part : I2c.device} =
  let
    val screen = Screen.create part
    val () = List.app (fn (words, glass) => (Screen.print (screen, full); Screen.print (screen, words); reads (part, glass))) pages

    (* A dark screen, and one that loses its power behind any exchange of a print onto a lit
       one, or fails there: a window, 34 of the dots, and the question whether it is lit.  A
       loss of power leaves its own dots on the glass, and a failure leaves those before it. *)
    fun disturbed (count, fate) = (fated (part, count, fate); Screen.print (screen, "Hello!"))
    val () = cutPower part
    val () = Screen.print (screen, "Hello!")
    val () = reads (part, hello)
    val () = List.app (fn count => (disturbed (count, 0w7); reads (part, hello))) (List.tabulate (35, fn count => count))
    val () = disturbed (35, 0w7)
    val () = Screen.print (screen, "Hello!")
    val () = reads (part, hello)
    val () = List.app (fn when => (Screen.print (screen, full); disturbed when; reads (part, hello)))
      [(0, 0w1), (0, 0w3), (1, 0w2), (19, 0w1), (34, 0w3), (35, 0w1)]

    (* The same onto a dark one, whose first page is lost: 36 exchanges, a start of 38, and
       the page again.  A loss of power behind the word that lights it, the 37th of the
       start, or later makes the print wait and begin again. *)
    val () = List.app (fn (count, fate) =>
        ( cutPower part; fated (part, count, fate); Screen.print (screen, "Hello!"); reads (part, hello) ))
      ( [(0, 0w1), (35, 0w1), (36, 0w1), (37, 0w2), (55, 0w3), (72, 0w1), (73, 0w1), (73, 0w7), (74, 0w7), (90, 0w7), (108, 0w7)]
      @ List.tabulate (37, fn count => (36 + count, 0w7)) )

    (* A lit screen whose bytes another program kept to one row of eight. *)
    val () = Screen.print (screen, full)
    val () = sent (part, Bytes.buildHeap <<0:u8, 0x20:u8, 2:u8>>)
    val () = Screen.print (screen, "Hello!")
    val () = reads (part, hello)

    (* A lit screen that still waits for values, since the library's own window was cut behind
       one of its bytes. *)
    val window = Bytes.buildHeap <<0:u8, 0x20:u8, 0:u8, 0x21:u8, 0:u8, 127:u8, 0x22:u8, 0:u8, 7:u8>>
    val () = List.app (fn count =>
        ( Screen.print (screen, full)
        ; sent (part, Bytes.copyHeap (Bytes.slice (window, 0, count)))
        ; Screen.print (screen, "Hello!")
        ; reads (part, hello) ))
      [2, 4, 5, 7, 8]
  in
    ()
  end
