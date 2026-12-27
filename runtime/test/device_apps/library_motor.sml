(* A motor on two outputs by the library that ships: started, turned round both
   ways, let coast, and asked for more than it has. *)

fun main ({forward : Pwm.output, back : Pwm.output}, _) =
  let val motor = {forward = forward, back = back} in
    List.app (fn percent => (Motor.set (motor, percent); Process.sleep (Time.fromMilliseconds 1)))
      [50, ~50, 25, 0, ~1, 150, ~150, 0]
  end
