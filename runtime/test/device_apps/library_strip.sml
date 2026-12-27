(* A strip on D5, by the library that ships: a color, a second one while the strip
   still sends the first, and two steps of a rainbow. *)

fun main ({strip : ColorLed.strip}, _) =
  ( Strip.fill (strip, Color.rgb (255, 0, 0))
  ; Strip.fill (strip, Color.rgb (0, 0, 255))
  ; List.app (fn step => Strip.draw (strip, Strip.rainbow step)) [0, 255] )
