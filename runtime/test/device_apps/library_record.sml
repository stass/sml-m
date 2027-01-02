(* What the microphone that the app runners hear by records, played by their loudspeaker,
   by the libraries that ship: one recording, a row of two with a tone between them, one
   that a function ends, ten short ones in a row, one whose program was away, and one that
   is over while its function waits for the loudness. *)

(* A function that says yes so many times. *)
fun times n =
  let val left = ref n in fn () => (left := !left - 1; !left >= 0) end

(* The same, which is away for a while before its first answer. *)
fun late milliseconds =
  let val is_away = ref true in
    fn () =>
      ( if !is_away then Process.sleep (Time.fromMilliseconds milliseconds) else ()
      ; is_away := false
      ; true )
  end

fun main ({microphone, speaker} : {microphone : Microphone.microphone, speaker : Sound.speaker}, _) =
  let
    fun hear (word, sound) = (Sound.play (speaker, sound); Log.line word)
    val one = Microphone.record (microphone, 500)
    val () = Log.line "recorded"
    val () = hear ("played", one)
    val () = hear ("again", one)
    val two = (Microphone.record (microphone, 100), Microphone.record (microphone, 130))
    val () = hear ("two", Sound.row [#1 two, Sound.tone (1000, 50), #2 two])
    val () = hear ("held", Microphone.recordWhile (microphone, 2000, times 5))
    val () = hear ("short", Sound.row (List.tabulate (10, fn _ => Microphone.record (microphone, 30))))
    val () = hear ("nothing", Microphone.record (microphone, 0))
  in
    hear ("late", Microphone.recordWhile (microphone, 1000, late 600));
    hear
      ( "asked"
      , Microphone.recordWhile
          (microphone, 8, fn () => (ignore (Microphone.loudness microphone); true)) );
    Log.line ("loud " ^ Int.toString (Microphone.loudness microphone));
    Microphone.rest microphone
  end
