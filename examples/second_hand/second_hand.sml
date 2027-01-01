(* The second hand of a clock: each second it goes on by 6 degrees, a sixtieth of a turn. *)
datatype message = Second

fun run (hand, inbox) =
  case Process.receive inbox of
    Second => (Stepper.turn (hand, 6); run (hand, inbox))

fun main (wires : Stepper.wires, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 1, Second)
  ; run (Stepper.create wires, inbox) )
