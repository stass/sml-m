(* Tone: the pitches of a small speaker on a PWM output.  A pitch is a number of
   hertz, held to 20 to 20000, about what an ear hears; 0 or less is silence. *)
structure Tone :> sig
  (* Sounds a pitch.  Once it returns the output has taken the wave, high for half
     of each period, and it sounds until the next call or the end of the process. *)
  val set : Pwm.output * int -> unit

  (* Plays notes, each a pitch and a length in thousandths of a second.  Once it
     returns each has been set in turn, its length at the least has passed, and the
     output has taken silence.  The process does nothing else meanwhile.  A pitch of 0
     is a rest, and notes of one pitch run together where none stands between them.
     An output changes its wave at the end of a period, so a note or a rest that is
     shorter than a period of the pitch before it may not be heard. *)
  val melody : Pwm.output * (int * int) list -> unit

  (* Sounds the first pitch of a row, as [set] does, and gives back the rest of the
     row for the next call.  Of an empty row it makes the output silent and gives back
     the empty row.  It waits for nothing: a pitch sounds until the next call, so a
     loop that hands the rest on sounds one pitch at each turn. *)
  val next : Pwm.output * int list -> int list
end = struct
  val second = 1000000000        (* in nanoseconds *)
  val lowest = 20                (* hertz *)
  val highest = 20000

  (* An output that cannot make the wave ends the process here, and goes to the end
     that its line of the project file states. *)
  fun wave (speaker, period, high) =
    case Pwm.set (speaker, period, high) of
      Ok () => ()
    | Err Pwm.Set.Range => General.unreachable ()

  (* Silence is the shortest wave, never high. *)
  fun set (speaker, hertz) =
    if hertz <= 0 then wave (speaker, second div highest, 0)
    else
      let val period = second div Int.max (lowest, Int.min (highest, hertz)) in
        wave (speaker, period, period div 2)
      end

  fun next (speaker, row) =
    case row of
      [] => (set (speaker, 0); [])
    | pitch :: rest => (set (speaker, pitch); rest)

  fun play speaker (hertz, length) =
    ( set (speaker, hertz)
    ; Process.sleep (Time.fromMilliseconds (Int.max (0, length))) )

  fun melody (speaker, tune) = (List.app (play speaker) tune; set (speaker, 0))
end
