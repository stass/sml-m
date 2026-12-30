(* Things by chance, from one fixed start: numbers that follow from each other, and pictures
   of every function, many of them small, with dark colors and black ones among them. *)
fun after seed = (seed * 1103 + 12345) mod 1048573
fun below (seed, count) = seed div 7 mod count

val colors =
  [ Color.rgb (255, 255, 255), Color.rgb (0, 0, 0), Color.rgb (255, 255, 255), Color.rgb (90, 20, 100)
  , Color.rgb (200, 30, 90), Color.rgb (0, 0, 3) ]
fun colorOf (seed, count) = List.nth (colors, below (seed, count))

(* So many of the colors are taken: 1 is white alone, and 2 is white and black. *)
fun pictureOf (seed, count, depth) =
  let
    val one = after seed
    val two = after one
    val three = after two
    fun again seed = pictureOf (seed, count, depth - 1)
    fun dots (width, height) =
      Screen.picture (List.tabulate (height, fn y => String.concat (List.tabulate (width, fn x =>
        if (x * 7 + y * 5 + x * y + three) mod 11 < 6 then "1" else "0"))))
  in
    case below (seed, if depth = 0 then 4 else 9) of
      0 => Screen.box (below (one, 20), below (two, 20), colorOf (three, count))
    | 1 => dots (1 + below (one, 12), 1 + below (two, 18))
    | 2 => Screen.text (Screen.small, List.nth (["", "a", "g\u00B5", "Wj1"], below (one, 4)))
    | 3 => Screen.box (30 + below (one, 40), 9 + below (two, 30), colorOf (three, count))
    | 4 => Screen.beside [again one, again two]
    | 5 => Screen.above [again one, again two, again three]
    | 6 => Screen.right (below (one, 24), again two)
    | 7 => Screen.left (below (one, 24), again two)
    | _ => Screen.colors (colorOf (one, count), colorOf (two, count), again three)
  end

(* A place about a rectangle of the glass, and now and then one of the farthest that there are. *)
fun placeOf (seed, first, length) =
  case below (after seed, 40) of
    0 => ~2147483647 - 1
  | 1 => 2147483647
  | _ => first - 16 + below (seed, length + 20)

fun thingsOf (_, _, _, 0) = []
  | thingsOf (seed, count, area as (left, top, width, height), number) =
      let val one = after seed val two = after one val three = after two in
        (placeOf (one, left, width), placeOf (two, top, height), pictureOf (three, count, 2))
        :: thingsOf (after three, count, area, number - 1)
      end

(* The color of a dot of the glass by the rule alone: that of the last thing whose dot there
   is not black. *)
fun dotOf (things, x, y) =
  List.foldl (fn ((left, top, picture), color) =>
      let
        val (width, height) = Screen.size picture
        val own =
          if left > x orelse top > y orelse left <= x - width orelse top <= y - height then 0w0
          else Screen.dot (picture, x - left, y - top)
      in
        if own = 0w0 then color else own
      end)
    0w0 things

(* The highest pictures that there are, whose last four rows are on the glass. *)
val greatest = 2147483647
fun tall color = Screen.box (10, greatest, color)
fun tallThings (one, other) =
  let val top = ~greatest + 4 in
    [ [(0, top, tall one)], [(0, top, Screen.left (5, tall one)), (3, 2, tall other), (0, 0, Screen.box (1, 1, one))]
    , [(3, top, tall other), (0, top, tall one)], [(0, top, Screen.left (12, tall one)), (4, top, Screen.left (12, tall other))]
    , [(0, top, Screen.left (5, tall one)), (2, 1, Screen.text (Screen.small, "a"))] ]
  end
