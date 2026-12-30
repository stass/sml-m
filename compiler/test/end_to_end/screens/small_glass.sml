(* The small screen that the app runners play, and its glass as a person sees it.

   THINGS *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)
fun answers (outcome, wanted : Screen.error) = holds (case outcome of Err error => error = wanted | Ok () => false)

type devices = {part : I2c.device}

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

(* So many of the next exchanges succeed, and the one behind them has this fate: 3 a failure of
   the bus, 7 a loss of the screen's power behind it. *)
fun fated ({part} : devices, count, fate : u8) =
  ( done (Result.mapErr ignore (I2c.exchange (part, 0, fn room =>
      Buffer.buildInto (room, <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>))))
  ; finish (part, fn _ => true) )

fun isLit color =
  color <> 0w0 andalso List.exists (fn right => U32.toInt (U32.andb (U32.shiftRight (color, right), 0wxFF)) >= 128) [0w0, 0w8, 0w16]

val white = Color.rgb (255, 255, 255)
val across = 128
val high = 64
val whole = (0, 0, across, high)
val rows = 8

(* These things in the rectangle, and else one color. *)
fun shows ({part} : devices, things, (left, top, width, height), around) =
  let
    fun dot (x, y) =
      isLit (if x >= left andalso x < left + width andalso y >= top andalso y < top + height then dotOf (things, x, y) else around)
    fun byte (x, y) =
      let fun from bit = if bit = 8 then 0 else (if dot (x, y + bit) then 1 else 0) + 2 * from (bit + 1)
      in U8.fromInt (from 0) end
    fun quarter (page, column) =
      let val right = Bytes.fromList (List.tabulate (32, fn i => byte (column + i, 8 * page))) in
        ( done (Result.mapErr ignore (I2c.exchange (part, 32, fn room =>
            Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>))))
        ; finish (part, fn reply => Bytes.equal (reply, right)) )
      end
  in
    List.app (fn page => List.app (fn column => quarter (page, column)) [0, 32, 64, 96]) (List.tabulate (8, fn page => page))
  end

fun made ({part} : devices) = Screen.create part
fun started screen = case Screen.start screen of Ok screen => screen | Err _ => General.unreachable ()

(* The fates of an exchange that a screen comes back from. *)
val fates = [0w3 : u8, 0w7]

(* So many frames of things by chance are looked at.  A runner cuts a run that does far more
   work than these, and it then does not return. *)
val frameCount = 40
