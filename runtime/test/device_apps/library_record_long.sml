(* Twenty seconds in one piece, by the denser codec, in less memory than a micro:bit V2 that
   has Bluetooth gives to a process. *)
fun main ({microphone, speaker} : {microphone : Microphone.microphone, speaker : Sound.speaker}) =
  Sound.play (speaker, Microphone.record (microphone, 20000))
