(* Effects on the loudspeaker that the app runners play, by the library that ships.  play
   waits for the end and start does not, but for what finds no room; each sound cuts the
   one before it; and the last is still played when the process ends. *)

val scale = Sound.row
  [Sound.tone (523, 100), Sound.tone (0, 50), Sound.row [Sound.tone (659, 7), Sound.tone (30, ~5)],
   Sound.sweep (1, 9999, 30), Sound.tone (~1, 3), Sound.tone (4000, 20)]

fun main ({speaker : Sound.speaker}, _) =
  ( Sound.play (speaker, Sound.tone (1000, 100))
  ; Log.line "played"
  ; Sound.start (speaker, Sound.tone (440, 250))
  ; Log.line "begun"
  ; Sound.play (speaker, Sound.sweep (600, 150, 200))
  ; Log.line "swept"
  ; Sound.start (speaker, Sound.sweep (150, 600, 1000))
  ; Log.line "begun, and long"
  ; Sound.start (speaker, Sound.row [])
  ; Log.line "silent"
  ; Sound.start (speaker, Sound.tone (440, 257))
  ; Log.line "begun, and a little long"
  ; Sound.start (speaker, scale) )
