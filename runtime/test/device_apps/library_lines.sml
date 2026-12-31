(* Pictures of lines: every dot by Screen.dot, and some of them on the glass that the app
   runners play, against a rule for one dot that walks no line.  A wrong dot is a fault. *)
fun holds true = ()
  | holds false = General.unreachable ()

val white = Color.rgb (255, 255, 255)

fun hasSize (picture, width, height) =
  let val (across, down) = Screen.size picture in across = width andalso down = height end

(* Whether a line has a dot: one that is within its longer side, and there at most half a dot
   below the line or to the right of it, or less than half of one on the other side. *)
fun onLine ((x, y), (toX, toY), (dotX, dotY)) =
  let
    fun near (from, to, aside, toAside, place, beside) =
      let
        val long = Int.abs (to - from)
        val away = 2 * (long * (beside - aside) - (if to < from then ~1 else 1) * (place - from) * (toAside - aside))
      in
        place >= Int.min (from, to) andalso place <= Int.max (from, to) andalso away > ~long andalso away <= long
      end
  in
    if x = toX andalso y = toY then dotX = x andalso dotY = y
    else if Int.abs (toX - x) >= Int.abs (toY - y) then near (x, toX, y, toY, dotX, dotY)
    else near (y, toY, x, toX, dotY, dotX)
  end

fun onPath ([], _) = false
  | onPath ([point], dot) = onLine (point, point, dot)
  | onPath ([one, another], dot) = onLine (one, another, dot)
  | onPath (one :: (rest as another :: _), dot) = onLine (one, another, dot) orelse onPath (rest, dot)

fun isWhite (width, height, paths) (x, y) =
  x >= 0 andalso y >= 0 andalso x < width andalso y < height andalso List.exists (fn path => onPath (path, (x, y))) paths

(* From one place outside the picture on each side to one on the other. *)
fun isRight (lines as (width, height, _)) =
  let
    val picture = Screen.lines lines
    fun all (x, y) =
      if y > height then true
      else if x > width then all (~1, y + 1)
      else Screen.dot (picture, x, y) = (if isWhite lines (x, y) then white else 0w0) andalso all (x + 1, y)
  in
    holds (hasSize (picture, Int.max (0, width), Int.max (0, height)))
  ; holds (all (~1, ~1))
  end

(* Numbers by chance, from one fixed start. *)
fun after seed = (seed * 1103 + 12345) mod 1048573
fun below (seed, count) = seed div 7 mod count

(* Paths of no point to three, about a picture and now and then far from it. *)
fun pathsOf (_, _, _, 0) = []
  | pathsOf (seed, width, height, count) =
      let
        fun place (seed, length) =
          if below (after seed, 16) = 0 then below (seed, 40000) - 20000 else below (seed, length + 12) - 6
        fun points (seed, 0) = (seed, [])
          | points (seed, count) =
              let
                val one = after seed
                val two = after one
                val (seed, rest) = points (after two, count - 1)
              in
                (seed, (place (one, width), place (two, height)) :: rest)
              end
        val (next, path) = points (after seed, below (seed, 4))
      in
        path :: pathsOf (next, width, height, count - 1)
      end

fun byChance (_, 0) = ()
  | byChance (seed, left) =
      let
        val one = after seed
        val two = after one
        val three = after two
        val width = below (one, 20)
        val height = below (two, 27)
      in
        isRight (width, height, pathsOf (after three, width, height, 1 + below (three, 2)))
      ; byChance (after (after three), left - 1)
      end

(* From the middle of a picture to each place of its edge, and back. *)
fun around 9 = ()
  | around i =
      ( List.app (fn point => (isRight (9, 9, [[(4, 4), point]]); isRight (9, 9, [[point, (4, 4)]])))
          [(i, 0), (i, 8), (0, i), (8, i)]
      ; around (i + 1) )

(* Pictures that are made when the program is built. *)
val ship = Screen.lines (9, 9, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])
val typed = Screen.picture
  [ "000010000", "000010000", "000101000", "000101000", "000100100", "001000100", "001010100", "011101110", "010000010" ]
val blacks = Vector.tabulate (3, fn i => Screen.lines (i - 1, 8 * i, [[]]))

fun same (one, other) =
  let
    val (width, height) = Screen.size one
    fun all (x, y) =
      y = height
      orelse (if x = width then all (0, y + 1) else Screen.dot (one, x, y) = Screen.dot (other, x, y) andalso all (x + 1, y))
  in
    hasSize (other, width, height) andalso all (0, 0)
  end

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

(* Holds each byte of the left half of the glass, down to row 32, to its eight dots. *)
fun sees (part, isLit) =
  let
    fun byte (x, y, 8) = 0
      | byte (x, y, bit) = (if isLit (x, y + bit) then 1 else 0) + 2 * byte (x, y, bit + 1)
    fun all (_, _, _, 32) = true
      | all (reply : local bytes, page, column, i) =
          U8.toInt (Bytes.sub (reply, i)) = byte (column + i, 8 * page, 0) andalso all (reply, page, column, i + 1)
    fun piece (page, column) =
      ( done (I2c.exchange (part, 32, fn room => Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>)))
      ; finish (part, fn reply => all (reply, page, column, 0)) )
  in
    List.app (fn page => List.app (fn column => piece (page, column)) [0, 32]) [0, 1, 2, 3]
  end

fun main {part : I2c.device} =
  let
    val screen = Screen.create part
    val kite = (40, 16, [[(0, 9), (12, 0), (39, 9), (12, 15), (0, 9)], [(12, ~4), (12, 30)], [(45, 3)], [(30, 1)]])
    (* A box lies over the lines from 20, 7 on. *)
    val picture = Screen.lines kite
    fun isLit (x, y) = Screen.dot (picture, x - 10, y - 5) = white orelse (x >= 20 andalso x < 26 andalso y >= 7 andalso y < 10)
  in
    holds (same (ship, typed))
  ; Vector.appi (fn (i, picture) => holds (hasSize (picture, Int.max (0, i - 1), 8 * i))) blacks
  ; List.app isRight
      [ (0, 0, [[(0, 0), (3, 3)]]), (~3, 5, [[(0, 0)]]), (5, ~3, [[(0, 0)]]), (4, 4, []), (4, 4, [[]]), (9, 17, [[(8, 16)], [], [(0, 0)]])
      , (40, 9, [[(39, 8), (0, 8)], [(0, 0), (39, 0)]]), (8, 8, [[(~20000, ~20000), (20000, 20000)], [(~20000, 7), (20000, 0)]]) ]
  ; isRight kite
  ; around 0
  ; byChance (1, 30)
  ; done (case Screen.start screen of Ok _ => Ok () | Err error => Err error)
  ; done (Screen.show (screen, 10, 8, picture))
  ; sees (part, fn (x, y) => Screen.dot (picture, x - 10, y - 8) = white)
  ; Screen.frame (screen, [(10, 5, picture), (20, 7, Screen.box (6, 3, white))])
  ; sees (part, isLit)
  end
