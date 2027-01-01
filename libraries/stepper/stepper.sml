(* Stepper: the small geared motor 28BYJ-48 on a board with the chip ULN2003, which has
   four inputs, IN1 to IN4, one for each coil.  The motor goes on by half a step when
   the next coil joins the one that is on, and by another when the earlier one is let go. *)
structure Stepper :> sig
  (* The four pins by the inputs that they go to.  Each has the line `end = "low"` in
     the project file, which turns its coil off when the process ends in the middle of
     a move. *)
  type wires = {in1 : Pin.output, in2 : Pin.output, in3 : Pin.output, in4 : Pin.output}

  (* A motor, and how far its turns have brought it. *)
  type stepper

  (* A motor on its four pins.  It moves nothing and sets no pin.  Call it once for a
     motor, and hand what it gives to each turn. *)
  val create : wires -> stepper

  (* Turns the shaft by so many degrees, back where they are below 0.  It returns when
     the move is over and every coil is off.  A whole turn takes 8 seconds and a little
     more.  The shaft stops at the step that is nearest to the sum of all turns, so what
     one leaves over the next makes up for.  Nothing tells whether the shaft followed. *)
  val turn : stepper * int -> unit
end = struct
  type wires = {in1 : Pin.output, in2 : Pin.output, in3 : Pin.output, in4 : Pin.output}

  (* The teeth of the gears between the motor and the shaft: 32 to 9, 22 to 11, 26 to 9
     and 31 to 10, which make 63.68 turns of the motor one turn of the shaft.  Some of
     these motors have other gears, of 64 to 1: for one of those, 64 and 1. *)
  val driven = 32 * 22 * 26 * 31
  val driving = 9 * 11 * 9 * 10

  (* The motor has 64 half steps in a turn, so 64 * driven of them are 360 * driving
     degrees of the shaft.  Both numbers here are those divided by 8. *)
  val inOneDegree = 8 * driven
  val inOneHalfStep = 45 * driving

  (* 500 half steps a second.  From rest, with nothing on its shaft, the motor follows
     600 and more by one sheet and 500 by another. *)
  val pace = Time.fromMilliseconds 2

  (* `step` is the half step that the motor is at, from 0 to 7.  `over` is how far the
     sum of the turns is past the lower end of that step, in parts of it: of
     inOneHalfStep, from 0 to one less, and at first its middle. *)
  datatype stepper = Stepper of {wires : wires, step : int ref, over : int ref}

  fun create wires = Stepper {wires = wires, step = ref 0, over = ref (inOneHalfStep div 2)}

  fun set ({in1, in2, in3, in4} : wires, a, b, c, d) =
    (Pin.set (in1, a); Pin.set (in2, b); Pin.set (in3, c); Pin.set (in4, d))

  (* Between two neighbors in this circle one coil changes. *)
  fun hold (wires, step) =
    case step of
      0 => set (wires, true,  false, false, false)
    | 1 => set (wires, true,  true,  false, false)
    | 2 => set (wires, false, true,  false, false)
    | 3 => set (wires, false, true,  true,  false)
    | 4 => set (wires, false, false, true,  false)
    | 5 => set (wires, false, false, true,  true)
    | 6 => set (wires, false, false, false, true)
    | _ => set (wires, true,  false, false, true)

  (* Each half step lasts for the pace at the least.  Where other processes take their
     turn it lasts longer, and the motor waits at it. *)
  fun go (_, _, 0) = ()
    | go (wires, step, halfSteps) =
        let val way = Int.sign halfSteps in
          step := (!step + way) mod 8;
          hold (wires, !step);
          Process.sleep pace;
          go (wires, step, halfSteps - way)
        end

  (* Degree by degree, so that no number of degrees is too large to count with. *)
  fun turn (Stepper {wires, ...}, 0) = set (wires, false, false, false, false)
    | turn (stepper as Stepper {wires, step, over}, degrees) =
        let
          val way = Int.sign degrees
          val sum = !over + way * inOneDegree
        in
          over := sum mod inOneHalfStep;
          go (wires, step, sum div inOneHalfStep);
          turn (stepper, degrees - way)
        end
end
