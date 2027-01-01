(* A dot that a thumb joystick moves, the faster the further the stick is pushed.  A
   press of the stick brings it back to the middle. *)

val dot = Screen.box (4, 4, Color.rgb (255, 255, 255))

(* The dot's place counts in parts of which 25 are one dot of the screen, so that a
   small push moves it slowly. *)
val middle = (62 * 25, 30 * 25)

(* One picture, and then the next. *)
fun move (screen, across, down, press, (left, top)) =
  let
    val (left, top) = if Button.down press then middle else (left, top)
    val {x, y} = Joystick.read (across, down)
    (* The dot is 4 wide and 4 high, and stops at the edges. *)
    val left = Int.max (0, Int.min (124 * 25, left + x))
    val top = Int.max (0, Int.min (60 * 25, top + y))
  in
    Screen.frame (screen, [(left div 25, top div 25, dot)]);
    move (screen, across, down, press, (left, top))
  end

fun main {oled : I2c.device, across : Analog.input, down : Analog.input, press : Pin.input} =
  move (Screen.create oled, across, down, press, middle)
