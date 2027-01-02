(* Says each voice again a second after it was heard, for a board without a microphone and
   without a loudspeaker. *)
fun run voice =
  ( case Voice.heard (voice, 7700) of
      SOME said =>
        ( Log.line ("heard " ^ Int.toString (List.length (Sound.blocks said)) ^ " blocks")
        ; Process.sleep (Time.fromSeconds 1)
        ; Voice.send (voice, said)
        ; Log.line "said them again" )
    | NONE => Process.sleep (Time.fromMilliseconds 10)
  ; run voice )

fun main {voice : Voice.radio} = (Log.line "a parrot"; run voice)
