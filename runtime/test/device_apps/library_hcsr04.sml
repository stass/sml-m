(* The part on a line of pulses that the app runners play, by the library that ships:
   each of its outcomes, in turn, is the distance that it should be, and what an exchange
   of the program's own left is dropped.  A wrong one ends the process. *)
fun holds true = ()
  | holds false = General.unreachable ()

fun is sonar wanted =
  holds (case (Hcsr04.millimeters sonar, wanted) of
           (SOME distance, SOME right) => distance = right
         | (NONE, NONE) => true
         | _ => false)

(* An exchange of the program's own, of a pulse by which it is known. *)
fun begins sonar = holds (Result.isOk (Pulse.exchange (sonar, 12, 2)))

(* The part's turn lasts for three attempts, and then its outcome is there. *)
fun ends sonar =
  List.app (fn _ => holds (not (Result.isOk (Pulse.exchange (sonar, 12, 2))))) [1, 2, 3]

fun main ({sonar : Pulse.line}, _) =
  let
    val () = List.app (is sonar)
      [ SOME 1000, SOME 200, NONE  (* longer than an echo from 4 m *)
      , SOME 20, SOME 4000         (* the ends of the range *)
      , SOME 19, NONE              (* 112 and 111 microseconds *)
      , SOME 4001, NONE            (* 23204 and 23205 *)
      , NONE                       (* an echo was under way *)
      , NONE, NONE                 (* one time, and none *)
      , NONE ]                     (* times that were lost *)

    (* The part's first outcome is under way, its third is there. *)
    val () = begins sonar
    val () = is sonar (SOME 200)
    val () = (begins sonar; ends sonar)
    val () = List.app (is sonar) [SOME 20, SOME 4000, SOME 19, NONE, SOME 4001, NONE, NONE, NONE, NONE]

    (* The times of the last were lost. *)
    val () = (begins sonar; ends sonar)
  in
    is sonar (SOME 1000)
  end
