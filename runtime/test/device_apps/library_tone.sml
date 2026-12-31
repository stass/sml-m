(* Pitches on a speaker on D5, by the library that ships: silence, both ends of what
   it sounds and what lies past them, and then notes with a rest among them, one of
   a length below 0, and silence.  Then a row of pitches, one for each turn of a loop.
   The loop goes on for two turns after the last pitch. *)

fun turns (_, _, 0) = ()
  | turns (speaker, row, left) = turns (speaker, Tone.next (speaker, row), left - 1)

fun main ({speaker : Pwm.output}, _) =
  ( List.app (fn hertz => Tone.set (speaker, hertz)) [~1, 0, 1, 20, 440, 20000, 30000]
  ; Tone.melody (speaker, [(262, 2), (0, 1), (523, ~1), (330, 2)])
  ; Tone.melody (speaker, [])
  ; turns (speaker, [262, 0, 523, ~1, 30000], 7) )
