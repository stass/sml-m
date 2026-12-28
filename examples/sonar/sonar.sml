(* Says how far away the nearest thing is, about twice a second. *)
fun run sonar =
  ( case Hcsr04.millimeters sonar of
      SOME distance => Log.line (Int.toString distance ^ " mm")
    | NONE => Log.line "nothing in range"
  ; Process.sleep (Time.fromMilliseconds 500)
  ; run sonar )

fun main ({sonar : Pulse.line}, _) = run sonar
