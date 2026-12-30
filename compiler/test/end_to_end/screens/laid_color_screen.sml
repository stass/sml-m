(* Things over one another on the color screen that the app runners play: every dot of the
   glass against the rule for one dot, and those beside the rectangle that is drawn against
   what was there.  A frame draws so, but this program chooses the rectangles, and is built with
   a copy of the library that has one more function, Screen.lay.  A wrong dot is a fault.

   GLASS *)

fun lay (screen, (left, top, width, height), things) = Screen.lay (screen, rows, left, top, width, height, things)

fun main (devices : devices) =
  let
    val screen = made devices
    val () = answers (lay (screen, whole, []), Screen.Unexpected)
    val screen = started screen

    (* So many rounds, each with things of its own, over a glass of a color of its own. *)
    fun rounds (_, 0) = ()
      | rounds (seed, left) =
          let
            val column = below (seed, across)
            val row = below (after seed, high)
            val seed = after (after seed)
            val area =
              if left mod 5 = 0 then whole
              else (column, row, 1 + below (seed, across - column), 1 + below (after seed, high - row))
            val things = thingsOf (after seed, 1 + left mod 6, area, left mod 7)
            val around = colorOf (left, 6)
          in
            done (Screen.show (screen, 0, 0, Screen.box (across, high, around)))
          ; done (lay (screen, area, things))
          ; shows (devices, things, area, around)
          ; rounds (after (after (after seed)), left - 1)
          end
    val () = rounds (1701, 84)

    (* A dark color covers a bright dot, a black dot does not, and the last thing is on top. *)
    val dark = Color.rgb (0, 0, 9)
    val sheet = Screen.box (30, 24, Color.rgb (200, 30, 90))
    val holes = Screen.picture (List.tabulate (9, fn y => if y mod 2 = 0 then "101010101" else "010101010"))
    val () = List.app (fn things => (done (lay (screen, whole, things)); shows (devices, things, whole, 0w0)))
      (tallThings (Color.rgb (255, 255, 255), dark) @
      [ [], [(3, 3, sheet), (5, 4, Screen.colors (dark, 0w0, holes)), (20, 5, holes), (30, 1, Screen.box (4, 40, 0w0))]
      , [(20, 5, holes), (3, 3, sheet)], [(5, 4, holes), (6, 4, holes)]
      , [(5, 4, holes), (6, 4, Screen.colors (dark, 0w0, holes))]
      , [(3, 3, sheet), (8, 9, Screen.box (3, 3, dark)), (9, 7, holes)] ])

    (* The bus fails within the dots: nothing is known then, and nothing sent before a start. *)
    val () = fated (devices, 7, 0w3)
    val () = answers (lay (screen, whole, []), Screen.Bus)
    val () = answers (lay (screen, whole, []), Screen.Unexpected)
    val () = done (Result.map ignore (Screen.start screen))
    val little = [(20, 11, holes)]
  in
    done (lay (screen, (16, 8, 16, 16), little)); shows (devices, little, whole, 0w0)
  end
