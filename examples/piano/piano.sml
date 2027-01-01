(* The T-Deck's keys are a piano.  A to K are its white keys from one C to the next, and W,
   E, T, Y and U the black ones between them.  The space bar is an alarm. *)

(* A pitch in hertz, for a fifth of a second. *)
fun note pitch = SOME (Sound.tone (pitch, 200))

val alarm = Sound.row [Sound.sweep (500, 1500, 120), Sound.sweep (1500, 500, 120)]

(* The sound of a key, or NONE for a key that has no note. *)
fun soundOf key =
  case key of
    #"a" => note 262 | #"w" => note 277 | #"s" => note 294 | #"e" => note 311
  | #"d" => note 330 | #"f" => note 349 | #"t" => note 370 | #"g" => note 392
  | #"y" => note 415 | #"h" => note 440 | #"u" => note 466 | #"j" => note 494
  | #"k" => note 523
  | #" " => SOME alarm
  | _ => NONE

(* Each key stops the sound before it. *)
fun run (keys, speaker) =
  ( case soundOf (Keyboard.key keys) of
      SOME sound => Sound.start (speaker, sound)
    | NONE => Sound.stop speaker
  ; run (keys, speaker) )

fun main {keys : Keyboard.tdeck, speaker : Sound.speaker} = run (keys, speaker)
