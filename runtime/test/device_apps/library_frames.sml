(* Whether two things share a dot, asked at every two of many places, the farthest among
   them; and a few frames of a moving picture.  A wrong answer is a fault. *)
fun holds true = ()
  | holds false = General.unreachable ()

val white = Color.rgb (255, 255, 255)
val round = Screen.picture ["0110", "1111", "1111", "0110"]
val least = ~2147483647 - 1
val greatest = 2147483647
val places = [least, least + 3, ~5, ~1, 0, 2, 4, greatest - 3, greatest]
val lengths = [0, 1, 3, greatest]

(* Whether a run of places has one that another has, by the first place of the later one. *)
fun meets ((place, length), (other, otherLength)) =
  let
    val (early, length, late, lateLength) =
      if place <= other then (place, length, other, otherLength) else (other, otherLength, place, length)
    fun far place = I64.fromInt place
  in
    length > 0 andalso lateLength > 0 andalso far late < far early + far length
  end

fun overlaps (run as (place, length), other as (otherPlace, otherLength)) =
  let
    val wanted = meets (run, other)
    fun across (place, length) = (place, 5, Screen.box (length, 2, white))
    fun down (place, length) = (5, place, Screen.box (2, length, white))
  in
    holds (Screen.overlap (across run, across other) = wanted)
  ; holds (Screen.overlap (down run, down other) = wanted)
  end

fun play (_, _, 0) = ()
  | play (screen, x, left) =
      ( Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString left)), (x, 3 * x, round), (9, 60, Screen.box (24, 3, white))])
      ; play (screen, x + 1, left - 1) )

fun main {part : I2c.device} =
  let
    val runs = List.concat (List.map (fn place => List.map (fn length => (place, length)) lengths) places)
    val screen = Screen.create part
  in
    List.app (fn run => List.app (fn other => overlaps (run, other)) runs) runs
  ; holds (not (Screen.overlap ((0, 0, round), (0, 4, round))))
  ; holds (Screen.overlap ((0, 0, round), (3, 3, round)))
  ; play (screen, 0, 4)
  ; Screen.print (screen, "over")
  ; play (screen, 7, 2)
  end
