(* Motor: a motor on one side of a DRV8833, the bridge that this library is for.
   A wave on one input of that side turns the motor forward, a wave on the other
   turns it back, and with both low it coasts.  While a motor is turned round both
   inputs may be high for a moment, which brakes a motor on a DRV8833 and shorts
   the supply on a bridge of bare transistors. *)
structure Motor :> sig
  (* The two outputs that the inputs of one side are wired to. *)
  type t = {forward : Pwm.output, back : Pwm.output}

  (* Drives the motor with a percent of the full drive, held to ~100 to 100: above 0
     forward, below it back, and 0 lets the motor coast.  Once it returns both
     outputs have taken their waves, which the bridge has within two periods;
     nothing tells how fast the motor turns, or whether it does. *)
  val set : t * int -> unit
end = struct
  type t = {forward : Pwm.output, back : Pwm.output}

  val period = 50000             (* 20,000 waves a second, too high to hear *)

  (* An output that cannot make the wave ends the process here, and goes to the end
     that its line of the project file states. *)
  fun wave (output, percent) =
    case Pwm.set (output, period, period div 100 * percent) of
      Ok () => ()
    | Err Pwm.Set.Range => General.unreachable ()

  (* The input that is to rest goes low first, so that between the two calls the
     motor coasts. *)
  fun set ({forward, back}, percent) =
    let val held = Int.max (~100, Int.min (100, percent)) in
      if held < 0 then (wave (forward, 0); wave (back, ~held))
      else (wave (back, 0); wave (forward, held))
    end
end
