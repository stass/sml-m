(* Robot: a robot on two wheels, or two tracks, with a motor for each side. *)
structure Robot :> sig
  type t = {left : Motor.t, right : Motor.t}

  (* Drives the left motor and then the right, each with a percent of its full drive
     as Motor.set takes it.  Once it returns both motors are set, and stay so until
     the next call or the end of the process. *)
  val drive : t * int * int -> unit

  (* Full drive ahead, and back. *)
  val forward : t -> unit
  val backward : t -> unit

  (* Turns on the spot, one side ahead and the other back. *)
  val left : t -> unit
  val right : t -> unit

  (* Lets both motors coast. *)
  val stop : t -> unit
end = struct
  type t = {left : Motor.t, right : Motor.t}

  fun drive ({left, right}, a, b) = (Motor.set (left, a); Motor.set (right, b))

  fun forward robot = drive (robot, 100, 100)
  fun backward robot = drive (robot, ~100, ~100)
  fun left robot = drive (robot, ~100, 100)
  fun right robot = drive (robot, 100, ~100)
  fun stop robot = drive (robot, 0, 0)
end
