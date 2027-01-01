(* A stepper motor whose program ends in the middle of its move: another process returns
   once more than the project file starts it again, which ends all processes. *)
fun main (wires : Stepper.wires) = Stepper.turn (Stepper.create wires, 360)

fun short () = Process.sleep (Time.fromMilliseconds 50)
