(* Things over one another on the small screen that the app runners play: every dot of the
   glass against the rule for one dot, and those beside the rectangle that is drawn against
   what was there.  The library draws so for no program yet, so this one is built with a copy
   that has one more function, Screen.lay.  A wrong dot is a fault.

   THINGS *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)
fun answers (outcome, wanted : Screen.error) = holds (case outcome of Err error => error = wanted | Ok () => false)

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun fated (part, count, fate : u8) =
  ( done (Result.mapErr ignore (I2c.exchange (part, 0, fn room =>
      Buffer.buildInto (room, <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>))))
  ; finish (part, fn _ => true) )

fun isLit color =
  List.exists (fn right => U32.toInt (U32.andb (U32.shiftRight (color, right), 0wxFF)) >= 128) [0w0, 0w8, 0w16]

(* The glass as a person sees it: these things in the rectangle, and else white or black. *)
fun shows (part, things, (left, top, width, height), isWhite) =
  let
    fun dot (x, y) =
      if x >= left andalso x < left + width andalso y >= top andalso y < top + height then isLit (dotOf (things, x, y))
      else isWhite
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

val white = Color.rgb (255, 255, 255)
val whole = (0, 0, 128, 64)

fun lay (screen, (left, top, width, height), things) = Screen.lay (screen, left, top, width, height, things)

fun main {part : I2c.device} =
  let
    val screen = case Screen.start (Screen.create part) of Ok screen => screen | Err _ => General.unreachable ()

    (* So many rounds, each with things of its own, over a white glass and a black one. *)
    fun rounds (_, 0) = ()
      | rounds (seed, left) =
          let
            val column = below (seed, 128)
            val page = below (after seed, 8)
            val seed = after (after seed)
            val area =
              if left mod 5 = 0 then whole
              else (column, 8 * page, 1 + below (seed, 128 - column), 8 + 8 * below (after seed, 8 - page))
            val things = thingsOf (after seed, 1 + left mod 6, area, left mod 7)
            val isWhite = left mod 2 = 0
          in
            done (if isWhite then Screen.show (screen, 0, 0, Screen.box (128, 64, white)) else Screen.clear screen)
          ; done (lay (screen, area, things))
          ; shows (part, things, area, isWhite)
          ; rounds (after (after (after seed)), left - 1)
          end
    val () = rounds (4711, 50)

    (* A dark color covers a white dot, a black dot does not, and the last thing is on top. *)
    val dark = Color.rgb (90, 20, 100)
    val sheet = Screen.box (40, 24, white)
    val holes = Screen.picture (List.tabulate (9, fn y => if y mod 2 = 0 then "101010101" else "010101010"))
    val () = List.app (fn things => (done (lay (screen, whole, things)); shows (part, things, whole, false)))
      (tallThings (white, dark) @
      [ [], [(3, 3, sheet), (5, 4, Screen.colors (dark, 0w0, holes)), (20, 5, holes), (30, 1, Screen.box (4, 40, 0w0))]
      , [(20, 5, holes), (3, 3, sheet)], [(5, 4, holes), (6, 4, holes)]
      , [(5, 4, holes), (6, 4, Screen.colors (dark, 0w0, holes))]
      , [(3, 3, sheet), (8, 9, Screen.box (3, 3, dark)), (9, 7, holes)] ])

    val area = (8, 8, 100, 48)
    val () = answers (lay (screen, (8, 9, 100, 48), []), Screen.RowsOfEight)
    val () = fated (part, 4, 0w3)
    val () = answers (lay (screen, area, []), Screen.Bus)

    (* The power was lost behind an exchange of a start and came back, so that the memory may
       hold anything: the whole glass laid with nothing is black. *)
    val little = [(60, 20, holes)]
  in
    List.app (fn count =>
        ( fated (part, count, 0w7)
        ; done (Result.map ignore (Screen.start screen))
        ; done (lay (screen, whole, []))
        ; shows (part, [], whole, false)
        ; done (lay (screen, (56, 16, 16, 16), little))
        ; shows (part, little, whole, false) ))
      (List.tabulate (36, fn count => count))
  end
