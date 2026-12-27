(* Each way that a robot of the library goes, on the four outputs of its bridge. *)

fun main ({left_forward : Pwm.output, left_back : Pwm.output,
           right_forward : Pwm.output, right_back : Pwm.output}, _) =
  let
    val robot = {left = {forward = left_forward, back = left_back},
                 right = {forward = right_forward, back = right_back}}
  in
    Robot.forward robot;
    Robot.left robot;
    Robot.backward robot;
    Robot.right robot;
    Robot.drive (robot, 100, 60);
    Robot.stop robot
  end
