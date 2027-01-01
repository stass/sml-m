(* Begins a sound and ends, and does so again once it is started anew. *)
fun main {speaker : Sound.speaker} = Sound.start (speaker, Sound.tone (440, 200))
