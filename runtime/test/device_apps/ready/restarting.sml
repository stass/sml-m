(* A color LED, or a strip of them, whose process faults with a frame out and is started
   again.  A life knows nothing of the one before: each lights the last LED red, and
   then the first one blue besides, or instead where that is the same one.  So on a
   strip, blue in a life's first frame is a color that an ended process left. *)

datatype msg = Tick

fun quotient (a, b) = a div b

fun show (led, self : msg Process.mailbox, place, color) =
  case Process.receive self of
    Tick => (ColorLed.set (led, place, color); ignore (ColorLed.show led))

fun main ({led : ColorLed.strip}, self : msg Process.mailbox) =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 10, Tick))
  ; show (led, self, ColorLed.length led - 1, 0wx550000)
  ; show (led, self, 0, 0wx000055)
  ; ignore (quotient (1, 0)) )
