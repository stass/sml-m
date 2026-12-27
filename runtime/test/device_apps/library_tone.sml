(* Pitches on a speaker on D5, by the library that ships: silence, both ends of what
   it sounds and what lies past them, and then notes with a rest among them, one of
   a length below 0, and silence. *)

fun main ({speaker : Pwm.output}, _) =
  ( List.app (fn hertz => Tone.set (speaker, hertz)) [~1, 0, 1, 20, 440, 20000, 30000]
  ; Tone.melody (speaker, [(262, 2), (0, 1), (523, ~1), (330, 2)])
  ; Tone.melody (speaker, []) )
