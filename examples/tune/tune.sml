(* The chime of a clock at half past, on a small speaker. *)

(* Each note is a pitch in hertz and a length in thousandths of a second.  A pitch
   of 0 is a rest. *)
val tune = [(330, 400), (262, 400), (294, 400), (196, 800), (0, 200),
            (262, 400), (294, 400), (330, 400), (262, 800)]

fun main ({speaker : Pwm.output}, _) = Tone.melody (speaker, tune)
