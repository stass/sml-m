(* Pictures on the color screen that the app runners play, by the library that ships: on
   glasses that lie in the chip's memory in every way, each picture is shown over one color,
   and every dot that is then seen is that of Screen.dot inside the picture and the old one
   outside it, the memory around the glass included.  A wrong dot or answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

fun finish (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (bus, take))
  | Err _ => General.unreachable ()

(* What the runners' screen has and no chip: the dots that are seen from a place of its
   memory on, and what becomes of the exchanges to come: 3 fails and 0 is as it should be. *)
fun sees ({bus, command}, column, row, count, right : int * u16 -> bool) =
  let
    fun all (reply : local bytes, i) =
      i = count
      orelse
        ( right (column + i, U16.fromInt (U8.toInt (Bytes.sub (reply, 2 * i + 1)) * 256 + U8.toInt (Bytes.sub (reply, 2 * i + 2))))
          andalso all (reply, i + 1) )
  in
    done (Spi.exchange (bus, 1 + 2 * count, fn room =>
      (Pin.set (command, false); Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt column):u8, (U16.fromInt row):u16>>))))
  ; finish (bus, fn reply => Bytes.sub (reply, 0) = 0w1 andalso all (reply, 0))
  end
fun fated ({bus, command}, fate : u8) =
  ( done (Spi.exchange (bus, 0, fn room => (Pin.set (command, false); Buffer.buildInto (room, <<0xF0:u8, fate:u8, 0:u8>>))))
  ; finish (bus, fn _ => true) )

val black = Color.rgb (0, 0, 0)
val white = Color.rgb (255, 255, 255)
val rose = Color.rgb (200, 30, 90)

fun part (color, right) = U32.toInt (U32.andb (U32.shiftRight (color, right), 0wxFF))
fun bitsOf color = part (color, 0w16) div 8 * 2048 + part (color, 0w8) div 4 * 32 + part (color, 0w0) div 8

(* What is seen of the bits of a dot that a chip holds, by its settings for a glass. *)
fun seen ({inverted, blueFirst, ...} : Screen.glass, bits) =
  let val bits = if inverted then 65535 - bits else bits in
    U16.fromInt (if blueFirst then bits mod 32 * 2048 + bits mod 2048 div 32 * 32 + bits div 2048 else bits)
  end

(* What a glass shows: a picture at a place, and one color elsewhere. *)
datatype sight = Sight of Screen.picture * int * int * u32

(* The dots of so many rows of the chip's memory: in the glass, the picture at a place of
   it and one color elsewhere, and outside the glass what the power left. *)
fun has (devices, glass as {width, height, left, top, turn, ...} : Screen.glass, Sight (picture, x, y, elsewhere), rows) =
  let
    val (wide, high) = Screen.size picture
    val others = seen (glass, bitsOf elsewhere)
    fun inGlass (right, down) =
      let
        val (right, down) =
          case turn of
            0 => (right, down)
          | 1 => (down, width - 1 - right)
          | 2 => (width - 1 - right, height - 1 - down)
          | _ => (height - 1 - down, right)
      in
        if right >= x andalso right - x < wide andalso down >= y andalso down - y < high
        then seen (glass, bitsOf (Screen.dot (picture, right - x, down - y)))
        else others
      end
    val stop = Int.min (240, left + width + 2)
    (* So many columns as one reply has room for, and then the others. *)
    fun inRow first row =
      let val count = Int.min (120, stop - first) in
        if count = 0 then ()
        else
          ( sees (devices, first, row, count, fn (column, dot) =>
              dot = (if column >= left andalso column < left + width andalso row >= top andalso row < top + height
                     then inGlass (column - left, row - top)
                     else seen (glass, U16.toInt (U16.fromInt ((row * 240 + column) mod 65536) * 0w40503 + 0w11))))
          ; inRow (first + count) row )
      end
  in
    List.app (inRow (Int.max (0, left - 2))) rows
  end

val key = Screen.picture
  [ "0110", "1001", "1001", "0110", "0100", "0100", "0110", "0101"
  , "0100", "0111", "0000", "1000", "0001", "1111", "0010", "1100" ]
val three = Screen.picture ["10110", "01101", "11111"]
val five = Screen.picture ["10001", "01010", "00100", "11011", "10111"]
val small = Screen.text (Screen.small, "g\194\181")
val medium = Screen.text (Screen.medium, "2 \194\176C\n")
val between = Screen.above [Screen.box (4, 5, rose), Screen.beside [small, three], Screen.box (12, 3, white)]
val nested =
  Screen.beside
    [ Screen.above [three, five, key], Screen.above [five, medium, three]
    , Screen.above [Screen.box (2, 9, rose), Screen.box (3, 13, black), Screen.box (1, 2, white)] ]
val stripes =
  Screen.beside (List.map (fn color => Screen.box (2, 11, color))
    [Color.rgb (255, 0, 0), Color.rgb (0, 255, 0), Color.rgb (0, 0, 255), Color.rgb (7, 3, 7), Color.rgb (8, 4, 8), Color.rgb (128, 64, 32)])

val sea = Color.rgb (0, 90, 200)
val inTwo = Screen.colors (rose, sea, Screen.beside [between, Screen.colors (black, Color.rgb (250, 250, 0), key)])

(* As wide as a picture is. *)
val greatest = 2147483647
val far = Screen.beside [Screen.box (greatest - 32, 8, black), small]

fun started (glass, devices) =
  case Screen.start (Screen.createColor (glass, devices)) of Ok screen => screen | Err _ => General.unreachable ()

(* Starts a glass, and shows each sight over its color.  Each row of the glass is looked at,
   and one on either side. *)
fun shown (devices, glass as {top, height, ...} : Screen.glass, sights) =
  let
    val screen = started (glass, devices)
    val first = Int.max (0, top - 1)
    val rows = List.tabulate (Int.min (320, top + height + 1) - first, fn i => first + i)
  in
    List.app (fn sight as Sight (picture, x, y, color) =>
      ( done (Screen.show (screen, 0, 0, Screen.box (Screen.width screen, Screen.height screen, color)))
      ; done (Screen.show (screen, x, y, picture))
      ; has (devices, glass, sight, rows) )) sights
  end

fun main (devices : {bus : Spi.device, command : Pin.output}, _) =
  let
    (* A small glass, in the midst of the memory and in two of its corners. *)
    val upright = {width = 23, height = 26, left = 5, top = 9, turn = 0, inverted = false, blueFirst = false}
    val screen = started (upright, devices)
    val () = holds (Screen.width screen = 23 andalso Screen.height screen = 26)
    val () = has (devices, upright, Sight (Screen.box (0, 0, black), 0, 0, black), [8, 9, 20, 34, 35])
    val () = shown (devices, upright,
      [ Sight (key, 3, 5, black), Sight (medium, 1, 3, white), Sight (nested, 0, 0, rose), Sight (stripes, 6, 14, black)
      , Sight (Screen.right (5, medium), 9, 7, white), Sight (between, ~3, ~2, rose)
      , Sight (Screen.left (7, Screen.right (13, nested)), 8, 1, black) ])
    val () = shown (devices, upright,
      [ Sight (medium, ~9, ~5, black), Sight (Screen.above [Screen.text (Screen.digits, "1")], ~4, ~19, white), Sight (key, 21, 13, black)
      , Sight (Screen.box (300, 72, rose), ~200, ~50, white), Sight (Screen.box (3, 3, rose), 22, 25, black)
      , Sight (far, 25 - greatest, 11, rose), Sight (far, 0, 3, rose)
      , Sight (inTwo, 0, 2, white), Sight (Screen.colors (sea, rose, medium), ~3, ~6, black) ])

    fun nothing (picture, x, y) = (fated (devices, 0w3); done (Screen.show (screen, x, y, picture)); fated (devices, 0w0))
    val least = ~greatest - 1
    val () = List.app nothing
      [ (nested, 23, 0), (key, ~4, 0), (key, 0, 26), (key, 0, ~16), (Screen.box (0, 8, white), 5, 0), (Screen.box (8, 0, white), 5, 0)
      , (key, greatest, 0), (key, least, 0), (key, 0, greatest), (key, 0, least), (Screen.beside [], 0, 0), (far, least, 0), (far, greatest, 0) ]

    val () = List.app (fn glass => shown (devices, glass, [Sight (nested, 2, ~3, black), Sight (stripes, 9, 4, white)]))
      [ {width = 23, height = 26, left = 0, top = 294, turn = 1, inverted = true, blueFirst = false}
      , {width = 23, height = 26, left = 217, top = 0, turn = 2, inverted = false, blueFirst = true}
      , {width = 23, height = 26, left = 100, top = 200, turn = 3, inverted = true, blueFirst = true} ]

    (* The whole memory, whose columns are longer than what one exchange holds. *)
    val whole = {width = 240, height = 320, left = 0, top = 0, turn = 1, inverted = true, blueFirst = false}
    val screen = started (whole, devices)
    val () = holds (Screen.width screen = 320 andalso Screen.height screen = 240)
    val field = Screen.left (320, Screen.text (Screen.large, "22.6 \194\176C"))
    val picture = Screen.above [field, Screen.box (320, 140, rose), Screen.right (300, field), Screen.box (100, 36, white)]
    val () = done (Screen.show (screen, 0, 0, picture))
    val () = has (devices, whole, Sight (picture, 0, 0, black), [0, 21, 47, 99, 187, 319])
    val () = done (Screen.clear screen)
  in
    has (devices, whole, Sight (picture, 320, 0, black), [0, 160, 319])
  end
