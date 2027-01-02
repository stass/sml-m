(* How loud it is around the microphone that the app runners hear by, by the library that
   ships: a clap in each second, with an echo behind it that is louder than 80 decibels
   too.  The echo is no clap of its own, since it was never quiet between the two. *)

fun say (word, decibels) = Log.line (word ^ " " ^ Int.toString decibels)

fun claps (_, 0) = ()
  | claps (microphone, left) =
      ( Microphone.waitFor (microphone, 80)
      ; Log.line "clap"
      ; claps (microphone, left - 1) )

fun main ({microphone : Microphone.microphone}, _) =
  ( say ("first", Microphone.loudness microphone)
  ; Process.sleep (Time.fromMilliseconds 300)
  ; say ("loudest of a while", Microphone.loudness microphone)
  ; say ("now", Microphone.loudness microphone)
  ; Microphone.rest microphone
  ; Process.sleep (Time.fromMilliseconds 700)
  ; say ("behind a rest", Microphone.loudness microphone)
  ; claps (microphone, 3) )
