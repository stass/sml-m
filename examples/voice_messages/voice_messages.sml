(* Hold A, speak, and let go: the other micro:bits nearby that run this program say it.  B
   says the last one that came again.  The LEDs show an ear while the board listens to you,
   waves while it sends, and a mouth while it speaks. *)

val longest = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val waves = Grid.picture ["11100", "00010", "11001", "00101", "10101"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun send (microphone, voice, a) =
  let
    val () = show ear
    val said = Microphone.recordWhile (microphone, longest, fn () => Button.down a)
  in
    show waves;
    Voice.send (voice, said);
    show dark
  end

fun say (speaker, message) = (show mouth; Sound.play (speaker, message); show dark)

fun run (given as {microphone, speaker, voice, a, b}, last) =
  if Button.down a then (send (microphone, voice, a); run (given, last))
  else if Button.down b then (say (speaker, last); run (given, last))
  else
    case Voice.heard (voice, longest) of
      SOME message => (say (speaker, message); run (given, message))
    | NONE => (Process.sleep (Time.fromMilliseconds 10); run (given, last))

(* Until a message has come, B is a short tone. *)
fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   voice : Voice.radio, a : Pin.input, b : Pin.input}) =
  run (given, Sound.tone (880, 200))
