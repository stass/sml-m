(* Listens for four seconds, while an ear is on the LEDs.  Then A says it again, and B
   listens anew. *)

val length = 4000  (* thousandths of a second *)

val ear = Grid.picture ["01110", "10001", "00110", "00000", "00100"]
val mouth = Grid.picture ["00000", "10001", "11111", "01110", "00000"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun listen microphone =
  let
    val () = show ear
    val said = Microphone.record (microphone, length)
  in
    show dark;
    said
  end

fun run (given as {microphone, speaker, a, b}, said) =
  if Button.down b then run (given, listen microphone)
  else
    ( if Button.down a then (show mouth; Sound.play (speaker, said); show dark)
      else Process.sleep (Time.fromMilliseconds 10)
    ; run (given, said) )

fun main (given : {microphone : Microphone.microphone, speaker : Sound.speaker,
                   a : Pin.input, b : Pin.input}) =
  run (given, listen (#microphone given))
