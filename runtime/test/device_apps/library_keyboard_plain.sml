(* The library's next key over the part that the app runners play, whose register 0 is the
   key that every reply gives: a press without a character is passed over, and a keyboard
   that fails is waited for.  A wrong answer is a fault. *)
fun holds true = ()
  | holds false = General.unreachable ()

fun typed (keys, byte) = holds (Result.isOk (Registers.write (keys, 0wx00, byte)))

(* What becomes of the next exchanges, a byte for each: 0 whole, 1 not acknowledged, 3 a
   failure of the bus, 6 a reply of ones. *)
fun fated (keys, fates : bytes) =
  holds (Result.isOk (I2c.exchange (keys, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>))))

(* The key that comes, and between how many thousandths of a second it does. *)
fun comes (keys, wanted, least, most) =
  let
    val early = Time.deadline (Time.fromMilliseconds least)
    val late = Time.deadline (Time.fromMilliseconds most)
  in
    ( holds (Keyboard.key keys = wanted)
    ; holds (Time.reached early andalso not (Time.reached late)) )
  end

fun main ({keys : Keyboard.tdeck}, _) =
  let
    val () = typed (keys, 0wx68)
    val () = comes (keys, #"h", 0, 20)
    val () = typed (keys, 0wx0D)
    val () = comes (keys, #"\r", 0, 20)
    val () = typed (keys, 0wx7F)
    val () = comes (keys, Char.chr 127, 0, 20)

    (* Two presses without a character, each looked behind after 20 ms, and nothing said. *)
    val () = fated (keys, Bytes.buildHeap <<0:u8, 6:u8, 6:u8, 0:u8>>)
    val () = comes (keys, Char.chr 127, 40, 100)

    (* A look that fails, and a start and a look behind it. *)
    val () = typed (keys, 0wx61)
    val () = fated (keys, Bytes.buildHeap <<0:u8, 1:u8, 0:u8, 0:u8>>)
    val () = comes (keys, #"a", 1000, 1100)

    (* Two that fail in one call. *)
    val () = fated (keys, Bytes.buildHeap <<0:u8, 3:u8, 0:u8, 1:u8, 0:u8>>)
  in
    comes (keys, #"a", 2000, 2200)
  end
