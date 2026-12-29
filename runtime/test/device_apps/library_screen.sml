(* Pictures on the screen that the app runners play, by the library that ships: each is
   shown over a white or a black glass, by turns, and every dot that a person then sees is
   that of Screen.dot inside the picture and the old one outside it.  A wrong dot or answer
   is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

(* Holds each of 32 bytes of the glass from a column of a page on to what the function
   says of its column. *)
fun sees (part, page, column, right : int * u8 -> bool) =
  let fun all (reply : local bytes, i) = i = 32 orelse (right (column + i, Bytes.sub (reply, i)) andalso all (reply, i + 1)) in
    done (I2c.exchange (part, 32, fn room => Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>)))
  ; finish (part, fn reply => all (reply, 0))
  end

(* What becomes of the next exchange: 1 is not acknowledged, 0 is as it should be. *)
fun fated (part, fate : u8) =
  ( done (I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fate:u8, 0:u8>>)))
  ; finish (part, fn _ => true) )

val black = Color.rgb (0, 0, 0)
val white = Color.rgb (255, 255, 255)
fun isLit color = U32.andb (color, 0wx808080) <> 0w0

(* The eight dots of a picture down from a place. *)
fun byteOf (picture, x, y) =
  let fun from bit = if bit = 8 then 0 else (if isLit (Screen.dot (picture, x, y + bit)) then 1 else 0) + 2 * from (bit + 1)
  in U8.fromInt (from 0) end

(* The glass has the picture at a place, and is of one color elsewhere. *)
fun has (part, picture, x, y, elsewhere : u8) =
  let
    val (width, height) = Screen.size picture
    fun page number =
      if number = 8 then ()
      else
        let
          val row = 8 * number - y
          val within = row >= 0 andalso row < height
          fun right (column, seen) =
            seen = (if within andalso column >= x andalso column - x < width then byteOf (picture, column - x, row) else elsewhere)
        in
          List.app (fn column => sees (part, number, column, right)) [0, 32, 64, 96]
        ; page (number + 1)
        end
  in
    page 0
  end

fun shown (part, screen, (color, elsewhere), picture, x, y) =
  ( done (Screen.show (screen, 0, 0, Screen.box (128, 64, color)))
  ; done (Screen.show (screen, x, y, picture))
  ; has (part, picture, x, y, elsewhere) )

val overWhite = (white, 0wxFF : u8)
val overBlack = (black, 0wx00 : u8)

(* The picture is not on the glass, or is refused, and nothing is sent for it. *)
fun nothingSent (part, screen, picture, x, y, isRefused) =
  ( fated (part, 0w1)
  ; holds (case Screen.show (screen, x, y, picture) of
             Ok () => not isRefused
           | Err Screen.RowsOfEight => isRefused
           | Err _ => false)
  ; fated (part, 0w0) )

val key = Screen.picture
  [ "0110", "1001", "1001", "0110", "0100", "0100", "0110", "0101"
  , "0100", "0111", "0000", "1000", "0001", "1111", "0010", "1100" ]
val three = Screen.picture ["10110", "01101", "11111"]
val five = Screen.picture ["10001", "01010", "00100", "11011", "10111"]
val small = Screen.text (Screen.small, "g\194\181")
val medium = Screen.text (Screen.medium, "2 \194\176C\n")

(* Parts that begin and end between rows of eight, one of them a text. *)
val between = Screen.above [Screen.box (4, 5, white), Screen.beside [small, three], Screen.box (12, 3, white)]
val nested =
  Screen.beside
    [ Screen.above [three, five, key], Screen.above [five, medium, three]
    , Screen.above [Screen.box (2, 9, white), Screen.box (3, 13, black), Screen.box (1, 2, white)] ]
val pictures =
  [ key, medium, between, nested, Screen.right (5, medium), Screen.left (11, medium)
  , Screen.left (7, Screen.right (13, nested)), Screen.right (15, key), Screen.left (6, small)
  , Screen.above [Screen.text (Screen.digits, "1")], Screen.right (20, Screen.text (Screen.large, "g"))
  , Screen.beside
      (List.map (fn color => Screen.box (3, 8, color))
        [Color.rgb (127, 127, 127), Color.rgb (0, 128, 0), Color.rgb (128, 0, 0), black, Color.rgb (0, 0, 128)]) ]

(* In two colors of which one, the other, both or none is lit, and twice. *)
val dim = Color.rgb (40, 60, 80)
val bright = Color.rgb (90, 200, 20)
val inTwo =
  [ Screen.colors (dim, bright, medium), Screen.colors (bright, dim, small), Screen.colors (bright, white, key)
  , Screen.colors (dim, black, medium), Screen.colors (black, white, nested), Screen.colors (dim, white, between)
  , Screen.colors (black, white, Screen.beside [Screen.colors (black, white, key), key, Screen.box (3, 16, dim)])
  , Screen.right (20, Screen.colors (black, white, Screen.left (11, medium))) ]

(* What the functions of pictures say of themselves. *)
fun meanings () =
  let
    fun measures (picture, width, height) =
      let val (right, down) = Screen.size picture in holds (right = width andalso down = height) end
    fun reads (picture, y, dots) =
      let fun dot x = if isLit (Screen.dot (picture, x, y)) then "1" else "0"
      in holds (String.concat (List.tabulate (#1 (Screen.size picture), dot)) = dots) end
    val joined = Screen.beside [three, five]
    val stacked = Screen.above [Screen.box (2, 1, white), three]
    fun is (picture, places) = List.app (fn (x, y, color) => holds (Screen.dot (picture, x, y) = color)) places
    val twice = Screen.colors (bright, dim, Screen.beside [Screen.colors (black, 0w7, three), Screen.box (1, 3, white), Screen.box (1, 3, 0w9)])
    fun sameBox (font, words) =
      let
        val (width, height) = Screen.size (Screen.text (font, "0"))
        val line = Int.max (1, height div 16)
        val one = Screen.text (font, "\127") and other = Screen.text (font, words)
        fun same (x, y) =
          y = height orelse (Screen.dot (one, x, y) = Screen.dot (other, x, y) andalso (if x + 1 < width then same (x + 1, y) else same (0, y + 1)))
      in
        measures (other, width, height); holds (same (0, 0)); holds (isLit (Screen.dot (one, line, line)))
      end
  in
    measures (joined, 10, 5)
  ; reads (joined, 2, "1111100100")
  ; reads (joined, 4, "0000010111")
  ; measures (stacked, 5, 4)
  ; reads (stacked, 0, "11000")
  ; reads (stacked, 1, "10110")
  ; reads (Screen.left (7, three), 0, "1011000")
  ; reads (Screen.right (7, three), 0, "0010110")
  ; reads (Screen.left (2, five), 0, "10")
  ; reads (Screen.right (2, five), 0, "01")
  ; measures (Screen.left (~3, three), 0, 3)
  ; measures (Screen.right (~3, three), 0, 3)
  ; measures (Screen.box (~1, ~5, white), 0, 0)
  ; measures (Screen.beside [], 0, 0)
  ; measures (Screen.above [], 0, 0)
  ; measures (Screen.picture [], 0, 0)
  ; List.app (fn (x, y) => holds (Screen.dot (Screen.box (4, 4, white), x, y) = black)) [(~1, 0), (0, ~1), (4, 0), (0, 4)]
  ; holds (Screen.dot (Screen.box (4, 4, 0w5), 3, 3) = 0w5)
  ; measures (Screen.text (Screen.medium, ""), 0, 16)
  ; measures (Screen.text (Screen.small, ""), 0, 8)
  ; measures (Screen.text (Screen.large, "21 \194\176C"), 80, 32)
  ; measures (Screen.text (Screen.digits, "-1,5\194\176"), 160, 64)
  ; reads (Screen.beside [three, five, Screen.box (2, 5, white), three, key], 0, "10110" ^ "10001" ^ "11" ^ "10110" ^ "0110")
  ; List.app (fn (y, dots) => reads (Screen.above [three, five, Screen.box (2, 1, white), three], y, dots))
      [(0, "10110"), (3, "10001"), (7, "10111"), (8, "11000"), (9, "10110"), (11, "11111")]
  ; reads (Screen.text (Screen.small, "~"), 3, "01001")
  ; reads (Screen.text (Screen.small, "L\194\176\194\178"), 1, "10000" ^ "01100" ^ "11000")
  ; reads (Screen.text (Screen.small, "L\194\176\194\178"), 2, "10000" ^ "10010" ^ "00100")
  ; measures (Screen.colors (dim, bright, nested), #1 (Screen.size nested), #2 (Screen.size nested))
  ; is (Screen.colors (bright, dim, three), [(0, 0, bright), (1, 0, dim), (4, 2, bright), (5, 0, black)])
    (* A black that was asked for is black as any, and other colors stay. *)
  ; is (twice, [(0, 0, dim), (1, 0, 0w7), (5, 0, bright), (6, 0, 0w9)])
  ; is (Screen.colors (bright, dim, Screen.above [three, Screen.box (5, 1, 0w9), Screen.right (2, five)]),
        [(0, 0, bright), (4, 3, 0w9), (0, 4, dim), (1, 4, bright), (4, 4, dim), (0, 5, bright)])
    (* What a font lacks, a control character, and characters of two, three and four bytes. *)
  ; sameBox (Screen.medium, "\n")
  ; sameBox (Screen.small, "\195\169")
  ; sameBox (Screen.medium, "\226\130\172")
  ; sameBox (Screen.large, "\240\159\153\130")
  end

fun main ({part : I2c.device}, _) =
  case Screen.start (Screen.ssd1306 part) of
    Err _ => General.unreachable ()
  | Ok screen =>
      let
        fun show over (picture, x, y) = shown (part, screen, over, picture, x, y)
        fun nothing (picture, x, y) = nothingSent (part, screen, picture, x, y, false)
        fun refused (picture, x, y) = nothingSent (part, screen, picture, x, y, true)
        val greatest = 2147483647
        val least = ~greatest - 1
        val far = Screen.beside [Screen.box (greatest - 32, 8, black), small]
        val (width, height) = (Screen.width screen, Screen.height screen)
        val long = Screen.text (Screen.small, String.concat (List.tabulate (25, fn _ => "The quick brown fox jumps over the lazy ")))
      in
        meanings ()
      ; holds (width = 128 andalso height = 64)
      ; List.app (fn picture => show overWhite (picture, 37, 8)) pictures
      ; List.app (fn picture => show overBlack (picture, 37, 8)) inTwo
      ; show overWhite (Screen.colors (black, white, medium), ~9, ~8)
      ; show overBlack (between, 90, 48)

        (* Across each edge and each corner of the glass. *)
      ; List.app (show overBlack) [(nested, ~7, 8), (key, 126, 0), (nested, 40, ~8), (key, 40, 56), (between, ~11, ~16)]
      ; List.app (show overWhite) [(nested, 120, 48), (key, 0, 48)]
      ; show overWhite (medium, ~9, ~8)
      ; show overBlack (Screen.box (300, 72, white), ~200, ~40)
      ; show overWhite (long, ~4961, 16)
      ; show overWhite (far, 130 - greatest, 0)

      ; List.app nothing
          [ (nested, 128, 0), (nested, ~100, 0), (key, ~4, 0), (key, 0, 64), (key, 0, ~16), (Screen.box (0, 8, white), 5, 0)
          , (Screen.box (8, 0, white), 5, 0), (key, greatest, 0), (key, least, 0), (key, 0, greatest - 7), (key, 0, least)
          , (Screen.beside [], 0, 0), (far, least, 0), (far, greatest, 0) ]

        (* A row that eight does not divide, or a height, on the glass, across its edge and
           outside it, and before anything is said of the place. *)
      ; List.app refused
          [ (key, 0, 1), (key, 0, ~1), (key, 0, 60), (key, 128, 4), (key, 0, greatest), (three, 0, 0), (three, 0, 61), (three, 200, 0)
          , (Screen.beside [], 0, 3), (Screen.above [key, five], ~2, 8) ]

        (* A shorter text, and none, in the field of a longer one. *)
      ; done (Screen.clear screen)
      ; List.app (fn words => done (Screen.show (screen, 30, 24, Screen.right (40, Screen.text (Screen.medium, words))))) ["99.9", "9", ""]
      ; has (part, Screen.box (40, 16, black), 30, 24, 0wx00)
      ; done (Screen.clear screen)
      ; has (part, Screen.box (0, 0, black), 0, 0, 0wx00)
      end
