(* Things over one another on the small screen that the app runners play: every dot of the
   glass against the rule for one dot, and those beside the rectangle that is drawn against
   what was there.  A frame draws so, but this program chooses the rectangles, and is built with
   a copy of the library that has one more function, Screen.lay.  A wrong dot is a fault.

   GLASS *)

fun lay (screen, (left, top, width, height), things) = Screen.lay (screen, rows, left, top, width, height, things)

fun main (devices : devices) =
  let
    val screen = started (made devices)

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
            val around = if left mod 2 = 0 then white else 0w0
          in
            done (if left mod 2 = 0 then Screen.show (screen, 0, 0, Screen.box (128, 64, white)) else Screen.clear screen)
          ; done (lay (screen, area, things))
          ; shows (devices, things, area, around)
          ; rounds (after (after (after seed)), left - 1)
          end
    val () = rounds (4711, 50)

    (* A dark color covers a white dot, a black dot does not, and the last thing is on top. *)
    val dark = Color.rgb (90, 20, 100)
    val sheet = Screen.box (40, 24, white)
    val holes = Screen.picture (List.tabulate (9, fn y => if y mod 2 = 0 then "101010101" else "010101010"))
    val () = List.app (fn things => (done (lay (screen, whole, things)); shows (devices, things, whole, 0w0)))
      (tallThings (white, dark) @
      [ [], [(3, 3, sheet), (5, 4, Screen.colors (dark, 0w0, holes)), (20, 5, holes), (30, 1, Screen.box (4, 40, 0w0))]
      , [(20, 5, holes), (3, 3, sheet)], [(5, 4, holes), (6, 4, holes)]
      , [(5, 4, holes), (6, 4, Screen.colors (dark, 0w0, holes))]
      , [(3, 3, sheet), (8, 9, Screen.box (3, 3, dark)), (9, 7, holes)] ])

    val area = (8, 8, 100, 48)
    val () = answers (lay (screen, (8, 9, 100, 48), []), Screen.RowsOfEight)
    val () = fated (devices, 4, 0w3)
    val () = answers (lay (screen, area, []), Screen.Bus)

    (* The power was lost behind an exchange of a start and came back, so that the memory may
       hold anything: a frame of nothing leaves it black, and the next one its things alone. *)
    val little = [(60, 20, holes)]
  in
    List.app (fn count =>
        ( fated (devices, count, 0w7)
        ; done (Result.map ignore (Screen.start screen))
        ; Screen.frame (screen, [])
        ; shows (devices, [], whole, 0w0)
        ; Screen.frame (screen, little)
        ; shows (devices, little, whole, 0w0) ))
      (List.tabulate (36, fn count => count))
  end
