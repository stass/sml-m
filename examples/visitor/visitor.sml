(* A lamp that goes on when somebody comes, and off when nobody has moved for a while.
   A motion detector says that somebody moves, and a relay switches the lamp. *)
datatype message = Changed

(* How long the lamp stays on once the detector says that nothing moves. *)
val stays = Time.fromSeconds 30

(* Each turn waits for a change of the detector.  If none comes for so long, the lamp does
   as the detector says: on if somebody moves still, and off if not. *)
fun run (motion, relay, inbox) =
  let val moves = Pin.read motion in
    if moves then Pin.set (relay, true) else ();
    case Process.receiveBy (inbox, Time.deadline stays) of
      SOME Changed => ()
    | NONE => Pin.set (relay, moves);
    run (motion, relay, inbox)
  end

(* The relay is off from the first moment.  A detector that just got its power may say for a
   minute that somebody moves where nobody does, so nobody listens to it until then. *)
fun main ({motion : Pin.input, relay : Pin.output}, inbox) =
  ( Pin.set (relay, false)
  ; Log.line "the detector needs a minute to get ready"
  ; Process.sleep (Time.fromSeconds 60)
  ; Log.line "ready"
  ; Process.watch (motion, inbox, Changed)
  ; run (motion, relay, inbox) )
