(* Joystick: a thumb joystick, two potentiometers under one stick.  When it is let go, a
   spring brings the stick back to the middle, but not to quite the same place each time:
   it may come to rest more than a fifth of its way to one side.  So a little over a
   quarter of the way to each side counts as the middle. *)
structure Joystick :> sig
  (* How far the stick is pushed, by the voltages of its two contacts, VRx and VRy: each
     in percent of the way, from ~100 to 100.  Both are 0 while nobody touches it.  A
     number below 0 is a voltage below the middle.  It waits for nothing, and cannot tell
     a stick that is not there. *)
  val read : Analog.input * Analog.input -> {x : int, y : int}
end = struct
  val middle = 32768             (* the reading at half the supply *)
  val rest = 8500                (* so far to each side of it is the middle too *)
  val step = 225                 (* and so much more is one percent: 100 stand short of the end *)

  fun percent reading =
    let
      val away = reading - middle
      val part = Int.max (0, Int.min (100, (abs away - rest + step div 2) div step))
    in
      if away < 0 then ~part else part
    end

  fun read (x, y) = {x = percent (Analog.read x), y = percent (Analog.read y)}
end
