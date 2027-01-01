(* A thumb joystick on two analog inputs, by the library that ships: where it stands at
   each of fifteen looks. *)

fun look (_, _, 0) = ()
  | look (across, down, left) =
      let val {x, y} = Joystick.read (across, down) in
        Log.line (Int.toString x ^ " " ^ Int.toString y);
        Process.sleep (Time.fromMilliseconds 1);
        look (across, down, left - 1)
      end

fun main ({across : Analog.input, down : Analog.input}, _) = look (across, down, 15)
