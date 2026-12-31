(* Pictures on 25 LEDs and on a panel of 16 by 8, as screens: frames of things by chance, and
   among them each call that makes the LEDs something else.  Behind each call the program says
   what they show by the rule for one dot, and a test holds against that what they were given.

   THINGS *)

fun done outcome = case outcome of Ok _ => () | Err _ => General.unreachable ()

val white = Color.rgb (255, 255, 255)

(* What is said of a dot: on the panel the place of its color in a list, and on the 25 LEDs
   whether it is lit. *)
val named = [0w0, white, Color.rgb (90, 20, 100), Color.rgb (200, 30, 90), Color.rgb (0, 0, 3)]
fun nameOf color =
  let fun from (i, first :: rest) = if first = color then Int.toString i else from (i + 1, rest)
        | from (_, []) = General.unreachable ()
  in from (0, named) end
fun litOf color = if color = white orelse color = Color.rgb (200, 30, 90) then "1" else "0"

(* A screen with its name, its size and what is said of a dot. *)
type leds = {screen : Screen.screen, name : string, width : int, height : int, say : u32 -> string}

(* Each color by its place, row after row. *)
fun glassOf ({width, height, ...} : leds, color) = Vector.tabulate (width * height, fn i => color (i mod width, i div width))

(* A glass in lines of at most 64 dots, which is what a line of the log has room for. *)
fun says ({name, say, ...} : leds, glass) =
  let
    val dots = String.concat (Vector.foldr (fn (color, words) => say color :: words) [] glass)
    fun from start =
      if start >= String.size dots then ()
      else (Log.line (name ^ " " ^ String.substring (dots, start, Int.min (64, String.size dots - start))); from (start + 64))
  in
    from 0
  end

(* A thing by chance about the LEDs, or two times in three a few dots that lie on them. *)
fun freshOf (seed, width, height) =
  let val one = after seed val two = after one in
    if below (two, 3) = 0 then List.hd (thingsOf (two, List.length colors, (0, 0, width, height), 1))
    else (below (seed, width), below (one, height), Screen.box (1 + below (two, 2), 1, colorOf (after two, List.length colors)))
  end

(* The list with another thing at one place, one thing less or more, or as it was. *)
fun changed (seed, things, fresh) =
  let val index = below (after seed, List.length things + 1) in
    case (below (seed, 5), List.drop (things, index)) of
      (0, _) => things
    | (1, _ :: rest) => List.take (things, index) @ rest
    | (_, _ :: rest) => List.take (things, index) @ fresh :: rest
    | (_, []) => if index < 5 then things @ [fresh] else fresh :: List.take (things, 2)
  end

(* The glass once a picture is shown at a place: no dot of the picture is clear. *)
fun shown (leds as {screen, width, ...} : leds, glass, (x, y, picture)) =
  let val (across, down) = Screen.size picture in
    done (Screen.show (screen, x, y, picture))
  ; glassOf (leds, fn (column, row) =>
      if column >= x andalso column < x + across andalso row >= y andalso row < y + down then Screen.dot (picture, column - x, row - y)
      else Vector.sub (glass, row * width + column))
  end

fun turns (_, _, _, _, 0) = ()
  | turns (leds as {screen, width, height, ...} : leds, things, glass, seed, left) =
      let
        val fresh = freshOf (after seed, width, height)
        val black = glassOf (leds, fn _ => 0w0)
        val (things, glass) =
          case left mod 9 of
            1 => (things, shown (leds, glass, (left mod 7 - 3, left mod 5 - 2, Screen.colors (white, 0w0, Screen.picture ["1011", "0110", "1001"]))))
          | 2 => (done (Screen.clear screen); (things, black))
          | 4 => (done (Screen.start screen); (things, black))
          | 7 => (Screen.print (screen, "a"); (things, black))
          | 5 => (things, shown (leds, glass, (width, 0, Screen.box (4, 4, white))))
          | _ =>
              let val things = changed (seed, things, fresh) in
                Screen.frame (screen, things)
              ; (things, glassOf (leds, fn (x, y) => dotOf (things, x, y)))
              end
      in
        says (leds, glass)
      ; Process.sleep (Time.fromMilliseconds 40)
      ; turns (leds, things, glass, after (after seed), left - 1)
      end

fun main ({panel : ColorLed.strip}, _) =
  let
    val grid = {screen = Screen.grid Services.screen, name = "grid", width = 5, height = 5, say = litOf}
    val panel = {screen = Screen.panel (panel, 16), name = "panel", width = 16, height = 8, say = nameOf}
    fun start leds = turns (leds, [], glassOf (leds, fn _ => 0w0), 77, 90)
  in
    start grid
  ; start panel
  end
