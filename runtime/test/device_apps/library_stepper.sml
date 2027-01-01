(* A stepper motor by the library that ships: a quarter of a turn and back, single degrees
   both ways, no move, and then a whole turn in 60 moves. *)
fun main (wires : Stepper.wires, _ : unit Process.mailbox) =
  let
    val motor = Stepper.create wires
    fun turn degrees = Stepper.turn (motor, degrees)
    fun sixths 0 = ()
      | sixths left = (turn 6; sixths (left - 1))
  in
    List.app turn [90, ~90, 1, ~2, 1, ~1, 2, 0, ~7, 7];
    sixths 60
  end
