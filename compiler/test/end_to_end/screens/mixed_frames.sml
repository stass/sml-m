(* Frames, and the other calls of a screen between them, on a screen that the app runners play:
   after each frame every dot of the glass against the rule for one dot.  A wrong dot is a
   fault.

   GLASS *)

fun main (devices : devices) =
  let
    val sheet = Screen.box (across, high, white)
    val little = [(3, 5, Screen.picture ["101", "010", "101"]), (4, 6, Screen.box (2, 1, white))]
    val screen = made devices
    fun framed things = (Screen.frame (screen, things); shows (devices, things, whole, 0w0))

    (* Every two of the other calls between two frames of the same things. *)
    val calls =
      [ fn () => ignore (started screen), fn () => Screen.print (screen, "ab")
      , fn () => done (Screen.show (screen, 0, 0, Screen.box (16, 16, white))), fn () => done (Screen.clear screen)
      , fn () => done (Screen.show (screen, 0, 0, sheet)) ]
    val () = List.app (fn one => List.app (fn another => (framed little; one (); another (); framed little)) calls) calls

    (* A show that fails in its midst, which nobody looks at. *)
    val () = framed little
    val () = fated (devices, 6, 0w3)
    val () = answers (Screen.show (screen, 0, 0, sheet), Screen.Bus)
    val () = framed little

    (* A frame of which each exchange fails in turn, and the screen comes back.  Each time the
       things before it are elsewhere. *)
    fun failing (count, fate, left) =
      if left = 0 then ()
      else
        ( framed [(20, 8, sheet), (left, 0, Screen.box (4, 4, white))]
        ; fated (devices, count, fate)
        ; framed ((30, 20, Screen.box (3, 3, white)) :: little)
        ; failing (count + 1, fate, left - 1) )
    val () = List.app (fn fate => failing (0, fate, 8)) fates
  in
    framed []
  end
