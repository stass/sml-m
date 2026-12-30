(* The color screen that the app runners play, and its glass as a person sees it.

   THINGS *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)
fun answers (outcome, wanted : Screen.error) = holds (case outcome of Err error => error = wanted | Ok () => false)

type devices = {bus : Spi.device, command : Pin.output}

fun finish (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (bus, take))
  | Err _ => General.unreachable ()

fun asked ({bus, command} : devices, wanted, bytes : bytes, take : local (local bytes -> bool)) =
  ( holds (case Spi.exchange (bus, wanted, fn room => (Pin.set (command, false); Buffer.buildInto (room, <<bytes:bytes>>))) of
             Ok () => true | Err _ => false)
  ; finish (bus, take) )

val across = 40
val high = 30
val glass = {width = 40, height = 30, left = 0, top = 0, turn = 0, inverted = false, blueFirst = false}
val whole = (0, 0, across, high)
val rows = 1
val white = Color.rgb (255, 255, 255)

(* So many of the next exchanges succeed, and the one behind them has this fate: 3 a failure of
   the bus. *)
fun fated (devices, count, fate : u8) =
  asked (devices, 0, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>, fn _ => true)

(* The two bytes of a color: its upper five, six and five bits. *)
fun asSent color =
  let fun part (right, least) = U32.toInt (U32.andb (U32.shiftRight (color, right), 0wxFF)) div least
  in U16.fromInt (part (0w16, 8) * 2048 + part (0w8, 4) * 32 + part (0w0, 8)) end

(* These things in the rectangle, and else one color. *)
fun shows (devices, things, (left, top, width, height), around) =
  List.app (fn y =>
      let
        fun color x =
          if x >= left andalso x < left + width andalso y >= top andalso y < top + height then dotOf (things, x, y) else around
        val right = Bytes.concatHeap (List.tabulate (across, fn x => let val dot = asSent (color x) in Bytes.buildHeap <<dot:u16>> end))
      in
        asked (devices, 1 + 2 * across, Bytes.buildHeap <<0xF1:u8, 0:u8, (U16.fromInt y):u16>>, fn reply =>
          Bytes.sub (reply, 0) = 0w1 andalso Bytes.equal (Bytes.slice (reply, 1, 2 * across), right))
      end)
    (List.tabulate (high, fn y => y))

fun made devices = Screen.createColor (glass, devices)
fun started screen = case Screen.start screen of Ok screen => screen | Err _ => General.unreachable ()

(* The fates of an exchange that a screen comes back from. *)
val fates = [0w3 : u8]

(* So many frames of things by chance are looked at.  A runner cuts a run that does far more
   work than these, and it then does not return. *)
val frameCount = 180
