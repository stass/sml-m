(* Frames of a moving picture on a screen that the app runners play: after each of them every
   dot of the glass against the rule for one dot.  A wrong dot is a fault.

   GLASS *)

(* A thing is remembered as a place and the seed of its picture, and made anew for each
   frame, so that no picture is known again by where it lies. *)
fun thingOf (count, (x, y, seed)) = (x, y, pictureOf (seed, count, 2))

(* A list with a change at one place of it: a thing that goes, comes, moves a little or
   changes, two that change places, the last one that comes before the first, or none. *)
fun changedAt (seed, places) =
  let
    val one = after seed
    val two = after one
    val three = after two
    val length = List.length places
    val fresh = (placeOf (one, 0, across), placeOf (two, 0, high), three)
    val index = if length = 0 then 0 else below (three, length)
    val front = List.take (places, index)
    val rest = List.drop (places, index)
  in
    case (below (seed, 9), rest) of
      (0, _ :: rest) => front @ rest
    | (1, (x, y, picture) :: rest) =>
        if x < 0 orelse x > across then front @ rest else front @ (x - 2 + below (one, 5), y, picture) :: rest
    | (2, (x, y, picture) :: rest) =>
        if y < 0 orelse y > high then front @ rest else front @ (x, y - 2 + below (one, 5), picture) :: rest
    | (3, (x, y, _) :: rest) => front @ (x, y, three) :: rest
    | (4, first :: second :: rest) => front @ second :: first :: rest
    | (5, _) => rest @ front
    | (6, _) => places
    | _ => if length > 6 then List.tl places else front @ fresh :: rest
  end

fun changedTimes (seed, places, 0) = places
  | changedTimes (seed, places, times) = changedTimes (after (after (after (after seed))), changedAt (seed, places), times - 1)

fun main (devices : devices) =
  let
    (* The first frame of a value that knows nothing, over a lit glass full of another picture,
       with things and with none. *)
    val sheet = Screen.box (across, high, white)
    val little = [(3, 5, Screen.picture ["101", "010", "101"]), (4, 6, Screen.box (2, 1, white))]
    fun first things =
      let val screen = made devices in
        done (Screen.show (started (made devices), 0, 0, sheet))
      ; Screen.frame (screen, things)
      ; shows (devices, things, whole, 0w0)
      end
    val () = first []
    val () = first little

    val screen = made devices
    fun framed things = (Screen.frame (screen, things); shows (devices, things, whole, 0w0))

    (* Pictures that are alike but for one of the things that a picture is made of. *)
    val dark = Color.rgb (0, 0, 90)
    val one = Screen.picture ["10", "01"]
    val words = Screen.text (Screen.small, "aba")
    val () = List.app (fn picture => framed [(9, 9, picture)])
      [ one, Screen.picture ["01", "10"], Screen.box (2, 2, white), Screen.box (2, 2, dark), Screen.box (3, 2, dark), Screen.box (3, 9, dark)
      , Screen.colors (white, dark, one), Screen.colors (dark, dark, one), Screen.colors (dark, white, one)
      , words, Screen.text (Screen.small, "abb"), Screen.left (10, words), Screen.right (10, words)
      , Screen.left (9, words), Screen.left (8, words)
      , Screen.colors (dark, white, Screen.picture ["10"]), Screen.colors (dark, white, Screen.picture ["10", "00"])
      , Screen.text (Screen.small, "_`ab"), Screen.text (Screen.small, "\u00B0\u00B1\u00B5\u00B2")
      , Screen.beside [one, words], Screen.beside [one, Screen.text (Screen.small, "abb")]
      , Screen.above [words, one], Screen.above [words, Screen.picture ["01", "10"]] ]

    (* A long list of which every thing moves at once: what a frame takes of the stack does not
       grow with it.  Its dots are not looked at, since that would take the most of the run. *)
    fun dots x = List.tabulate (200, fn i => (x + i mod 7, i mod 9, Screen.box (1, 1, white)))
    val () = List.app (fn x => Screen.frame (screen, dots x)) [0, 9]
    val () = framed []

    fun frames (_, _, 0) = ()
      | frames (seed, places, left) =
          let
            val places = changedTimes (after seed, places, 1 + below (seed, 3))
          in
            framed (List.map (fn place => thingOf (1 + left div 30, place)) places)
          ; frames (after (after seed), places, left - 1)
          end
  in
    frames (2903, [], frameCount)
  end
