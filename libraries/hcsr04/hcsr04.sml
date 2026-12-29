(* Hcsr04: the distance to what stands in front of an HC-SR04, by the time that a sound
   takes there and back.  The project file's line of the part names the pin that its Echo
   goes to as line and the pin that its Trig goes to as trigger. *)
structure Hcsr04 :> sig
  (* The part on its line, as main takes it. *)
  type sensor = Pulse.line

  (* The distance in millimeters, from 19 to 4001, or NONE where the part heard nothing
     in its range or is not there, or where the times of the echo were lost.  It takes
     from 60 to some 130 thousandths of a second, and longer while another line has the
     recorder or behind an exchange of the program's own. *)
  val millimeters : sensor -> int option
end = struct
  type sensor = Pulse.line

  val pulse = 10                 (* microseconds, the least that the part takes *)
  val times = 2                  (* the wait for the echo, and the echo *)
  val quiet = 60                 (* thousandths of a second for old echoes to die away *)
  val soundInOneCentimeter = 58  (* microseconds, there and back *)

  (* An echo from 2 cm to 4 m, in microseconds, by the 4 that a time may be off. *)
  val nearest = 2 * soundInOneCentimeter - 4
  val farthest = 400 * soundInOneCentimeter + 4

  fun pause milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

  (* What a reply says, to the nearest millimeter.  A wait of 0 is an echo that was under
     way already, and a reply of fewer times had no echo that ended. *)
  fun distance (reply : local bytes) =
    case reply of
      <<wait:u16le, echo:u16le>> =>
        let val echo = U16.toInt echo
        in
          if wait = 0w0 orelse echo < nearest orelse echo > farthest then NONE
          else SOME ((echo * 10 + soundInOneCentimeter div 2) div soundInOneCentimeter)
        end
    | _ => NONE

  (* Sends the pulse, behind a pause.  The line is busy while an exchange of the program's
     own is under way, and until the outcome of that is taken, which is dropped here. *)
  fun send sonar =
    ( ignore (Pulse.answer (sonar, fn _ => ()))
    ; pause quiet
    ; case Pulse.exchange (sonar, pulse, times) of
        Ok () => ()
      | Err Pulse.Exchange.Busy => send sonar
      | Err Pulse.Exchange.Range => General.unreachable () )

  (* Takes the outcome of the pulse that was sent. *)
  fun finish sonar =
    case Pulse.answer (sonar, distance) of
      Ok found => found
    | Err Pulse.Answer.Empty => (pause 1; finish sonar)
    | Err Pulse.Answer.Lost => NONE

  fun millimeters sonar = (send sonar; finish sonar)
end
