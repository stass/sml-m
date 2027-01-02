(* A lamp that a clap turns on, and the next clap off. *)

val loud = 80  (* decibels: somebody who speaks beside the board stays below *)
val echo = Time.fromMilliseconds 300

fun run (microphone, lamp, lit) =
  ( Pin.set (lamp, lit)
  ; Process.sleep echo
  ; Microphone.waitFor (microphone, loud)
  ; run (microphone, lamp, not lit) )

fun main {microphone : Microphone.microphone, lamp : Pin.output} =
  run (microphone, lamp, false)
