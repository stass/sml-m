(* A robot that drives ahead while its sensor sees something move. *)
fun run (eye, robot) =
  ( if Pin.read eye then Robot.forward robot else Robot.stop robot
  ; Process.sleep (Time.fromMilliseconds 50)
  ; run (eye, robot) )

fun main ({eye : Pin.input, left_forward : Pwm.output, left_back : Pwm.output,
           right_forward : Pwm.output, right_back : Pwm.output}, _) =
  run (eye, {left = {forward = left_forward, back = left_back},
             right = {forward = right_forward, back = right_back}})
